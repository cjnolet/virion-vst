// Literal original HP -> common gain -> P5CBCF watchdog composition.
// Private input firmware is interpreted here only, never in native runtime.
#include "virion/ti2_word_output_runtime.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace wo=virion::ti2::word_output;
namespace ch=virion::ti2::character;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    auto load=[&](const char* name,unsigned at){std::ifstream f(name);unsigned w;while(f>>std::hex>>w)memory.set(MemArea_P,at++,w);return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
    auto put=[&](EMemArea area,unsigned at,int w){memory.set(area,at,unsigned(w)&0xffffff);};
    auto get=[&](EMemArea area,unsigned at){unsigned w=memory.get(area,at);return w&0x800000?int(w)-0x1000000:int(w);};
    auto wr=[&](EReg reg,unsigned w){dsp.writeReg(reg,TReg24(w));};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    auto run=[&](unsigned start){dsp.setPC(start);unsigned steps=0;while(dsp.getPC().var!=0x1f00&&steps++<20000)dsp.execInterpreter();return dsp.getPC().var==0x1f00;};
    std::mt19937 rng(320057);auto word=[&](){return int(rng()&0xffffff)-8388608;};
    unsigned compared=0;
    for(unsigned cohort=0;cohort<128;++cohort) {
        std::array<ch::FirstOrderState,2> hp{};std::array<ch::GainHistory,2> gainHistory{};
        for(unsigned channel=0;channel<2;++channel) {
            unsigned d=0x70000+channel*64,source=0x71000+channel*256;
            put(MemArea_X,d,source);put(MemArea_X,d+1,source);
            put(MemArea_X,d+2,0);put(MemArea_X,d+3,0);put(MemArea_X,d+4,0x1f00);
            d+=16;put(MemArea_X,d,0x73000);put(MemArea_X,d+1,source);put(MemArea_X,d+2,source);
            put(MemArea_X,d+3,-8388608);put(MemArea_X,d+4,0x1f00);
        }
        for(unsigned vector=0;vector<32;++vector) {
            const ch::FirstOrderCoefficients c{1048576+int(rng()%2097152),-1048576,int(rng()%1048576)};
            int target=word();if(vector%8==0)target=0x7fffff;
            wo::Stereo expected{};
            for(unsigned channel=0;channel<2;++channel) {
                ch::GainVector gain;if(!gain.begin(target,gainHistory[channel],64,6))return 1;
                for(unsigned i=0;i<64;++i) {
                    auto value=word();put(MemArea_X,0x71000+channel*256+i,value);
                    expected[channel][i]=*gain.step(ch::firstOrder(value,c,hp[channel]));
                }
                reset();wr(Reg_R3,0x70000+channel*64);put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);
                put(MemArea_Y,0x38,c.b0);put(MemArea_Y,0x39,c.b1);put(MemArea_Y,0x3a,c.feedback);
                if(!run(0x59525))return 2;
                if(get(MemArea_X,0x70002+channel*64)!=hp[channel].previousInput||
                   get(MemArea_X,0x70003+channel*64)!=hp[channel].previousOutput)return 1;
                reset();wr(Reg_R3,0x70010+channel*64);put(MemArea_Y,0x27,0);put(MemArea_Y,0x20,6);put(MemArea_Y,0x24,63);
                put(MemArea_X,0x73000,target);if(!run(0x5af5f))return 2;
                if(get(MemArea_X,0x70013+channel*64)!=gainHistory[channel].previousTarget)return 1;
            }
            // Main watchdog, including dry-countdown0 muting and complete
            // accumulator stereo-level saturation. Independent initial words.
            const int voices=int(rng()%3)-1,scheduled=int(rng()%3)-1,enabled=vector%5==0;
            const int decrement=std::array<int,3>{32,64,128}[vector%3];
            wo::SilenceWatch watch{vector%4==0?0:int(rng()%4000),word()};
            put(MemArea_X,0x1f3c,voices);put(MemArea_X,0x1f3e,scheduled);put(MemArea_X,0x1f6d,enabled);
            put(MemArea_X,0x1f4c,watch.countdown);put(MemArea_X,0x1f4d,watch.activity);
            if(!wo::silenceWatch(expected,watch,voices,scheduled,enabled,decrement))return 1;
            put(MemArea_X,0x74000,0x71000);put(MemArea_X,0x74001,0x71100);put(MemArea_X,0x74002,0x1f00);
            reset();wr(Reg_R3,0x74000);put(MemArea_Y,0x28,decrement);put(MemArea_Y,0x22,64);
            if(!run(0x5cbd5))return 2;
            if(get(MemArea_X,0x1f4c)!=watch.countdown||get(MemArea_X,0x1f4d)!=watch.activity) {
                std::cerr<<"watch mismatch cohort="<<cohort<<" vector="<<vector<<'\n';return 1;
            }
            for(unsigned channel=0;channel<2;++channel)for(unsigned i=0;i<64;++i) {
                if(get(MemArea_X,0x71000+channel*256+i)!=expected[channel][i]) {
                    std::cerr<<"prefix mismatch cohort="<<cohort<<" vector="<<vector<<" channel="<<channel<<" sample="<<i<<'\n';return 1;
                }
                ++compared;
            }
        }
    }
    // P50C93's immediate return compares the COMPLETE accumulator after ASR.
    // Odd negative values retain a half-word; A1-only zero tests are wrong.
    unsigned postWatchCases=0,gateCases=0;
    for(unsigned n=0;n<131072;++n) {
        int x=word(),y=word();if(n%4==0){x=(x/2)*2;y=-x/2;}
        if(n%4==1){x=2*int(n%64)-63;y=-x/2;}
        reset();wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);
        put(MemArea_X,0x1063,x);put(MemArea_Y,0x1064,y);dsp.setPC(0x50c93);
        unsigned steps=0;while(dsp.getPC().var!=0x101&&dsp.getPC().var!=0x50c9a&&steps++<32)dsp.execInterpreter();
        const bool zero=std::int64_t(x)+2*std::int64_t(y)==0;
        if(dsp.getPC().var!=(zero?0x101u:0x50c9au)){std::cerr<<"postWatch gate mismatch x="<<x<<" y="<<y<<'\n';return 1;}
        ++postWatchCases;
        int previous=word(),current=n%3==0?-previous:word();
        reset();wr(Reg_R3,0x74000);
        put(MemArea_X,0x74000,0x73000);put(MemArea_X,0x74001,previous);
        put(MemArea_X,0x74002,4);put(MemArea_X,0x74003,0x1f00);put(MemArea_X,0x74006,0x1f01);
        put(MemArea_X,0x73000,current);dsp.setPC(0x54e0b);steps=0;
        while(dsp.getPC().var!=0x1f00&&dsp.getPC().var!=0x1f01&&steps++<32)dsp.execInterpreter();
        const auto expected=std::int64_t(previous)+current==0?0x1f01u:0x1f00u;
        if(dsp.getPC().var!=expected||get(MemArea_X,0x74001)!=current)return 1;
        ++gateCases;
    }
    std::cout<<"PASS original HP/commonGain/P5CBCF prefix vectors=4096 compared_samples="<<compared<<" P50C93_gates="<<postWatchCases<<" P54E05_gates="<<gateCases<<" maximum_word_error=0\n";
}

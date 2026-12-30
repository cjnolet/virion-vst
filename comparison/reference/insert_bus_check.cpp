// Original instruction differential test. Private loader words are supplied
// by the caller; no firmware or resource payload is embedded in this checker.
#include "virion/ti2_insert_bus.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace bus=virion::ti2::insert_bus;
int main(int argc,char** argv) {
    if(argc!=3&&argc!=4){std::cerr<<"usage: insert-bus-check internal.words program.words\n";return 2;}
    const bool large=argc==4&&std::string(argv[3])=="--large-vectors";
    if(argc==4&&!large)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address){std::ifstream f(path);unsigned word=0;
        while(f>>std::hex>>word){if(word>0xffffff)return false;memory.set(MemArea_P,address++,word);}return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x10d2)!=0x56f000)return 2;
    const auto put=[&](EMemArea a,unsigned at,std::int32_t value){memory.set(a,at,unsigned(value)&0xffffff);};
    const auto get=[&](EMemArea a,unsigned at){const auto v=memory.get(a,at);return v&0x800000?std::int32_t(v)-0x1000000:std::int32_t(v);};
    const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value));};
    const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    const auto run=[&](unsigned at){dsp.setPC(at);unsigned steps=0;
        while(dsp.getPC().var!=0x1f00&&steps++<20000)dsp.execInterpreter();return dsp.getPC().var==0x1f00;};
    std::mt19937 rng(140057);const auto word=[&](){return std::int32_t(rng()&0xffffff)-8388608;};
    unsigned blocks=0,outputs=0,changedStates=0;
    for(unsigned test=0;test<4096;++test) {
        const unsigned frames=std::array<unsigned,10>{{1,2,4,16,32,64,96,128,256,512}}[test%(large?10:8)];
        const unsigned offset=std::array<unsigned,7>{{0,64,1408,1472,1504,1534,1535}}[(test/7)%7];
        const unsigned shift=test%(large?10:9);std::array<std::int32_t,512> input{};
        bus::Ring expected{};for(auto& value:expected)value=word();for(unsigned i=0;i<(large?512u:128u);++i)input[i]=word();
        auto target=word(),fade=word();bus::VoiceHistory history{word()};
        if(test%3==0)history.previousTarget=-8388608;
        if(test<128){target=4194304;fade=8388607;history.previousTarget=4194304;
            input.fill(test&1?1:2);expected.fill(test&2?8388607:0);}
        if(test>=128 && test<256) {
            constexpr std::array<std::int32_t,8> edges{{-8388608,-8388607,-4194304,-1,0,1,4194304,8388607}};
            target=edges[test%8];fade=edges[(test/8)%8];history.previousTarget=edges[(test/16)%8];
        }
        reset();wr(Reg_R0,0x71000);wr(Reg_R2,0x73000);wr(Reg_R3,0x70000);wr(Reg_R4,0x73100);
        put(MemArea_X,0x73000,target);put(MemArea_X,0x1f86,fade);put(MemArea_X,0x54139,offset);
        put(MemArea_X,0x73100,0x74000);
        put(MemArea_X,0x70000,0x73000);put(MemArea_X,0x70001,0x71000);put(MemArea_X,0x70002,0x73100);
        put(MemArea_X,0x70003,history.previousTarget);put(MemArea_X,0x70004,0x1f00);
        put(MemArea_Y,0x20,shift);put(MemArea_Y,0x22,frames);put(MemArea_Y,0x27,0);put(MemArea_X,0x545fd,0);
        for(unsigned i=0;i<bus::ringFrames;++i)put(MemArea_Y,0x74000+i,expected[i]);
        for(unsigned i=0;i<frames;++i)put(MemArea_X,0x71000+i,input[i]);
        if(bus::accumulateVoice(expected,offset,input.data(),frames,target,fade,shift,history)!=bus::Status::applied)return 2;
        if(!run(0x10cc))return 2;
        for(unsigned i=0;i<bus::ringFrames;++i)if(get(MemArea_Y,0x74000+i)!=expected[i]){
            std::cerr<<"mismatch case="<<test<<" frame="<<i<<" expected="<<expected[i]
                     <<" actual="<<get(MemArea_Y,0x74000+i)<<" target="<<target<<" fade="<<fade<<" gain="<<history.previousTarget<<" in0="<<input[0]<<" in1="<<input[1]<<" offset="<<offset<<" frames="<<frames<<" shift="<<shift<<"\n";return 1;}
        if(get(MemArea_X,0x70003)!=history.previousTarget){std::cerr<<"history mismatch\n";return 1;}
        ++changedStates;++blocks;outputs+=frames;
    }
    // Original ring-to-X insertion bridge: literal word copy, then Y clear.
    unsigned copies=0;
    for(unsigned block=0;block<24;++block) {
        reset();wr(Reg_R3,0x70000);put(MemArea_X,0x70000,0x73000);put(MemArea_X,0x70001,0x71000);
        put(MemArea_X,0x70002,0x1f00);put(MemArea_X,0x73000,0x74000);put(MemArea_X,0x54139,block*64);
        put(MemArea_X,0x53c5c,0);put(MemArea_X,0x54132,1);put(MemArea_Y,0x26,31);put(MemArea_Y,0x22,64);
        bus::Ring ring{};bus::InsertVector expected{};for(unsigned i=0;i<64;++i){ring[block*64+i]=word();put(MemArea_Y,0x74000+block*64+i,ring[block*64+i]);}
        if(bus::takeInsertVector(ring,block*64,expected)!=bus::Status::applied)return 2;
        if(!run(0x5cc0e))return 2;
        for(unsigned i=0;i<64;++i)if(get(MemArea_X,0x71000+i)!=expected[i]||get(MemArea_Y,0x74000+block*64+i)!=0)return 1;
        copies+=64;
    }
    std::cout<<"PASS blocks="<<blocks<<" voice_outputs="<<outputs<<" histories="<<changedStates<<" literal_copy_clear_words="<<copies<<" max_word_error=0\n";
}

#include "virion/ti2_program_owners.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace o=virion::ti2::owners;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    unsigned word,at=0x4f000;
    std::ifstream p(argv[1]);while(p>>std::hex>>word)memory.set(MemArea_P,at++,word);
    at=0;std::ifstream q(argv[2]);while(q>>std::hex>>word)memory.set(MemArea_P,at++,word);
    if(!p.eof()||!q.eof())return 2;
    auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    auto put=[&](unsigned a,o::Word v){memory.set(MemArea_X,a,unsigned(v)&0xffffff);};
    auto get=[&](unsigned a){unsigned v=memory.get(MemArea_X,a);return o::Word(v&0x800000?std::int64_t(v)-0x1000000:v);};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_R1,0x70000);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    std::mt19937 rng(210021);unsigned services=0,tails=0;
    for(unsigned n=0;n<32768;++n) {
        o::State s;s.state=o::Word(n%9)*0x10000;s.voices=o::Word(rng()%3);s.scheduled=o::Word(rng()%3);
        s.deadline=std::array<int,5>{{0,1,63,64,65}}[n%5];
        const auto hold=o::Word(n%2);auto expected=s;const auto action=o::service(expected,hold,0x7fffff);
        reset();put(0x70003,s.state);put(0x70004,s.voices);put(0x70006,s.scheduled);put(0x70011,s.deadline);put(0x1fab,hold);memory.set(MemArea_Y,0x17,0x7fffff);
        dsp.setPC(0xde4);unsigned stop=0;
        for(unsigned i=0;i<100;++i) {
            const unsigned pc=dsp.getPC().var;
            if(pc==0xdef||pc==0xde1||pc==0x542b8||pc==0x541db||pc==0x53dd1||pc==0x541fe){stop=pc;break;}
            dsp.execInterpreter();
        }
        const auto desired=action==o::Service::audio?0xdefu:action==o::Service::skip?0xde1u:action==o::Service::retire?0x542b8u:action==o::Service::releaseStarted?0x541dbu:action==o::Service::idleStarted?0x53dd1u:0x541feu;
        if(stop!=desired||get(0x70003)!=expected.state||get(0x70011)!=expected.deadline) {
            std::cerr<<"service mismatch "<<n<<" pc "<<std::hex<<stop<<" expected "<<desired<<'\n';return 1;
        }
        // PDEF suppresses the selected construction descriptor before load.
        for(unsigned excluded=0;excluded<2;++excluded) {
            reset();put(0x54132,0x70000);put(0x545fb,excluded?0x70000:0x70040);
            dsp.setPC(0xdef);unsigned end=0;
            for(unsigned i=0;i<20;++i){const unsigned pc=dsp.getPC().var;if(pc==0xde1||pc==0x5430b){end=pc;break;}dsp.execInterpreter();}
            if(end!=(excluded?0xde1u:0x5430bu))return 1;
        }
        ++services;
    }
    for(unsigned n=0;n<32768;++n) {
        o::State s;s.state=o::Word(n%7)*0x10000;s.voices=n%11==0?1:0;s.scheduled=n%13==0?1:0;
        s.commonEnabled=n%17==0?1:0;s.deadline=o::Word(rng()%20000);s.reload=o::Word(rng()%20000);
        s.activity=o::Word(rng()&0x7fffff);s.releaseGain=o::Word(rng()&0x7fffff);
        o::Vector v{};for(auto& x:v)for(auto& y:x)y=o::Word(rng()&0xffffff)-8388608;
        const auto decrement=o::Word(std::array<int,3>{{32,64,128}}[n%3]);
        const auto count=o::Word(n%80);const auto rate=o::Word(rng()&0x7fffff);
        auto expected=s;auto output=v;if(!o::tail(expected,output,decrement,count,rate))return 2;
        reset();wr(Reg_R3,0x72000);put(0x72000,0x71000);put(0x72001,0x71100);put(0x72002,0x101);
        put(0x1f3b,s.state);put(0x1f3c,s.voices);put(0x1f3e,s.scheduled);put(0x1f6d,s.commonEnabled);
        put(0x1f48,s.reload);put(0x1f49,s.deadline);put(0x1f4a,s.activity);put(0x1f4b,s.releaseGain);put(0x54130,count);
        memory.set(MemArea_Y,0x28,unsigned(decrement));memory.set(MemArea_Y,0x44,unsigned(rate));memory.set(MemArea_Y,0x22,64);
        for(unsigned i=0;i<64;++i){put(0x71000+i,v[i][0]);put(0x71100+i,v[i][1]);}
        dsp.setPC(0x5cb83);unsigned steps=0;while(dsp.getPC().var!=0x101 && steps++<2000)dsp.execInterpreter();
        if(steps>=2000)return 2;
        if(get(0x1f49)!=expected.deadline||get(0x1f4a)!=expected.activity||get(0x1f4b)!=expected.releaseGain){std::cerr<<"tail state mismatch "<<n<<'\n';return 1;}
        for(unsigned i=0;i<64;++i)if(get(0x71000+i)!=output[i][0]||get(0x71100+i)!=output[i][1]){std::cerr<<"tail audio mismatch "<<n<<" frame "<<i<<'\n';return 1;}
        ++tails;
    }
    std::cout<<"PASS original owner service="<<services<<" tail vectors="<<tails<<" stereo words="<<tails*128<<'\n';
}

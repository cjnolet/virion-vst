// Original owner decision/state boundaries. Isolated interpreter cohort only.
#include "virion/ti2_character_lifecycle.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace c=virion::ti2::character;
int main(int argc,char**argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream program(argv[1]);unsigned w=0,at=0x4f000;
    while(program>>std::hex>>w)memory.set(MemArea_P,at++,w);
    if(!program.eof() || memory.get(MemArea_P,0x541f6)!=0)return 2;
    std::ifstream internal(argv[2]);at=0;
    while(internal>>std::hex>>w)memory.set(MemArea_P,at++,w);
    if(!internal.eof())return 2;
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_R1,0x70000);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    const auto run=[&](unsigned start,unsigned a,unsigned b){
        dsp.setPC(start);for(unsigned i=0;i<32;++i){const auto pc=dsp.getPC().var;if(pc==a||pc==b)return unsigned(pc);dsp.execInterpreter();}return 0u;
    };
    std::mt19937 rng(59712015);unsigned identities=0,states=0;
    for(unsigned n=0;n<8192;++n) {
        const auto a=std::int32_t(rng()&0xffffff)-8388608;
        const auto b=n&1?a:std::int32_t(rng()&0xffffff)-8388608;
        reset();memory.set(MemArea_X,0x54148,unsigned(a)&0xffffff);
        memory.set(MemArea_X,0x70002,unsigned(b)&0xffffff);
        const auto pc=run(0x541f6,0x541fd,0x541fe);
        if(pc!=(c::ownerUpdateRequired(a,b)?0x541feu:0x541fdu))return 1;
        ++identities;
    }
    for(std::int32_t number=-128;number<=127;++number) {
        const auto state=number*65536;
        reset();memory.set(MemArea_X,0x70003,unsigned(state)&0xffffff);
        if(!run(0x54270,0x54279,0x101))return 2;
        const auto actual=memory.get(MemArea_X,0x70003);
        if(actual!=(unsigned(c::oldOwnerStateAfterUpdate(state))&0xffffff))return 1;
        ++states;
    }
    unsigned fades=0;
    for(unsigned n=0;n<8192;++n) {
        const auto state=std::int32_t(n%10)*65536;
        const auto gain=std::int32_t(n<8?std::array<unsigned,8>{{0,1,0xfffff,0x100000,0x700000,0x7ffffe,0x7fffff,0x400000}}[n]:rng()&0x7fffff);
        const auto step=std::int32_t(std::array<unsigned,4>{{1,0x100000,0x7fffff,0}}[n%4]);
        reset();memory.set(MemArea_X,0x1f3b,unsigned(state));memory.set(MemArea_X,0x1f6e,unsigned(gain));
        memory.set(MemArea_X,0x5412d,unsigned(step));
        if(!run(0xe53,0xe64,0xe64))return 2;
        const auto expected=c::advanceOwnerFade(state,gain,step);
        for(unsigned address:{0x1f6eu,0x1f6du,0x1f4cu})
            if(!expected||memory.get(MemArea_X,address)!=unsigned(*expected))return 1;
        ++fades;
    }
    std::cout<<"PASS original owner identity decisions="<<identities<<" old-owner state updates="<<states<<" fade updates="<<fades<<'\n';
}

#include "virion/ti2_voice_vector_context.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace vv=virion::ti2::voice_vector;
int main(int argc,char** argv) {
    if(argc!=3&&argc!=4)return 2;
    const bool large=argc==4&&std::string(argv[3])=="--large-vectors";
    if(argc==4&&!large)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w=0;
        while(f>>std::hex>>w){if(w>0xffffff)return false;memory.set(MemArea_P,at++,w);}return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||
       memory.get(MemArea_P,0x530c4)!=0x5ff000)return 2;
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
    const auto put=[&](unsigned at,unsigned value){memory.set(MemArea_Y,at,value);};
    const auto get=[&](unsigned at){return memory.get(MemArea_Y,at);};
    unsigned words=0,partitions=0;
    const auto run=[&](unsigned entry){
        memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,entry);
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R6,0xc00);dsp.setPC(0x1ef0);unsigned steps=0;
        while(dsp.getPC().var!=0x1ef2&&steps++<1000)dsp.execInterpreter();
        return dsp.getPC().var==0x1ef2;
    };
    std::mt19937 rng(290057);
    for(unsigned test=0;test<65536;++test) {
        const unsigned exponent=6+rng()%4,limit=2+rng()%(large?8:6);
        const auto c=*vv::prepare(1u<<exponent,exponent,limit);
        put(0x55fd9,1u<<exponent);put(0x55fda,exponent);put(0x56267,limit);put(0x16,1);
        put(0x48571,rng()&0xffffff);const auto oldOffset=get(0x48571);
        if(!run(0x530c4))return 3;
        const std::array<unsigned,7> expected{{c.envelopeShift,c.frames,c.modulo,c.halfFrames,
            c.gainShift,c.additionalPasses,oldOffset}};
        for(unsigned i=0;i<expected.size();++i) {
            ++words;if(get(0x4856b+i)!=expected[i]) {
                std::cerr<<"FAIL case="<<test<<" field="<<i<<" actual="<<get(0x4856b+i)
                         <<" expected="<<expected[i]<<'\n';return 1;
            }
        }
        ++words;if(reg(Reg_M6)!=c.sourceModulo)return 1;
        if(!run(0x530e1)||get(0x48571)!=0||reg(Reg_M6)!=c.modulo)return 1;
        words+=2;vv::Partition partition;
        for(unsigned pass=0;pass<c.additionalPasses;++pass) {
            if(!vv::advance(partition,c)||!run(0x530e7))return 3;
            ++partitions;words+=2;
            if(get(0x48571)!=partition.sourceOffset||reg(Reg_M6)!=c.modulo)return 1;
        }
        if(vv::advance(partition,c))return 1;
    }
    for(unsigned test=0;test<4096;++test) {
        const auto c=vv::global64();
        put(0x28,64);put(0x29,6);put(0x16,1);
        const auto passes=rng()&0xffffff,offset=rng()&0xffffff;
        put(0x48570,passes);put(0x48571,offset);
        if(!run(0x530f5))return 3;
        const std::array<unsigned,7> expected{{c.envelopeShift,c.frames,c.modulo,c.halfFrames,
            c.gainShift,passes,offset}};
        for(unsigned i=0;i<expected.size();++i){++words;if(get(0x4856b+i)!=expected[i])return 1;}
    }
    std::cout<<"PASS voice_context_cases=65536 global_context_cases=4096 partition_advances="
             <<partitions<<" checked_words="<<words<<" max_error=0 seed=290057\n";
}

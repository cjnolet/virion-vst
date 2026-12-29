// Offline original-instruction check. No firmware words linked into Virion.
#include "virion/ti2_velocity.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream input(argv[1]);unsigned word,address=0;
    while(input>>std::hex>>word)memory.set(MemArea_P,address++,word);
    if(!input.eof() || memory.get(MemArea_P,0x7bd)!=0x0201de ||
       memory.get(MemArea_P,0xbb9)!=0x02b4b6 || memory.get(MemArea_P,0x1b4)!=0x0d01bd)return 2;
    const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};
    const auto put=[&](EMemArea area,unsigned at,int32_t v){memory.set(area,at,unsigned(v)&0xffffff);};
    const auto run=[&](unsigned start,unsigned end){
        dsp.setPC(start);unsigned steps=0;
        while(dsp.getPC().var!=end && steps++<50)dsp.execInterpreter();
        return dsp.getPC().var==end;
    };
    unsigned checked=0;
    for(unsigned depth=0;depth<128;++depth)for(unsigned velocity=0;velocity<128;++velocity)
    for(int32_t base:{-0x500000,0,0x200000,0x7e0000})for(unsigned macs:{1u,2u}) {
        wr(Reg_SR,0);wr(Reg_SP,0);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x12000);wr(Reg_R1,0x10000);wr(Reg_R4,0x11000);
        const auto coefficient=virion::ti2::oscillatorMixCoordinate(int32_t(depth*65536));
        const auto v=int32_t(velocity*66052);
        if(macs==1) {
            put(MemArea_X,0x10001,base);put(MemArea_X,0x10003,coefficient);
            put(MemArea_X,0x10002,0);put(MemArea_Y,0xc,0);wr(Reg_Y0,unsigned(v));
        } else {
            dsp.writeReg(Reg_A,TReg56(uint64_t(int64_t(base)*(int64_t{1}<<24))));
            put(MemArea_X,0x1202f,v);put(MemArea_Y,0x1102c,coefficient);
        }
        if(!run(macs==1?0x7bd:0xbb7,macs==1?0x7c2:0xbbc))return 3;
        int64_t actual=0;if(!dsp.readRegToInt(Reg_A,actual))return 4;
        if(actual&(int64_t{1}<<55))actual-=int64_t{1}<<56;
        const auto expected=virion::ti2::velocityControlAccumulator(base,depth,velocity,macs);
        if(actual!=expected) {
            std::cerr<<"FAIL depth="<<depth<<" velocity="<<velocity<<" base="<<base
                     <<" MACs="<<macs<<" actual="<<actual<<" expected="<<expected<<'\n';return 1;
        }
        ++checked;
    }
    std::cout<<"PASS: "<<checked<<" exact original Shape/Panorama velocity accumulators\n";
}

// TI2-specific absolute Noise Volume setter check, using caller-supplied private fixtures.
#include "virion/ti2_envelope_tables.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    std::ifstream envelope(argv[2]);virion::ti2::EnvelopeTables tables;
    if(!virion::ti2::loadEnvelopeTables(envelope,tables))return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream program(argv[1]);unsigned address=0,word;
    while(program>>std::hex>>word){
        if((address>=0x1a8&&address<0x1bd)||(address>=0x238&&address<0x244)||
           (address>=0x4fe8d&&address<0x4fe92))memory.set(MemArea_P,address,word);
        ++address;
    }
    if(address<0x4fe92)return 2;
    for(unsigned i=0;i<33;++i)memory.set(MemArea_Y,0x46d05+i,unsigned(tables.sustain[i]));
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    unsigned mismatches=0;
    for(unsigned raw=0;raw<128;++raw){
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R1,0x74000);wr(Reg_R4,0x74169);
        dsp.writeReg(Reg_A,TReg56(uint64_t(raw)*65536*(uint64_t{1}<<24)));
        dsp.setPC(0x4fe8d);unsigned steps=0;
        while(dsp.getPC().var!=0x4fe91&&++steps<200)dsp.execInterpreter();
        if(steps>=200)return 2;
        const uint64_t coordinate=raw*66052u,index=coordinate>>18,fraction=coordinate&0x3ffff;
        const int64_t numerator=int64_t(tables.sustain[index])*262144+
            int64_t(tables.sustain[index+1]-tables.sustain[index])*int64_t(fraction);
        const auto interpolated=numerator/262144;
        const auto expected=unsigned((int64_t(coordinate)+3*interpolated)/32);
        const auto actual=memory.get(MemArea_X,0x74013);
        std::cout<<raw<<' '<<actual<<' '<<expected<<'\n';
        if(actual!=expected)++mismatches;
    }
    std::cerr<<"noise-coefficient mismatches="<<mismatches<<" of128\n";
    return mismatches?1:0;
}

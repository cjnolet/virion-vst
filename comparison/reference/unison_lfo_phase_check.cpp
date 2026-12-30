// TI2-specific ordinary linked-LFO phase copy, not a full LFO/audio model.
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"usage: unison-lfo-phase-check internal.words program.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    for(unsigned file=0;file<2;++file) {
        std::ifstream input(argv[1+file]);unsigned word=0,address=file?0x4f000:0;
        while(input>>std::hex>>word)memory.set(MemArea_P,address++,word);
        if(!input.eof())return 2;
    }
    if(memory.get(MemArea_P,0x4f6d3)!=0x0d01b5||memory.get(MemArea_P,0x4f62d)!=0x545d00)return 2;
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
    const auto run=[&](unsigned start,unsigned stop) {
        dsp.setPC(start);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=stop&&steps++<30)dsp.execInterpreter();
        return unsigned(dsp.getPC().var)==stop;
    };
    std::mt19937 random(507);unsigned checked=0;
    for(unsigned raw=0;raw<128;++raw)for(unsigned sample=0;sample<64;++sample) {
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R4,0x11000);
        dsp.writeReg(Reg_A,TReg56(uint64_t(raw)<<40));
        if(!run(0x4f6d3,0x4f6d5))return 3;
        const unsigned offset=unsigned(int(raw)*131072-8388608)&0xffffff;
        if(memory.get(MemArea_Y,0x10fd8)!=offset){std::cerr<<"FAIL bipolar setter raw="<<raw;return 1;}
        const unsigned phase=sample<4?sample*0x400000:random()&0xffffff;
        const unsigned history=random()&0xffffff,nextX=random()&0xffffff,nextY=random()&0xffffff;
        wr(Reg_R0,0x12000);wr(Reg_R5,0x13000);wr(Reg_N5,0x32);
        memory.set(MemArea_X,0x12000,phase);memory.set(MemArea_Y,0x12000,history);
        memory.set(MemArea_X,0x12001,nextX);memory.set(MemArea_Y,0x12001,nextY);
        if(!run(0x4f627,0x4f62f))return 3;
        if(memory.get(MemArea_X,0x13033)!=((phase+offset)&0xffffff)||
           memory.get(MemArea_Y,0x13033)!=history||memory.get(MemArea_X,0x13034)!=nextX||
           memory.get(MemArea_Y,0x13034)!=nextY) {
            std::cerr<<"FAIL linked phase copy raw="<<raw<<" phase="<<phase;return 1;
        }
        ++checked;
    }
    std::cout<<"PASS: "<<checked<<" ordinary Unison LFO phase copies; raw64 neutral, raw127 unexpanded, phase wraps, other state preserved\n";
}

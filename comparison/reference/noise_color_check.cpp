// TI2-specific explicit-input experiment using the maintained legacy interpreter adapter.
// Private original program/table fixtures are supplied by the caller, never embedded.
// This is not a native runtime implementation or a full-patch parity test.
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace dsp56k;
static int signed24(unsigned v) { return v & 0x800000 ? int(v)-0x1000000 : int(v); }
int main(int argc,char** argv) {
    if(argc!=3) return 2;
    DefaultMemoryValidator validator; Peripherals56362 px; Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000); DSP dsp(memory,&px,&py);
    std::ifstream program(argv[1]); unsigned word,address=0;
    while(program>>std::hex>>word) { memory.set(MemArea_P,address++,word); }
    if(address<=0x5040e) throw std::runtime_error("incomplete program");
    std::ifstream tables(argv[2]); char area;
    while(tables>>area>>std::hex>>address>>word)
        memory.set(area=='X'?MemArea_X:MemArea_Y,address,word);
    auto wr=[&](EReg r,unsigned v) { if(!dsp.writeReg(r,TReg24(v))) throw std::runtime_error("register"); };
    auto reg=[&](EReg r) { TReg24 v; dsp.readReg(r,v); return unsigned(v.var); };
    // 16 stereo-unrolled iterations consume 32 mono samples. Two lookahead words are zero.
    for(unsigned mode=0;mode<5;++mode) for(unsigned color=0;color<128;++color) {
        if(color==64) continue; // Original white path bypasses the color filter entirely.
        for(unsigned i=0;i<8;++i) wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_SR,0); wr(Reg_SP,0); wr(Reg_R0,0x74000); wr(Reg_R6,0x60000);
        wr(Reg_Y0,color<<16);
        memory.set(MemArea_Y,0x4856e,16);
        memory.set(MemArea_X,0x7400f,mode==2?0x100000:0);
        memory.set(MemArea_X,0x74010,mode==3?0x100000:0);
        for(unsigned i=0;i<34;++i) memory.set(MemArea_X,0x60000+i,i==0?(mode==0?0x100000:mode==4?0xf00000:0):0);
        dsp.setPC(0x4fe5b); unsigned steps=0;
        while(dsp.getPC().var!=0x503d0 && dsp.getPC().var!=0x503ee && ++steps<1000) {
            if(mode==0 && dsp.getPC().var==0x1a8) std::cerr<<"warp-address "<<color<<' '<<std::hex<<reg(Reg_A1)<<std::dec<<'\n';
            dsp.execInterpreter();
        }
        const unsigned entry=dsp.getPC().var;
        if(steps>=1000) throw std::runtime_error("coefficient path");
        std::cout<<mode<<' '<<color<<' '<<std::hex<<entry<<std::dec<<' '<<signed24(reg(Reg_Y0))<<' '<<signed24(reg(Reg_Y1))<<' '<<signed24(reg(Reg_A1))<<' '<<signed24(reg(Reg_B1));
        const unsigned exit=entry==0x503d0?0x4fe74:0x4fe7d;
        while(dsp.getPC().var!=exit && ++steps<3000) dsp.execInterpreter();
        if(steps>=3000) throw std::runtime_error("kernel path");
        std::cout<<' '<<signed24(memory.get(MemArea_X,0x7400f))<<' '<<signed24(memory.get(MemArea_X,0x74010));
        for(unsigned i=0;i<32;++i) std::cout<<' '<<signed24(memory.get(MemArea_X,0x60000+i));
        std::cout<<'\n';
    }
}

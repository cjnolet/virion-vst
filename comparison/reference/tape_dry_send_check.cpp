// Original TI2 receiver/lookup oracle. All instructions/tables are user supplied.
#include "virion/ti2_effect_send.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream input(argv[1]);unsigned area,address,word;
    while(input>>std::hex>>area>>address>>word)memory.set(EMemArea(area),address,word);
    if(!input.eof())return 2;
    const auto reg=[&](EReg id,unsigned value){dsp.writeReg(id,TReg24(value&0xffffff));};
    const auto reset=[&](){reg(Reg_SR,0);reg(Reg_SP,0);reg(Reg_SC,0);for(unsigned i=0;i<8;++i)reg(EReg(Reg_M0+i),0xffffff);};
    const auto execute=[&](unsigned start,unsigned end){dsp.setPC(start);unsigned steps=0;while(unsigned(dsp.getPC().var)!=end && steps++<1000)dsp.execInterpreter();return unsigned(dsp.getPC().var)==end;};
    std::mt19937 random(808113);
    for(unsigned i=0;i<65664;++i) {
        const unsigned value=i<128?i<<16:random()&0x7fffffu;
        reset();reg(Reg_R2,0);reg(Reg_Y0,value);memory.set(MemArea_Y,0x34,0x1000);
        memory.set(MemArea_P,0x1ff00,0x0bf080);memory.set(MemArea_P,0x1ff01,0x5735a);
        if(!execute(0x1ff00,0x1ff02))return 3;
        memory.set(MemArea_X,0x75000,memory.get(MemArea_X,0x5668f));
        memory.set(MemArea_Y,0x16,1);reset();
        memory.set(MemArea_X,0x70000,0x75000);memory.set(MemArea_X,0x70001,0x5e658);
        memory.set(MemArea_X,0x70002,0x75001);memory.set(MemArea_X,0x70003,0x71000);
        reg(Reg_R3,0x70000);
        if(!execute(0x5ba4c,0x71000))return 4;
        const auto actual=memory.get(MemArea_X,0x75001);
        const auto expected=unsigned(virion::ti2::tapeDelayDryWord(value));
        if(actual!=expected){std::cerr<<"dry mismatch input="<<value<<" actual="<<actual<<" expected="<<expected<<'\n';return 1;}
    }
    std::cout<<"PASS original Tape receiver/dry lookup: 128 MIDI + 65536 fractional words\n";
}

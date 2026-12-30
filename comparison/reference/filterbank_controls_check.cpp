// Executes user-supplied TI2 receiver instructions through OsTIrus's DSP56300
// interpreter. Firmware words/tables are never embedded in this source.
#include "virion/ti2_filterbank_controls.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>

using namespace dsp56k;

int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"usage: filterbank-controls-check internal.words program.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address) {
        std::ifstream input(path);unsigned word=0;
        while(input>>std::hex>>word){if(word>0xffffff)return false;memory.set(MemArea_P,address++,word);}
        return input.eof();
    };
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||
       memory.get(MemArea_P,0x576f9)!=0x247e51 || memory.get(MemArea_P,0x5770e)!=0x247e51 ||
       memory.get(MemArea_P,0x57719)!=0x247e51)return 2;
    struct Receiver {unsigned begin,end,address;};
    constexpr std::array<Receiver,7> receivers{{
        {0x576ef,0x576f1,0x56698},{0x576f9,0x57700,0x56699},
        {0x57704,0x57706,0x5669a},{0x57709,0x5770b,0x5669b},
        {0x5770e,0x57715,0x5669c},{0x57719,0x57720,0x5669d},
        {0x57724,0x57726,0x5669e}}};
    unsigned checked=0;
    for(unsigned raw=0;raw<128;++raw) {
        const auto expected=virion::ti2_filterbank::storedControls({raw%12,raw,raw,raw,raw,raw,raw});
        const std::array<std::int32_t,7> values{{expected->type,expected->mix,expected->frequency,
            expected->resonance,expected->shapeLeft,expected->shapeRight,expected->slope}};
        for(unsigned axis=0;axis<receivers.size();++axis) {
            const auto receiver=receivers[axis];
            const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
            wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R2,0);wr(Reg_Y0,(axis?raw:raw%12)*65536u);
            for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
            memory.set(MemArea_X,receiver.address,0x123456);dsp.setPC(receiver.begin);
            unsigned steps=0;
            while(unsigned(dsp.getPC().var)!=receiver.end && steps++<32)dsp.execInterpreter();
            const unsigned actual=memory.get(MemArea_X,receiver.address);
            if(unsigned(dsp.getPC().var)!=receiver.end || actual!=(unsigned(values[axis])&0xffffff)) {
                std::cerr<<"FAIL raw="<<raw<<" axis="<<axis<<" actual="<<actual
                         <<" expected="<<values[axis]<<" pc="<<dsp.getPC().var<<'\n';return 1;
            }
            ++checked;
        }
    }
    unsigned fractional=0;
    // Exhaust the complete transition interval at single stored-word steps,
    // plus negative/full-domain deterministic coordinates. No fitted law.
    for(unsigned test=0;test<196608;++test) {
        const std::int32_t coordinate=test<131072?std::int32_t(0x7e0000+test):
            std::int32_t((std::uint32_t(test)*2654435761u)&0xffffff)-0x800000;
        const auto expected=virion::ti2_filterbank::expandedReceiverWord(coordinate);
        for(unsigned axis:{1u,4u,5u}) {
            const auto receiver=receivers[axis];
            const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
            wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R2,0);wr(Reg_Y0,unsigned(coordinate)&0xffffff);
            dsp.setPC(receiver.begin);unsigned steps=0;
            while(unsigned(dsp.getPC().var)!=receiver.end && steps++<32)dsp.execInterpreter();
            if(unsigned(dsp.getPC().var)!=receiver.end ||
               memory.get(MemArea_X,receiver.address)!=(unsigned(*expected)&0xffffff)) {
                std::cerr<<"FAIL fractional coordinate="<<coordinate<<" axis="<<axis<<'\n';return 1;
            }
            ++fractional;
        }
    }
    std::cout<<"PASS: "<<checked<<" exact original TI2 Filter Bank stored receiver words and "
             <<fractional<<" fractional/signed receiver transitions\n";
}

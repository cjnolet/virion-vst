// Original interpreter ownership check. Local user-supplied images only.
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at) {
        std::ifstream stream(path);unsigned word=0;
        while(stream>>std::hex>>word){if(word>0xffffff)return false;memory.set(MemArea_P,at++,word);}
        return stream.eof();
    };
    if(!load(argv[1],0)||!load(argv[2],0x4f000) || memory.get(MemArea_P,0x519b1)!=0xc)return 2;
    const auto wr=[&](EReg r,unsigned word){dsp.writeReg(r,TReg24(word));};
    constexpr unsigned part=0x10000,partY=0x11000,wrapper=0x20000;
    constexpr std::array<unsigned,6> offsets{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf}};
    unsigned cases=0;
    for(unsigned cc:{120u,121u,123u})for(unsigned bulk:{0u,1u})for(unsigned value=0;value<128;++value) {
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R1,part);wr(Reg_R4,partY);wr(Reg_Y0,value<<16);
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(value)<<40));
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        memory.set(MemArea_Y,0x481a6,bulk);
        // Empty native owner list for CC120; one voice status for CC123.
        memory.set(MemArea_X,0x54131,0);
        memory.set(MemArea_X,0x49236,1);
        memory.set(MemArea_X,0x7c,part);memory.set(MemArea_Y,0x7c,0x30000);
        memory.set(MemArea_X,part+0x111,0);
        memory.set(MemArea_X,part+0x28,0x220000);
        memory.set(MemArea_X,part+0x29,0x330000);
        memory.set(MemArea_X,part+0x117,0x7f0000);
        for(unsigned row=0;row<6;++row)memory.set(MemArea_Y,partY+offsets[row],0x123456+row);
        const auto callback=cc==120?0x53629u:cc==121?0x519b0u:0x535dfu;
        memory.set(MemArea_P,wrapper,0x0bf080);memory.set(MemArea_P,wrapper+1,callback);
        dsp.setPC(wrapper);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=wrapper+2 && steps++<10000)dsp.execInterpreter();
        if(unsigned(dsp.getPC().var)!=wrapper+2) {
            std::cerr<<"FAIL termination cc="<<cc<<" bulk="<<bulk<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 3;
        }
        for(unsigned row=0;row<6;++row)if(memory.get(MemArea_Y,partY+offsets[row])!=0x123456+row)return 1;
        if(memory.get(MemArea_X,part+0x28)!=0x220000 || memory.get(MemArea_X,part+0x29)!=0x330000 ||
           memory.get(MemArea_X,part+0x117)!=0x7f0000)return 1;
        const auto expectedStatus=cc==123 && !bulk && value==0?0xff0000u:0x30000u;
        if(memory.get(MemArea_Y,0x7c)!=expectedStatus)return 1;
        ++cases;
    }
    std::cout<<"PASS: "<<cases<<" original CC120/121/123 callback cases preserve six caches, CC7/11 and sustain words; empty owner graph, one note-status entry; CC123 zero release versus other bytes\n";
}

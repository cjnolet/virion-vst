// Original interpreter differential: supplied local images, no embedded firmware.
#include "virion/ti2_performance_controllers.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"usage: performance-controllers-check internal.words program.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at) {
        std::ifstream stream(path);unsigned word=0;
        while(stream>>std::hex>>word){if(word>0xffffff)return false;memory.set(MemArea_P,at++,word);}
        return stream.eof();
    };
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0xcb9)!=0x247e51 ||
       memory.get(MemArea_P,0x504a5)!=0x5ff000 || memory.get(MemArea_P,0x519b5)!=0x0d021e)return 2;
    const auto wr=[&](EReg r,unsigned word){dsp.writeReg(r,TReg24(word));};
    const auto reset=[&](std::int32_t raw) {
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R1,0x10000);wr(Reg_R4,0x11000);wr(Reg_R2,0x12000);
        wr(Reg_Y0,unsigned(raw));
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(raw)*(std::uint64_t{1}<<24)));
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
    };
    const auto run=[&](unsigned begin,unsigned end,unsigned alternate=0) {
        dsp.setPC(begin);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=end && unsigned(dsp.getPC().var)!=alternate && steps++<128)dsp.execInterpreter();
        return unsigned(dsp.getPC().var)==end || unsigned(dsp.getPC().var)==alternate;
    };
    unsigned sourceChecks=0,receiverChecks=0,slotChecks=0;
    for(unsigned test=0;test<65536+128;++test) {
        const auto raw=test<128?std::int32_t(test*65536):
            std::int32_t((std::uint64_t(test-128)*2654435761u)%0x7f0001u);
        reset(raw);
        if(!run(0xcb9,0xcbf))return 3;
        if(memory.get(MemArea_Y,5)!=unsigned(*virion::ti2::matrixControllerSourceWord(raw)) ||
           memory.get(MemArea_X,5)!=unsigned(raw)) {
            std::cerr<<"FAIL: original source expansion raw="<<raw<<" source="<<memory.get(MemArea_Y,5)<<'\n';return 1;
        }
        ++sourceChecks;
    }
    const std::array<unsigned,6> updates{{0x51b15,0x51b27,0x51b39,0x51b67,0x51b79,0x51b8b}};
    const std::array<unsigned,6> offsets{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf}};
    for(unsigned slot=0;slot<updates.size();++slot)for(unsigned value=0;value<128;++value) {
        reset(std::int32_t(value*65536));
        if(!run(0xcb9,0xcbf))return 3;
        if(!run(updates[slot],updates[slot]+3))return 3;
        if(memory.get(MemArea_Y,0x11000+offsets[slot])!=unsigned(*virion::ti2::matrixControllerSourceWord(std::int32_t(value*65536))))return 1;
        // Source-selection seed: run the original clear, then original store.
        if(!run(0x51bc8,0x51bcb) || !run(updates[slot],updates[slot]+3))return 3;
        if(memory.get(MemArea_Y,0x11000+offsets[slot])!=0)return 1;
        ++slotChecks;
    }
    constexpr unsigned marker=0x654321,prior=0x123456,wrapper=0x20000;
    for(unsigned cc:{7u,8u,11u})for(bool bulk:{false,true})for(bool part:{false,true})
    for(bool enabled:{false,true})for(unsigned test=0;test<256;++test) {
        const auto raw=test<128?std::int32_t(test*65536):std::int32_t((std::uint64_t(test)*2654435761u)%0x7f0001u);
        reset(raw);memory.set(MemArea_Y,0x481a6,bulk);memory.set(MemArea_Y,0x1102a,part);
        memory.set(MemArea_X,0x48101,enabled);memory.set(MemArea_X,0x482c6,marker);
        const auto address=cc==8?0x12000u:cc==7?0x10028u:0x10029u;
        const auto callback=cc==8?0x519b5u:cc==7?0x5049au:0x504a5u;
        memory.set(MemArea_X,address,prior);
        // A real JSR stack is necessary: P:$21E bulk abort pops its caller.
        memory.set(MemArea_P,wrapper,0x0bf080);memory.set(MemArea_P,wrapper+1,callback);
        if(!run(wrapper,wrapper+2,0x504b8))return 3;
        const auto result=cc==8?virion::ti2::performanceSimpleReceive(raw,bulk):
            virion::ti2::performanceVolumeReceive(cc,raw,{bulk,part,enabled});
        if(memory.get(MemArea_X,address)!=(result.write?unsigned(result.word):prior) ||
           memory.get(MemArea_X,0x482c6)!=(result.markPart?0x10000u:marker) ||
           (unsigned(dsp.getPC().var)==0x504b8)!=result.recomputePartVolume) {
            std::cerr<<"FAIL: original receiver cc="<<cc<<" raw="<<raw<<" bulk="<<bulk<<" part="<<part<<" enabled="<<enabled<<'\n';return 1;
        }
        ++receiverChecks;
    }
    std::cout<<"PASS: "<<sourceChecks<<" original source expansion words, "<<slotChecks<<" original slot source/selection-seed pairs and "<<receiverChecks<<" original CC7/8/11 receiver gate/ownership cases\n";
}

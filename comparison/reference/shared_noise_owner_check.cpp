#include "virion/ti2_shared_noise_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace noise=virion::ti2::shared_noise;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address) {
        std::ifstream f(path);unsigned value;
        while(f>>std::hex>>value){if(value>0xffffff)return false;memory.set(MemArea_P,address++,value);}
        return f.eof();
    };
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x4fe7e)!=0x56f000)return 2;
    const auto put=[&](EMemArea area,unsigned address,int value){memory.set(area,address,unsigned(value)&0xffffffu);};
    const auto get=[&](EMemArea area,unsigned address){return noise::wrap(memory.get(area,address));};
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
    const auto run=[&](unsigned pc,unsigned stop){dsp.setPC(pc);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=stop&&steps++<100000)dsp.execInterpreter();return unsigned(dsp.getPC().var)==stop;};
    std::mt19937 rng(560056);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};
    noise::Owner owner;unsigned checked=0,operations[5]{};
    for(unsigned test=0;test<32768;++test) {
        if(test%128==0) {
            noise::Buffer initial;for(auto& v:initial)v=word();
            if(test<1024)for(unsigned i=0;i<512;++i)initial[i]=std::array<int,8>{{-8388608,-8388607,-1,0,1,4194304,8388606,8388607}}[(test/128+i)%8];
            if(!owner.initialize(initial,word()))return 2;
        }
        const auto op=test%5,frames=64u<<((test/5)%4);
        noise::Buffer output;for(auto& v:output)v=word();
        const auto amount=test%7?word():0;
        for(unsigned i=0;i<512;++i){put(MemArea_X,0x4c000+i,owner.cells()[i]);put(MemArea_X,0xc00+i,output[i]);put(MemArea_Y,0xc00+i,output[i]);}
        put(MemArea_Y,0x46ac3,owner.output46AC3());
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_M6,frames-1);wr(Reg_R6,op==3?0x4c000:0xc00);wr(Reg_R2,0x4c000);
        wr(Reg_R1,0x70000);wr(Reg_R4,0x71000);
        put(MemArea_X,0xf,int(frames));put(MemArea_Y,0x55fd9,int(frames));
        put(MemArea_X,0x70013,amount);put(MemArea_Y,0x71013,0x400000);
        unsigned entry=0;
        if(op==0){if(!owner.advancePhase())return 2;entry=0x4fe7e;}
        else if(op==1){if(!owner.clearFirst64())return 2;entry=0x4fe94;}
        else if(op==2||op==3) {
            if(!owner.feedbackVector(frames,op==3,output)||!run(0x4fe49,0x4fe58))return 3;
        } else {if(!owner.mixWhite(frames,amount,output))return 2;entry=0x4fdf2;}
        if(entry) {
            memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,entry);
            if(!run(0x1ef0,0x1ef2))return 3;
        }
        const auto check=[&](const char* field,unsigned index,int actual,int expected) {
            ++checked;if(actual==expected)return true;
            std::cerr<<"FAIL test="<<test<<" op="<<op<<" span="<<frames<<" field="<<field<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';return false;
        };
        for(unsigned i=0;i<512;++i)if(!check("noise",i,get(MemArea_X,0x4c000+i),owner.cells()[i]))return 1;
        if(!check("publication",0,get(MemArea_Y,0x46ac3),owner.output46AC3()))return 1;
        if(op>=2)for(unsigned i=0;i<frames;++i)if(!check("source",i,get(op==4?MemArea_Y:MemArea_X,(op==3?0x4c000:0xc00)+i),output[i]))return 1;
        ++operations[op];
    }
    std::cout<<"PASS operations=32768 phase="<<operations[0]<<" clear="<<operations[1]<<" feedback_external="<<operations[2]<<" feedback_inplace="<<operations[3]<<" white_mix="<<operations[4]<<" checked_words="<<checked<<" max_word_error=0 seed=560056\n";
}

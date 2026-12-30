#include "virion/ti2_lfo_word_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace lfo=virion::ti2::lfo_words;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w;
        while(f>>std::hex>>w)memory.set(MemArea_P,at++,w);return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
    const auto put=[&](EMemArea a,unsigned at,std::int64_t v){memory.set(a,at,std::uint32_t(v)&0xffffff);};
    const auto get=[&](EMemArea a,unsigned at){return lfo::wrap(memory.get(a,at));};
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return lfo::wrap(v.var);};
    lfo::Resources resources;std::ifstream resourceFile(argv[3]);
    if(!lfo::loadResources(resourceFile,resources))return 2;
    for(unsigned i=0;i<129;++i)put(MemArea_Y,0x40082+i,resources.sine[i]);
    for(unsigned i=0;i<110;++i)put(MemArea_Y,0x4696d+i,resources.exponential[i]);
    std::mt19937 rng(280035);
    for(unsigned test=0;test<100000;++test) {
        lfo::State s{lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng())};
        lfo::Descriptor d{lfo::wrap(rng()),0x4f51a,lfo::wrap(rng()),std::int32_t(rng()&0x7fffff),test%2?0x20000u:0u,0};
        if(test%3==1)d.waveform=0x4f525;
        if(test%3==2)d.waveform=0x334;
        if(test<100)d.contour=(test/3)%3==0?0:(test/3)%3==1?0x400000:0x7fffff;
        if(test%100==0){d.waveform=0x334;d.rate=0;d.offset=0;d.contour=0x400000;s.phase=0;}
        unsigned shift=test%8;
        const auto before=s;
        put(MemArea_X,0x50,s.rateBasis);put(MemArea_Y,0x50,s.unusedY0);
        put(MemArea_X,0x51,s.phase);put(MemArea_Y,0x51,s.phaseHistory);
        put(MemArea_X,0x52,s.waveHistory);put(MemArea_Y,0x52,s.randomHistory);
        put(MemArea_X,0x71000,d.rate);put(MemArea_X,0x71001,d.waveform);
        put(MemArea_Y,0x71169,d.contour);put(MemArea_Y,0x7116a,d.flags);
        put(MemArea_Y,0x7116b,d.offset);put(MemArea_Y,0x7116c,0);put(MemArea_Y,0x4856b,shift);
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x50);wr(Reg_R1,0x7101f);wr(Reg_N0,0);
        put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,0x35c);dsp.setPC(0x20000);
        unsigned count=0;while(dsp.getPC().var!=0x20002&&count++<128)dsp.execInterpreter();
        auto output=lfo::service(s,d,shift,&resources);
        if(!output||dsp.getPC().var!=0x20002||get(MemArea_X,0x50)!=s.rateBasis||get(MemArea_Y,0x50)!=s.unusedY0||
           get(MemArea_X,0x51)!=s.phase||get(MemArea_Y,0x51)!=s.phaseHistory||
           get(MemArea_X,0x52)!=s.waveHistory||get(MemArea_Y,0x52)!=s.randomHistory||reg(Reg_A1)!=output->bipolar||reg(Reg_B1)!=output->unipolar) {
            std::cerr<<"mismatch "<<test<<" phase "<<before.phase<<" + "<<d.offset<<" rate "<<d.rate<<" basis "<<s.rateBasis<<'/'<<before.phaseHistory<<" shift "<<shift<<" envelope "<<d.flags<<" contour "<<d.contour<<" native "<<s.phase<<'/'<<s.phaseHistory<<'/'<<output->bipolar<<'/'<<output->unipolar<<" original "<<get(MemArea_X,0x51)<<'/'<<get(MemArea_Y,0x51)<<'/'<<reg(Reg_A1)<<'/'<<reg(Reg_B1)<<'\n';return 1;
        }
    }
    for(unsigned test=0;test<20000;++test) {
        lfo::State s{lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng()),lfo::wrap(rng())};
        lfo::Descriptor d{std::int32_t(rng()&0x7fffff),test%3==0?0x4f51au:test%3==1?0x4f525u:0x334u,0,std::int32_t(rng()&0x7fffff),(test%8)*0x10000u,0};
        lfo::Initialization c;
        c.trigger=test%7==0?-1:std::int32_t(test%2);c.voiceControl=test%4==0?-1:0;
        c.noteSource=std::int32_t(rng()&0x7f0000);c.keyfollowSource=std::int32_t(rng()&0x7f0000);
        c.keyfollowDepth=std::int32_t(rng()&0x3fffff);c.partMode=test%4;c.jitter=lfo::wrap(rng());
        c.priorPhase=lfo::wrap(rng());c.initialPhase=lfo::wrap(rng());c.initialPhaseHistory=lfo::wrap(rng());
        c.initialWaveHistory=lfo::wrap(rng());c.initialRandomHistory=lfo::wrap(rng());
        put(MemArea_X,0x50,s.rateBasis);put(MemArea_Y,0x50,s.unusedY0);
        put(MemArea_X,0x51,s.phase);put(MemArea_Y,0x51,s.phaseHistory);
        put(MemArea_X,0x52,s.waveHistory);put(MemArea_Y,0x52,s.randomHistory);
        put(MemArea_X,0x71000,d.rate);put(MemArea_X,0x71001,d.waveform);
        put(MemArea_Y,0x71169,d.contour);put(MemArea_Y,0x7116a,d.flags);
        put(MemArea_Y,0x7116b,0);put(MemArea_Y,0x7116c,0);put(MemArea_Y,0x7116d,c.keyfollowDepth);
        put(MemArea_X,0x71006,c.initialPhase);put(MemArea_Y,0x7116f,c.initialPhaseHistory);
        put(MemArea_X,0x71007,c.initialWaveHistory);put(MemArea_Y,0x71170,c.initialRandomHistory);
        put(MemArea_X,0x71137,c.partMode);put(MemArea_X,0x71017,c.keyfollowSource);
        put(MemArea_X,0x49238,c.trigger);put(MemArea_X,0x4923a,c.jitter);put(MemArea_X,3,c.noteSource);
        put(MemArea_Y,0x77,c.voiceControl);put(MemArea_Y,0x75,c.priorPhase);
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x47);wr(Reg_R1,0x7101f);wr(Reg_R4,0x71188);wr(Reg_N0,9);
        put(MemArea_P,0x20001,0x360);dsp.setPC(0x20000);
        unsigned count=0;while(dsp.getPC().var!=0x20002&&count++<256)dsp.execInterpreter();
        const auto valid=lfo::initializeUnshared(s,d,c,resources);
        if(!valid||dsp.getPC().var!=0x20002||get(MemArea_X,0x50)!=s.rateBasis||get(MemArea_Y,0x50)!=s.unusedY0||
           get(MemArea_X,0x51)!=s.phase||get(MemArea_Y,0x51)!=s.phaseHistory||
           get(MemArea_X,0x52)!=s.waveHistory||get(MemArea_Y,0x52)!=s.randomHistory) {
            std::cerr<<"init mismatch "<<test<<" flags "<<d.flags<<" trigger "<<c.trigger<<" control "<<c.voiceControl<<" mode "<<c.partMode
                <<" native "<<s.rateBasis<<'/'<<s.phase<<'/'<<s.phaseHistory<<'/'<<s.waveHistory<<'/'<<s.randomHistory
                <<" original "<<get(MemArea_X,0x50)<<'/'<<get(MemArea_X,0x51)<<'/'<<get(MemArea_Y,0x51)<<'/'<<get(MemArea_X,0x52)<<'/'<<get(MemArea_Y,0x52)<<'\n';return 1;
        }
        if(test<128)for(unsigned tick=0;tick<256;++tick) {
            wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R0,0x50);wr(Reg_R1,0x7101f);
            put(MemArea_Y,0x4856b,2);put(MemArea_P,0x20001,0x35c);dsp.setPC(0x20000);
            unsigned instructions=0;while(dsp.getPC().var!=0x20002&&instructions++<128)dsp.execInterpreter();
            const auto output=lfo::service(s,d,2,&resources);
            if(!output||dsp.getPC().var!=0x20002||get(MemArea_X,0x50)!=s.rateBasis||get(MemArea_Y,0x50)!=s.unusedY0||
               get(MemArea_X,0x51)!=s.phase||get(MemArea_Y,0x51)!=s.phaseHistory||
               get(MemArea_X,0x52)!=s.waveHistory||get(MemArea_Y,0x52)!=s.randomHistory||reg(Reg_A1)!=output->bipolar) {
                std::cerr<<"persistent source mismatch scenario "<<test<<" tick "<<tick<<" native "<<s.phase<<'/'<<s.phaseHistory<<'/'<<output->bipolar<<" original "<<get(MemArea_X,0x51)<<'/'<<get(MemArea_Y,0x51)<<'/'<<reg(Reg_A1)<<'\n';return 1;
            }
        }
    }
    std::cout<<"20000 exact unshared LFO2 initializer cases plus 32768 persistent source visits, six state words\n";
    std::cout<<"100000 exact square/contour-sine/triangle LFO2 service visits, six state words plus A1/B1\n";
}

#include "virion/ti2_phase_history.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace p=virion::ti2::phase_history;
static p::Word signedWord(unsigned v){return p::Word(dsp_lab::sign_extend(v&0xffffffu,24));}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream seed(argv[1]);unsigned area,address,value;
    while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
    if(!seed.eof()||memory.get(MemArea_P,0x53045)!=0x62f400||memory.get(MemArea_P,0x4fe7e)!=0x56f000)return 2;
    auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    auto put=[&](EMemArea a,unsigned at,p::Word v){memory.set(a,at,unsigned(v)&0xffffffu);};
    auto get=[&](EMemArea a,unsigned at){return signedWord(memory.get(a,at));};
    auto reg=[&](EReg r){std::int64_t v=0;dsp.readRegToInt(r,v);return unsigned(v);};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    auto run=[&](unsigned pc,unsigned stop){dsp.setPC(pc);unsigned n=0;while(unsigned(dsp.getPC().var)!=stop&&n++<500)dsp.execInterpreter();return n<500;};
    auto saveCache=[&](const p::Cache& cache) {
        put(MemArea_X,0x49a61,cache.serial);
        for(unsigned i=0;i<16;++i) {
            const auto& r=cache.records[i];const unsigned at=0x49a62+5*i;
            put(MemArea_X,at,r.timestamp);put(MemArea_X,at+1,r.part);
            put(MemArea_X,at+2,r.phase.xPhysical1A);put(MemArea_X,at+3,r.phase.yPhysical20);put(MemArea_X,at+4,r.phase.xExpanded5);
        }
    };
    auto matches=[&](const p::Cache& cache) {
        if(get(MemArea_X,0x49a61)!=cache.serial)return false;
        for(unsigned i=0;i<16;++i) {
            const auto& r=cache.records[i];const unsigned at=0x49a62+5*i;
            if(get(MemArea_X,at)!=r.timestamp||get(MemArea_X,at+1)!=r.part||
               get(MemArea_X,at+2)!=r.phase.xPhysical1A||get(MemArea_X,at+3)!=r.phase.yPhysical20||get(MemArea_X,at+4)!=r.phase.xExpanded5)return false;
        }
        return true;
    };
    std::mt19937 random(350035);unsigned releases=0,admissions=0,randoms=0,resets=0;
    constexpr unsigned physical=0x70000,expanded=0x71000,external=0x72000;
    for(unsigned n=0;n<65536;++n) {
        p::Cache cache;
        cache.serial=n%13? signedWord(random()):n%2?-8388608:8388607;
        const auto part=p::Word(n%3?0x74000:0x3fff);
        for(unsigned i=0;i<16;++i)cache.records[i]={signedWord(random()),n%2||i%3?part:part+1,
            {signedWord(random()),signedWord(random()),signedWord(random())}};
        if(n%11==0)for(auto& r:cache.records)r.timestamp=0x7f0000+int(n%65536);
        if(n%7==0)for(auto& r:cache.records){r.timestamp=n%5?1:0;r.part=part;}
        const p::PhaseWords phase{signedWord(random()),signedWord(random()),signedWord(random())};
        auto expected=cache;p::Record fallback{9,8,{7,6,5}};
        auto result=expected.release(part,phase,&fallback);if(!result.applied)return 1;
        reset();saveCache(cache);wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,external);
        put(MemArea_X,physical+0x2b,expanded);put(MemArea_X,physical+0x1a,phase.xPhysical1A);
        put(MemArea_Y,physical+0x20,phase.yPhysical20);put(MemArea_X,expanded+5,phase.xExpanded5);
        if(!run(0x53045,0x1de)||!matches(expected)){std::cerr<<"release "<<n<<" serial="<<get(MemArea_X,0x49a61)<<" expected="<<expected.serial<<'\n';return 1;}
        if(!result.record&&(get(MemArea_X,external)!=fallback.timestamp||get(MemArea_X,external+1)!=fallback.part||
            get(MemArea_X,external+2)!=phase.xPhysical1A||get(MemArea_X,external+3)!=phase.yPhysical20||get(MemArea_X,external+4)!=phase.xExpanded5))return 1;
        if(reg(Reg_R4)!=unsigned(part+(part>=0x4000?0x169:0)))return 1;
        ++releases;
        p::RandomState rng{signedWord(random()),signedWord(random()),signedWord(random())};
        auto wantRandom=rng;auto wantPhase=phase;expected=cache;
        result=expected.admit(part,wantPhase,wantRandom);if(!result.applied)return 1;
        reset();saveCache(cache);wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,external);
        put(MemArea_X,physical+0x2b,expanded);put(MemArea_X,physical+0x1a,phase.xPhysical1A);
        put(MemArea_Y,physical+0x20,phase.yPhysical20);put(MemArea_X,expanded+5,phase.xExpanded5);
        put(MemArea_X,0x4c000,rng.current4C000);put(MemArea_X,0x4c001,rng.increment4C001);put(MemArea_Y,0x46ac3,rng.output46AC3);
        if(!run(0x5305f,0x1de)||!matches(expected)||get(MemArea_X,physical+0x1a)!=wantPhase.xPhysical1A||
            get(MemArea_Y,physical+0x20)!=wantPhase.yPhysical20||get(MemArea_X,expanded+5)!=wantPhase.xExpanded5||
            get(MemArea_X,0x4c000)!=wantRandom.current4C000||get(MemArea_X,0x4c001)!=wantRandom.increment4C001||get(MemArea_Y,0x46ac3)!=wantRandom.output46AC3) {
            std::cerr<<"admit "<<n<<" serial="<<get(MemArea_X,0x49a61)<<" expected="<<expected.serial<<" phase="<<get(MemArea_X,physical+0x1a)<<" expected="<<wantPhase.xPhysical1A<<'\n';return 1;
        }
        if(reg(Reg_R4)!=unsigned(part+(part>=0x4000?0x169:0)))return 1;
        ++admissions;
        reset();const auto next=wantRandom.advance();
        if(!run(0x4fe7e,0x4fe88)||get(MemArea_X,0x4c000)!=*next||get(MemArea_Y,0x46ac3)!=*next)return 1;
        ++randoms;
        if(n%64==0) {
            saveCache(cache);expected.reset();reset();
            if(!run(0x5308d,0x53094)||!matches(expected))return 1;
            ++resets;
        }
    }
    std::cout<<"PASS original phase cache releases="<<releases<<" admissions="<<admissions<<" shared-random="<<randoms<<" reset80="<<resets<<'\n';
}

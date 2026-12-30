#include "virion/ti2_voice_work_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace w=virion::ti2::voice_work;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    unsigned value,at=0x4f000;
    std::ifstream program(argv[1]);while(program>>std::hex>>value)memory.set(MemArea_P,at++,value);
    at=0;std::ifstream internal(argv[2]);while(internal>>std::hex>>value)memory.set(MemArea_P,at++,value);
    if(!program.eof()||!internal.eof())return 2;
    auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    auto put=[&](EMemArea area,unsigned address,w::Word v){memory.set(area,address,unsigned(v)&0xffffffu);};
    auto get=[&](EMemArea area,unsigned address){return w::word24(memory.get(area,address));};
    auto reg=[&](EReg r){std::int64_t result=0;dsp.readRegToInt(r,result);return unsigned(result);};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    auto run=[&](unsigned pc,const auto& stops,unsigned limit=3000){
        dsp.setPC(pc);for(unsigned n=0;n<limit;++n){const unsigned here=dsp.getPC().var;for(auto stop:stops)if(here==stop)return here;dsp.execInterpreter();}return 0u;
    };
    std::mt19937 random(310031);unsigned transitions=0,noteOffs=0,copies=0,allocations=0,rings=0;
    for(unsigned n=0;n<65536;++n) {
        w::Saved bank;for(auto& x:bank.x)x=w::word24(random());
        bank.at(0x1f7e)=w::Word(n%8)*0x10000;bank.at(0x1f7f)=w::Word((n/8)%8)*0x10000;
        bank.at(0x1f86)=w::Word(random()&0x7fffff);const auto shift=n%10;
        const auto original=bank;auto expected=bank;const auto visit=w::beginVisit(expected,shift);
        reset();for(unsigned i=0;i<21;++i)put(MemArea_X,0x1f77+i,bank.x[i]);put(MemArea_Y,0x2b,shift);
        const auto stop=run(0xf51,std::array<unsigned,3>{0xf59,0x543f4,0x54402});
        const auto desired=visit->dispatch==w::Dispatch::graph?0xf59u:visit->dispatch==w::Dispatch::fadeGraph?0x543f4u:0x54402u;
        if(stop!=desired){std::cerr<<"dispatch "<<n<<" pc "<<std::hex<<stop<<" expected "<<desired<<'\n';return 1;}
        for(unsigned i=0;i<21;++i)if(get(MemArea_X,0x1f77+i)!=expected.x[i]){std::cerr<<"transition "<<n<<" word "<<i<<'\n';return 1;}
        if(visit->dispatch==w::Dispatch::fadeGraph&&reg(Reg_Y0)!=visit->graphAdaptiveShift)return 1;
        ++transitions;
        // Original release bridge after R5 resolves the expanded-voice X33.
        auto released=original;w::Word voiceCount=100;w::releaseWork(released,voiceCount);
        reset();wr(Reg_R1,0x70000);wr(Reg_R5,0x72000);
        put(MemArea_X,0x70004,100);put(MemArea_Y,0x72007,original.at(0x1f7e));
        if(!run(0x56517,std::array<unsigned,2>{0x101,0x5651f}))return 2;
        if(get(MemArea_X,0x70004)!=voiceCount||get(MemArea_Y,0x72007)!=released.at(0x1f7e))return 1;
        auto retriggered=original;voiceCount=100;w::retriggerWork(retriggered,voiceCount);
        reset();wr(Reg_R1,0x70000);wr(Reg_R5,0x72000);put(MemArea_X,0x70004,100);
        for(unsigned i=0;i<21;++i)put(MemArea_Y,0x72000+i,original.x[i]);
        if(run(0x564b8,std::array<unsigned,1>{0x564ca})!=0x564ca)return 2;
        if(get(MemArea_X,0x70004)!=voiceCount)return 1;
        for(unsigned i=0;i<21;++i)if(get(MemArea_Y,0x72000+i)!=retriggered.x[i]){std::cerr<<"retrigger "<<n<<" word "<<i<<'\n';return 1;}
        // Actual backing-bank load and save, including formerly omitted last6.
        reset();wr(Reg_R0,0x71000);for(unsigned i=0;i<21;++i)put(MemArea_X,0x71000+i,original.x[i]);
        if(run(0x5441b,std::array<unsigned,1>{0x54425})!=0x54425)return 2;
        for(unsigned i=0;i<21;++i)if(get(MemArea_X,0x1f77+i)!=original.x[i])return 1;
        reset();put(MemArea_X,0x54135,0x72000);
        if(run(0x54426,std::array<unsigned,1>{0x5442e})!=0x5442e)return 2;
        for(unsigned i=0;i<21;++i)if(get(MemArea_X,0x72000+i)!=original.x[i])return 1;
        ++copies;
        bank.at(0x1f89)=w::Word(random()%1536);const auto length=w::Word(1u<<(n%10));
        expected=bank;const auto old=w::advanceRing(expected,length);
        reset();wr(Reg_Y1,bank.at(0x1f89));wr(Reg_X1,0x600);wr(Reg_Y0,length);put(MemArea_X,0x1f89,bank.at(0x1f89));put(MemArea_Y,0x22,length);
        if(run(0xef1,std::array<unsigned,1>{0xf01})!=0xf01)return 2;
        if(get(MemArea_X,0x1f89)!=expected.at(0x1f89)||get(MemArea_X,0x54139)!=*old){std::cerr<<"ring "<<n<<" got "<<get(MemArea_X,0x1f89)<<" expected "<<expected.at(0x1f89)<<'\n';return 1;}
        ++rings;
    }
    for(unsigned n=0;n<8192;++n) {
        w::PhysicalPool pool;
        const auto part=w::Word(0x70000+(n%3)*0x200),note=w::Word((n%128)*65536);
        const auto pedal=w::Word(n%2),velocity=w::Word(n%3?random()&0x7fffff:0);
        const auto count=1+n%55;
        constexpr std::array<w::Word,10> states{-0x40000,-0x20000,-0x10000,0,0x10000,0x20000,0x30000,0x40000,0x50000,0x60000};
        for(unsigned i=0;i<55;++i) {
            auto& voice=pool.voices[i];voice.part=i%5?part:part+0x200;voice.note=i%7?note:note+65536;
            voice.state=states[random()%states.size()];voice.offVelocity=w::word24(random());
        }
        auto expected=pool;expected.noteOff(part,note,pedal,velocity,count);
        reset();wr(Reg_R1,part);wr(Reg_Y1,note);put(MemArea_X,part+0x117,pedal);put(MemArea_X,0x49236,count);put(MemArea_X,0x4923b,velocity);
        for(unsigned i=0;i<55;++i) {
            const auto address=w::PhysicalPool::address(i);const auto& voice=pool.voices[i];
            put(MemArea_X,address+0x2c,voice.part);put(MemArea_X,address+0x2e,voice.note);
            put(MemArea_Y,address+0x2c,voice.state);put(MemArea_Y,address+0x2f,voice.offVelocity);
        }
        if(run(0x53570,std::array<unsigned,1>{0x53599})!=0x53599)return 2;
        for(unsigned i=0;i<55;++i) {
            const auto address=w::PhysicalPool::address(i);
            if(get(MemArea_Y,address+0x2c)!=expected.voices[i].state||get(MemArea_Y,address+0x2f)!=expected.voices[i].offVelocity){std::cerr<<"noteOff "<<n<<" voice "<<i<<'\n';return 1;}
        }
        if(get(MemArea_X,0x4923b)!=0)return 1;++noteOffs;
        // Scan actual55 storage, including no-free and last-slot controls.
        for(unsigned i=0;i<55;++i){pool.voices[i].state=(n%57==i)?w::freeState:0x10000;put(MemArea_Y,w::PhysicalPool::address(i)+0x2c,pool.voices[i].state);}
        reset();const auto free=pool.firstFree();const auto end=run(0x5340b,std::array<unsigned,2>{0x53419,0x1a2});
        if(end!=(free?0x53419u:0x1a2u)||(free&&reg(Reg_R0)!=unsigned(w::PhysicalPool::address(*free))))return 1;
        ++allocations;
    }
    std::cout<<"PASS work transitions="<<transitions<<" saved21 load/save pairs="<<copies<<" ring visits="<<rings<<" noteOff scans="<<noteOffs<<" physical55 scans="<<allocations<<'\n';
}

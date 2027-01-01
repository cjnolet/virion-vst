#include <virion/ti2_canonical_key_scale.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_key_scale;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
static_assert(!g_useJIT,"Matching interpreter reference required");
int main(int argc,char** argv){try {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);
    Memory original(validator,0x100000,0x100000,0x20000);
    auto dspOwner=std::make_unique<DSP>(original,&px,&py);auto& dsp=*dspOwner;
    cm::Owner native;
    {
        s::Owner initial;if(initial.freshOsTirusAllocation()!=s::Status::applied)return 2;
        std::vector<cm::Seed> seeds;std::ifstream input(argv[1]);unsigned area,address,value;
        while(input>>std::hex>>area>>address>>value) {
            original.set(EMemArea(area),address,value);
            seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,address,s::rc::pointer(value)});
        }
        if(!input.eof()||initial.load(seeds.data(),seeds.size())!=s::Status::applied)return 2;
        native=initial.memory();
    }
    const auto fixture=[&](cm::Area area,unsigned address,int value){
        original.set(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,address,unsigned(value)&0xffffffu);
        if(native.write(area,address,value)!=cm::Status::applied)throw std::runtime_error("fixture");
    };
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
    const auto reg=[&](EReg which){TReg24 value;dsp.readReg(which,value);return unsigned(value.var);};
    const auto acc=[&](EReg which){TReg56 value;dsp.readReg(which,value);return dsp_lab::sign_extend(std::uint64_t(value.var)&0xffffffffffffffULL,56);};
    std::mt19937 random(53292533);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,recomputed=0,initialized=0,maskChanges=0;
    constexpr std::array<c::Entry,5> entries{{c::Entry::initialize53285,c::Entry::on53292,c::Entry::off532AF,c::Entry::amounts53301,c::Entry::control53319}};
    std::array<bool,128> onNotes{},offNotes{};std::array<unsigned,5> positives{};
    for(unsigned scene=0;scene<1280;++scene){
        const auto entry=entries[scene%5];const unsigned note=scene>=640?(scene-640)/5:std::array<unsigned,8>{{0,1,11,12,60,69,126,127}}[scene/5%8];
        const int mask=std::array<int,8>{{0,1,0x555,0xaaa,0xfff,0x801,0x800,0x123}}[scene/40%8];
        fixture(cm::Area::x,0x485a3,scene/5%3? -0x10000:0);fixture(cm::Area::x,0x485a4,std::array<int,8>{{0,1,-1,0x10000,0x400000,-8388608,0x7fffff,17}}[scene/5%8]);fixture(cm::Area::x,0x485a6,mask);fixture(cm::Area::x,0x485a7,scene&32?-1:0);
        for(unsigned i=0;i<12;++i){fixture(cm::Area::x,0x49b3e +i,mask&(1u<<i)?1+int(scene%2):0);fixture(cm::Area::x,0x49b50+i,word());fixture(cm::Area::x,0x49b32+i,word());}
        if(entry==c::Entry::on53292)onNotes[note]=true;if(entry==c::Entry::off532AF)offNotes[note]=true;
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.m[0]=0xffffff;initial.y1=int(note)*0x10000;const auto velocity=word();initial.y0=velocity;initial.x0=word();initial.x1=word();const auto input=c::I(word())*0x1000000+(random()&0xffffffu);initial.a=input;initial.b=c::I(word())*0x1000000;
        for(unsigned tick=0;tick<3;++tick){
            initial.y1=int(note)*0x10000;initial.y0=velocity;if(entry==c::Entry::control53319)initial.a=input;
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000){for(unsigned i=0;i<entries.size();++i)positives[i]+=unsigned(dsp.getPC().var)==unsigned(entries[i]);dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};
            const auto status=c::process(entry,result,read,*writes);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));recomputed+=writes->latest(0x49b50).has_value();initialized+=writes->latest(0x49ab2).has_value();maskChanges+=writes->latest(0x485a6).has_value();
        if(native.publish(*writes)!=cm::Status::applied)throw std::runtime_error("publication");
        for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){
            const auto expected=bank==0?result.r[i]:bank==1?result.m[i]:result.n[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checked;
            if(expected!=actual){std::cerr<<"register scene="<<scene<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}
        }
        for(unsigned i=0;i<4;++i){const auto expected=std::array<int,4>{{result.x0,result.x1,result.y0,result.y1}}[i],actual=s::rc::pointer(reg(EReg(Reg_X0+i)));++checked;if(expected!=actual){std::cerr<<"data scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(unsigned i=0;i<2;++i){const auto expected=i?result.b:result.a,actual=acc(i?Reg_B:Reg_A);++checked;if(expected!=actual){std::cerr<<"accumulator scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(auto area:{cm::Area::x,cm::Area::y,cm::Area::p})for(unsigned at=0;at<(area==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++at){
            if(area==cm::Area::p&&at>=0x1ef0&&at<=0x1ef2)continue;
            const auto expected=native.read(area,at);const auto actual=s::rc::pointer(original.get(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,at));++checked;
            if(!expected||*expected!=actual){std::cerr<<"memory scene="<<scene<<" area="<<unsigned(area)<<" address="<<std::hex<<at<<" native="<<(expected?*expected:0)<<" original="<<actual<<'\n';return 1;}
        }
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        if(reg(Reg_SP)!=(0u)||unsigned(stackCount.var)!=(0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    for(auto value:onNotes)if(!value)throw std::runtime_error("missing note-on pitch");for(auto value:offNotes)if(!value)throw std::runtime_error("missing note-off pitch");for(auto count:positives)if(!count)throw std::runtime_error("missing actual key-scale entry");
    if(!recomputed||!initialized||!maskChanges)throw std::runtime_error("missing key-scale positives");
    std::cout<<"PASS native key-scale scenes=1280 retainedVisits="<<visits<<" recomputed="<<recomputed<<" initialized="<<initialized<<" maskChanges="<<maskChanges<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" onNotes=128 offNotes=128 maxError=0; independent physical RAM and complete represented State, actual key mask/count/profile/amount and controller bodies; not note-voice or ordinary playback qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

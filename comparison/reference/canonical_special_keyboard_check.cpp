#include <virion/ti2_canonical_special_keyboard.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_special_keyboard;
namespace bus=virion::ti2::canonical_bus;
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
    std::mt19937 random(53405306);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0;std::array<unsigned,4> positives{};constexpr unsigned reached[]{0x12d,0x5efad,0x5efdf,0x5f02a,0x5f02f,0x5f034,0x5f038,0x5f00e,0x5f071};std::array<unsigned,9> branches{};
    constexpr std::array<c::Entry,4> entries{{c::Entry::on5EF93,c::Entry::off5EFA0,c::Entry::reset5F00E,c::Entry::flags5F071}};
    for(unsigned scene=0;scene<1024;++scene){
        const auto entry=scene<768?entries[scene%2]:entries[2+scene%2];
        const int note=int(scene/2%128)*0x10000+int(scene>=512&&scene<768?0x1234:0);
        fixture(cm::Area::x,0x54132,0x79000);fixture(cm::Area::x,0x5eead,scene>=256&&scene<512?0x79001:0x79000);
        for(unsigned at=0x5eeaf;at<=0x5eeb6;++at)fixture(cm::Area::x,at,word());
        fixture(cm::Area::x,0x5eeb1,std::array<int,3>{{-0x800000,note,0x400000}}[scene/4%3]);fixture(cm::Area::x,0x5eeac,word());
        fixture(cm::Area::x,0x53ec1,std::array<int,4>{{1,0x10000,0x400000,0x7fffff}}[scene/8%4]);
        fixture(cm::Area::x,0x5f04a,std::array<int,4>{{0,0x7fffff,-0x800000,-1}}[scene/2%4]);fixture(cm::Area::x,0x5f04b,std::array<int,4>{{0,0x7fffff,-0x800000,-1}}[scene/8%4]);
        fixture(cm::Area::y,0x16,1);fixture(cm::Area::y,0x17,0x7fffff);fixture(cm::Area::y,0x43,0x400000);
        fixture(cm::Area::x,0x5f159,scene&8?1:0);fixture(cm::Area::x,0x5f158,word());fixture(cm::Area::x,0x5f15a,word());fixture(cm::Area::y,0x53eba,scene&16?1:0);fixture(cm::Area::y,0x53ebb,0);
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.x0=word();initial.x1=word();initial.y1=note;initial.y0=int(1+scene%127)*0x10000;initial.a=123;initial.b=-456;
        const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};
        for(unsigned tick=0;tick<3;++tick){
            initial.y1=note;initial.y0=int(1+scene%127)*0x10000;fixture(cm::Area::x,3,initial.y1);fixture(cm::Area::y,3,initial.y0);
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;do{const auto pc=unsigned(dsp.getPC().var);for(unsigned i=0;i<entries.size();++i)positives[i]+=pc==unsigned(entries[i]);for(unsigned i=0;i<branches.size();++i)branches[i]+=pc==reached[i];dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=0x1ef2&&++steps<100000);if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto status=c::process(entry,result,read,*writes);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));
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
        if(reg(Reg_SP)!=0||unsigned(stackCount.var)!=0||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    for(auto n:positives)if(!n)throw std::runtime_error("missing entry positive");for(auto n:branches)if(!n)throw std::runtime_error("missing special-keyboard branch positive");
    std::cout<<"PASS native special-keyboard scenes=1024 retainedVisits="<<visits<<" checks="<<checked<<" exponential="<<branches[0]<<" divided="<<branches[1]<<" pitched="<<branches[2]<<" start="<<branches[3]<<" stop="<<branches[4]<<" enable="<<branches[5]<<" disable="<<branches[6]<<" reset="<<branches[7]<<" flags="<<branches[8]<<" maximumWrites="<<maximumWrites<<" maxError=0; independent RAM/register-State, actual special note controls, native exponential and transport processing; no incoming MIDI or ordinary playback claim\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

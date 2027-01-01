#include <virion/ti2_canonical_midi_echo.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_midi_echo;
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
    std::mt19937 random(52322430);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,sent=0,blocked=0;bus::Peripherals peripherals;
    constexpr std::array<c::Entry,5> entries{{c::Entry::on523EB,c::Entry::off523ED,c::Entry::first523F0,c::Entry::second523F4,c::Entry::channel52422}};
    for(unsigned scene=0;scene<640;++scene){
        const auto entry=entries[scene%5];const unsigned part=scene&8?0x3000:0x74040;
        fixture(cm::Area::x,0x482be,scene/5%3==0?-1:0);fixture(cm::Area::y,0x48467,int(scene/15%2));fixture(cm::Area::y,0x48466,int(scene/30%16)*0x10000);fixture(cm::Area::x,part+0x116,int(scene/5%16)*0x10000);
        fixture(cm::Area::x,0x480c9,int(scene/10%16)*0x10000);fixture(cm::Area::x,0x480cb,int(scene/20%16)*0x10000);fixture(cm::Area::x,0x29,0x4c800+int(scene%640));
        fixture(cm::Area::x,0x48137,int(scene%128)*0x10000);fixture(cm::Area::x,0x48139,int((scene*37)%128)*0x10000);fixture(cm::Area::y,0x481a8,scene&16?1:0);fixture(cm::Area::y,0x482ea,word());
        px.write(0xffffc2,0x40);const bus::Seed seed{c::Space::x,0xffffc2,s::rc::pointer(px.read(0xffffc2,Instruction(0)))};if(peripherals.prepareActual(&seed,1)!=bus::Status::applied)return 2;
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&32?0x12ffff:0xffffff;}
        initial.r[1]=part;initial.x0=word();initial.x1=word();const auto pitch=std::array<int,6>{{-8388608,-1,0,1,0x3c0000,0x7fffff}}[scene/5%6],velocity=word();const c::I statusWord=s::rc::pointer(0x800000+(scene/5%7)*0x100000);initial.y0=velocity;initial.y1=pitch;initial.a=c::I(word())*0x1000000;initial.b=statusWord*0x1000000;
        for(unsigned tick=0;tick<3;++tick){
            initial.r[1]=part;initial.y0=velocity;initial.y1=pitch;if(entry==c::Entry::channel52422)initial.b=statusWord*0x1000000;
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const bus::ReadView read{&native,&peripherals};
            const auto status=c::process(entry,result,read,*writes);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));sent+=writes->latest(0x29).has_value();blocked+=!writes->size();
        if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("publication");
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
        if(peripherals.read(c::Space::x,0xffffc2)!=s::rc::pointer(px.read(0xffffc2,Instruction(0))))throw std::runtime_error("echo peripheral mismatch");++checked;
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        if(reg(Reg_SP)!=(0u)||unsigned(stackCount.var)!=(0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    if(!sent||!blocked)throw std::runtime_error("missing echo positives/guards");
    std::cout<<"PASS native MIDI echo scenes=640 retainedVisits="<<visits<<" sent="<<sent<<" blocked="<<blocked<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independent physical RAM/I-O and complete represented State, actual channel/controller prefixes and four-word transmission; no host delivery or hardware-clock claim\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

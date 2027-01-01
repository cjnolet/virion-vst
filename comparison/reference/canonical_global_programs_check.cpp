#include <virion/ti2_canonical_global_programs.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_global_programs;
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
    std::mt19937 random(5605430);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,controls=0,snapshots=0;
    for(unsigned scene=0;scene<512;++scene){
        const unsigned part=scene&1?0x72040:0x3000,target=scene%11==0?0x1f38:0x70000;
        const int mode=std::array<int,8>{{0,0x50000,0x60000,0x70000,0x80000,-1,0x60000,0x70000}}[scene/2%8];
        std::array<int,63> bank{};bank[2]=0x100000;bank[3]=mode;bank[0x17]=word();bank[0x1d]=word();bank[0x2c]=0x76000;bank[0x35]=scene&2?1:0;bank[0x36]=int(scene*43);bank[0x3a]=word();bank[0x3b]=word();bank[0x3c]=word();bank[0x3d]=word();
        for(unsigned i=0;i<bank.size();++i){fixture(cm::Area::x,0x1f38+i,bank[i]);fixture(cm::Area::x,0x70000+i,bank[i]);fixture(cm::Area::x,0x74000+i,int(i+1));}
        const int loaded=std::array<int,3>{{0,0x70000,0x74000}}[scene/4%3];
        fixture(cm::Area::y,0x48468,int(part));fixture(cm::Area::x,part+0x126,scene%9==0?0:int(target));
        fixture(cm::Area::x,0x54133,loaded);fixture(cm::Area::x,0x54132,word());fixture(cm::Area::x,0x54136,word());
        fixture(cm::Area::x,0x545fb,scene%5==0?target==0x1f38?loaded:int(target):-1);
        fixture(cm::Area::x,0x54147,scene&4?1:0);fixture(cm::Area::x,0x5412d,int(scene%16));fixture(cm::Area::x,0x548de,int(scene%16)*0x1000);
        for(unsigned at:{0x53eb7u,0x53eb8u,0x53ec0u,0x53ec4u})fixture(cm::Area::y,at,word());
        fixture(cm::Area::y,0x53eba,scene&8?1:0);fixture(cm::Area::y,0x16,1);fixture(cm::Area::y,0x29,int(scene%7));fixture(cm::Area::y,0x48,int(scene%9));
        fixture(cm::Area::x,0x76000,0xe1e);
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.r[7]=0x4a800+scene%512;initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        c::Reject calls;
        for(unsigned tick=0;tick<3;++tick){
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,0x560d8);original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
            const auto status=c::process(c::Entry::selected560D8,result,read,*writes,calls,&stack,0x12345);
            if(!status){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status.status)<<" at="<<std::hex<<status.endpoint<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));controls+=writes->latest(0x1f55).has_value();snapshots+=writes->latest(0x74000).has_value();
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
    if(!controls||!snapshots)throw std::runtime_error("missing selected-program controls");
    std::cout<<"PASS native selected global program scenes=512 retainedVisits="<<visits<<" controlCalls="<<controls<<" snapshots="<<snapshots<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and complete State, actual context swaps and E04/geometry/phase/cost with real graph-end nodes; no arbitrary graph or ordinary playback claim\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

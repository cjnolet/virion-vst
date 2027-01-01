#include <virion/ti2_canonical_global_input_mixer.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_global_input_mixer;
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
    std::mt19937 random(50580554);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,copied=0,bypassed=0;
    for(unsigned scene=0;scene<288;++scene){
        const auto entry=scene>=256||scene&1?c::Entry::copy50580:c::Entry::service50565;
        for(unsigned at=0x4a000;at<0x4e000;++at)fixture(cm::Area::x,at,word());
        const unsigned descriptor=scene&8?0x55440:0x55452;
        for(unsigned i=0;i<4;++i){const auto at=std::array<unsigned,4>{{0x51f00,0x51f03,0x51f42,0x51f45}}[i];fixture(cm::Area::y,at,int(descriptor));fixture(cm::Area::x,at+1,std::array<int,4>{{0,16,6,22}}[i]);}
        fixture(cm::Area::y,0x71000,int(descriptor));fixture(cm::Area::x,0x71001,int(scene%32));
        fixture(cm::Area::y,0x55247,int(0x4a000+std::array<unsigned,7>{{0,1,16,31,0x1f00,0x1ff0,0x1fff}}[scene/2%7]));
        fixture(cm::Area::x,0x5524c,int(scene/14%2));fixture(cm::Area::y,0x27,std::array<int,6>{{0,1,16,31,32,63}}[scene/28%6]);fixture(cm::Area::y,0x16,1);
        fixture(cm::Area::y,0xb52,std::array<int,3>{{0,1,-1}}[scene/6%3]);fixture(cm::Area::y,0x48293,std::array<int,3>{{0,1,-1}}[scene/18%3]);
        const unsigned destination=scene>=256?0x4a000+(scene&1?127:96):scene&2?0x4c240:0x4c200;
        if(scene>=256){fixture(cm::Area::x,0x71001,0);fixture(cm::Area::y,0x55247,0x4a000);fixture(cm::Area::x,0x5524c,0);fixture(cm::Area::y,0x27,0);}
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.r[0]=destination;initial.r[1]=0x71000;initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);c::Reject calls;
        for(unsigned tick=0;tick<3;++tick){
            if(entry==c::Entry::copy50580){initial.r[0]=destination;initial.r[1]=0x71000;}
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};
            const auto status=c::process(entry,result,read,*writes,calls);
            if(!status){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status.status)<<" at="<<std::hex<<status.endpoint<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));copied+=writes->size()!=0;bypassed+=writes->size()==0;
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
    if(!copied||!bypassed)throw std::runtime_error("missing input mixer controls");
    std::cout<<"PASS native global input mixer scenes=288 retainedVisits="<<visits<<" copied="<<copied<<" bypassed="<<bypassed<<" aliasScenes=32 checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and complete State, actual55440/55452 providers and parallel X/Y external alias reads; no ordinary playback or timing claim\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

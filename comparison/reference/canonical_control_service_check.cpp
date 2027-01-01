#include <virion/ti2_canonical_control_service.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_control_service;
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
    std::mt19937 random(192514);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,callbacks=0,maximumWrites=0,completed=0;
    for(unsigned scene=0;scene<736;++scene){
        const unsigned base=scene>=640?0x49951:scene&1?0x499c1:0x49951;
        const auto entry=scene%4?c::Entry::ordinaryC1C:c::Entry::global51A80;
        constexpr std::array<unsigned,3> parts{{0x3000,0x72040,0x74040}};
        for(auto part:parts)for(unsigned offset=0;offset<0x400;++offset){fixture(cm::Area::x,part+offset,0);if(part<0x20000)fixture(cm::Area::y,part+offset,0);}
        for(unsigned i=0;i<3;++i)fixture(cm::Area::x,parts[i]+0xb1,std::array<int,5>{{0,0x10000,0x20000,0x30000,0x40000}}[(scene/8+i)%5]);
        fixture(cm::Area::x,0x71000,0x519b2);fixture(cm::Area::x,0x70fff,word());
        fixture(cm::Area::y,0x481a3,scene%3?0:int(parts[scene%3]));fixture(cm::Area::y,0x481a2,word());fixture(cm::Area::y,0x481a4,word());fixture(cm::Area::y,0x481a8,word());
        fixture(cm::Area::y,0x4856b,std::array<int,16>{{0,1,4,6,8,15,23,24,31,47,55,56,63,64,-1,-8388608}}[(scene/4)%16]);
        for(unsigned row=0;row<16;++row){
            const unsigned at=base+7*row;
            fixture(cm::Area::x,at,(scene+row)%5?0x10000:0);fixture(cm::Area::x,at+1,word());fixture(cm::Area::x,at+2,int(parts[(scene+row)%3]));
            fixture(cm::Area::x,at+3,0x71000);fixture(cm::Area::x,at+4,std::array<int,8>{{0,1,-1,0x10000,0x400000,0x7fffff,-8388608,-0x400000}}[(scene+row)%8]);
            fixture(cm::Area::x,at+5,std::array<int,8>{{0,0x7fffff,-8388608,0x20000,0x10000,-0x10000,0x400000,-0x400000}}[(scene/4+row)%8]);
            fixture(cm::Area::x,at+6,std::array<int,8>{{0,1,-1,0x10000,0x7fffff,-8388608,0x100,-0x100}}[(scene/16+row)%8]);
        }
        if(scene>=512){
            // Real retained catalog descriptors: saturation5040F and Hold51828.
            // Their required owner fields remain independent physical inputs.
            const unsigned part=0x72040,partY=part+0x169;
            fixture(cm::Area::x,part+0xb1,0x10000);fixture(cm::Area::y,0x481a3,0);fixture(cm::Area::y,0x4856b,4);
            fixture(cm::Area::x,0x49236,1);fixture(cm::Area::x,0x7c,0);
            fixture(cm::Area::y,partY+0x24,0x4541c);fixture(cm::Area::y,partY+0x97,part+0xa1+7);fixture(cm::Area::x,part+0x9a,int(scene%9));
            for(unsigned i=0;i<8;++i)fixture(cm::Area::y,partY+0xa1+i,i&1?1:0);
            for(unsigned row=0;row<16;++row){const unsigned at=base+7*row;
                fixture(cm::Area::x,at,0x10000);fixture(cm::Area::x,at+2,int(part));fixture(cm::Area::x,at+3,int(0x47b52+2*((scene+row)&1?49:132)));
                fixture(cm::Area::x,at+4,int((scene+row)%128)*0x10000);fixture(cm::Area::x,at+5,int((scene*3+row)%128)*0x10000);fixture(cm::Area::x,at+6,row&1?0x100:-0x100);
            }
        }
        if(scene>=640){
            fixture(cm::Area::y,0x481a4,scene%4?1:0);fixture(cm::Area::x,0,0x72040);
            fixture(cm::Area::y,0x48295,std::array<int,8>{{0,125,126,127,-1,0x7fffff,-8388608,128}}[(scene-640)/4%8]);
            for(unsigned i=0;i<112;++i)fixture(cm::Area::x,0x499c1+i,0);
        }
        // Global51A80 always selects the original primary bank.
        if(entry==c::Entry::global51A80&&base!=0x49951)throw std::runtime_error("global fixture bank");
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.r[5]=base;initial.n[5]=2;initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        for(unsigned tick=0;tick<4;++tick){
            const auto actualEntry=scene>=640?(scene<704&&tick==0?c::Entry::snapshotBFB:c::Entry::replayC0E):entry;
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            if(tick){initial.r[5]=base;initial.n[5]=2;}
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(actualEntry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};c::Result output;
            c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
            const auto status=c::process(actualEntry,result,read,*writes,output,&stack,0x12345);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            callbacks+=output.callbacks;maximumWrites=std::max(maximumWrites,unsigned(writes->size()));
            for(unsigned row=0;row<16;++row)if(writes->latest(base+7*row)==0)++completed;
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
    if(!callbacks||!completed)throw std::runtime_error("missing positive controls");
    std::cout<<"PASS native global/ordinary control scheduler scenes=736 realReceiverScenes=224 snapshotReplayScenes=96 retainedVisits="<<visits<<" callbacks="<<callbacks<<" completed="<<completed<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and complete State, actual native CB4/store/saturation/Hold receivers, exact signed24 shifts/gates/primary+secondary banks; not ordinary playback or CPU timing\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

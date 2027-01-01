#include "canonical_global_reset_dependencies.hpp"
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_global_reset;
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
    std::mt19937 random(5295231);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,resets=0,outputs=0,nativeHandlers=0,panics=0,allStops=0;
    std::array<unsigned,5> stockVisits{};constexpr std::array<unsigned,5> stockEntries{{0x519b5,0x4fbb7,0x5049a,0x504a5,0x535a3}};
    const std::array<unsigned,6> descriptors{{0x47b4d,0x47b4f,0x47b53,0x47b5f,0x47b67,0x47bd1}};
    std::array<int,6> authentic{};for(unsigned i=0;i<6;++i)authentic[i]=*native.read(cm::Area::x,descriptors[i]+1);
    for(unsigned scene=0;scene<288;++scene){
        const auto entry=std::array<c::Entry,6>{{c::Entry::service52F9D,c::Entry::activity52FB4,c::Entry::replay52FCE,c::Entry::output52E06,c::Entry::frontpanel52E95,c::Entry::clear52E17}}[scene%6];
        fixture(cm::Area::x,0x484a0,std::array<int,12>{{-8388608,-2,-1,0,1,748,749,750,751,0x7ffffe,0x7fffff,-750}}[scene/6%12]);
        fixture(cm::Area::x,0x484b3,std::array<int,8>{{-8388608,-1,0,1,2,749,750,0x7fffff}}[scene/18%8]);
        fixture(cm::Area::x,0x54131,scene&64?0x79000:0);fixture(cm::Area::x,0x54133,0);fixture(cm::Area::x,1,0);
        for(unsigned i=0;i<2;++i){const unsigned at=0x79000+0x1000*i;fixture(cm::Area::x,at+1,i?0:0x7a000);fixture(cm::Area::x,at+2,int(0x100000+0x10000*i));fixture(cm::Area::x,at+3,std::array<int,7>{{0,0x10000,0x20000,0x30000,0x40000,0x60000,0x70000}}[(scene/12+i)%7]);fixture(cm::Area::x,at+0x3e,int(0x70040+0x400*i));}
        fixture(cm::Area::y,0x48467,0);fixture(cm::Area::x,0x4810f,1);fixture(cm::Area::x,0x48111,1);
        for(unsigned i=0;i<6;++i){fixture(cm::Area::x,0x4819b+i,0);fixture(cm::Area::x,descriptors[i],0);fixture(cm::Area::x,descriptors[i]+1,scene<144?0x519b2:authentic[i]);}
        for(unsigned channel=0;channel<16;++channel){const unsigned part=0x70040+0x400*channel;
            for(unsigned i=0;i<0x300;++i)fixture(cm::Area::x,part+i,0);
            fixture(cm::Area::x,0x48469+channel,int(part));fixture(cm::Area::x,part+0x116,int(channel*0x10000));
            fixture(cm::Area::y,part+0x169+0x116,scene&16?0:0x10000);
        }
        fixture(cm::Area::x,0x49236,int(1+scene%55));
        for(unsigned i=0;i<55;++i)fixture(cm::Area::y,0x50+0x32*i+0x2c,std::array<int,6>{{-0x20000,-0x10000,0,0x10000,0x40000,0x50000}}[(scene+i)%6]);
        fixture(cm::Area::x,0x483d7,scene&8?1:0);fixture(cm::Area::x,0x29,0x4c800+scene%0x280);fixture(cm::Area::x,0x480c9,int(scene%16)*0x10000);
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&32?0x12ffff:0xffffff;}
        initial.m[0]=initial.m[1]=initial.m[2]=initial.m[4]=0xffffff;
        initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};const auto program=[&](unsigned at){return native.read(cm::Area::p,at);};reset_reference::Dependencies<decltype(read),decltype(program)> dependencies{&read,&program};
        for(unsigned tick=0;tick<3;++tick){

            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            px.write(0xffffc2,unsigned(*dependencies.transmitControl));
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000){if(scene>=144)for(unsigned i=0;i<stockEntries.size();++i)stockVisits[i]+=unsigned(dsp.getPC().var)==stockEntries[i];dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();c::Result output;
            const auto status=c::process(entry,result,read,*writes,dependencies,output);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));resets+=output.resetMessages;outputs+=output.outputMessages;
        if(unsigned(*dependencies.transmitControl)!=(unsigned(px.read(0xffffc2,Instruction(0)))&0xffffffu))throw std::runtime_error("transmit control mismatch");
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
        if(dependencies.callbacks)throw std::runtime_error("native reset controller escaped to terminal policy");nativeHandlers+=dependencies.nativeHandlers;panics+=dependencies.panics;allStops+=dependencies.allStops;
    }
    for(auto count:stockVisits)if(!count)throw std::runtime_error("missing real stock receiver visit");
    std::cout<<"stockReceiverVisits=";for(auto count:stockVisits)std::cout<<count<<",";std::cout<<"\n";
    if(!resets||!outputs||!nativeHandlers||!panics||!allStops)throw std::runtime_error("missing reset controls");
    std::cout<<"PASS native global reset scenes=288 retainedVisits="<<visits<<" resetMessages="<<resets<<" outputMessages="<<outputs<<" nativeHandlers="<<nativeHandlers<<" externalCallbacks=0"<<" panics="<<panics<<" allStops="<<allStops<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and complete State, actual mirror/controller/key/lifecycle/output dependencies; no ordinary playback or timing claim\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

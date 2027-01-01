#include <virion/ti2_canonical_load_governor.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_load_governor;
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
    std::mt19937 random(410042);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned selected=0,retired=0,maximumWrites=0,visits=0;
    unsigned delayed=0,steals=0,loads=0,qualityRequests=0,utilityCalls=0;
    auto boundWrites=std::make_unique<c::Journal>();
    for(unsigned scene=0;scene<1184;++scene) {
        const bool pair=scene%4==3,prefixOnly=scene%4==0,resumeOnly=scene%4==2;
        const unsigned entry=resumeOnly?0x54902:0x548ea;
        const int measured=std::array<int,8>{{0,1,0x200000,0x2fffff,0x300000,0x400000,0x700000,0x7fffff}}[scene%8];
        fixture(cm::Area::x,0x55248,measured);fixture(cm::Area::x,0x545fc,scene%3?0:measured/2);
        for(unsigned at:{0x548ceu,0x548cfu,0x548d0u,0x548d1u,0x548d2u,0x548d3u,0x548d4u,0x548d5u,0x548d6u,0x548d8u,0x548d9u,0x548dau,0x548dbu,0x545fbu,0x5413cu,0x54144u})fixture(cm::Area::x,at,0);
        fixture(cm::Area::x,0x548cf,int(random()%0x600001));fixture(cm::Area::x,0x548d0,std::array<int,6>{{0,0x10000,0x2fffff,0x300000,0x410000,0x500000}}[(scene/3)%6]);
        fixture(cm::Area::x,0x548d1,int(random()%0x200001));fixture(cm::Area::x,0x548d2,int(random()%0x400001));
        fixture(cm::Area::x,0x548d4,std::array<int,5>{{0,0x100000,0x2fffff,0x300000,0x400000}}[(scene/7)%5]);
        fixture(cm::Area::x,0x548d8,std::array<int,5>{{0,0,1,0x10000,0x40000}}[(scene/13)%5]);
        fixture(cm::Area::x,0x548db,scene%4?0:0x10000);fixture(cm::Area::x,0x548d9,scene%4?0:0x20000);fixture(cm::Area::x,0x548da,scene%4?0:0x10000);
        fixture(cm::Area::x,0x548df,std::array<int,5>{{0,1,0x8000,0x400000,0x7fffff}}[(scene/11)%5]);fixture(cm::Area::x,0x548e0,std::array<int,5>{{0,1,0x8000,0x400000,0x7fffff}}[(scene/17)%5]);
        fixture(cm::Area::x,0x545fb,scene&1?-1:0);fixture(cm::Area::x,0x5413c,word());
        fixture(cm::Area::x,0x54131,0);fixture(cm::Area::x,0x54134,0);fixture(cm::Area::x,0x5412e,0);
        fixture(cm::Area::x,0x49236,0);fixture(cm::Area::x,0x54143,0);fixture(cm::Area::x,0x54ab3,0);fixture(cm::Area::x,0x54ab4,0);fixture(cm::Area::x,0x54ab5,0);
        fixture(cm::Area::x,0x54a2f,0);fixture(cm::Area::x,0x54a2c,-1);fixture(cm::Area::x,0x54a2d,-1);fixture(cm::Area::x,0x545fd,0);
        fixture(cm::Area::y,0x28,64);fixture(cm::Area::y,0x29,6);fixture(cm::Area::y,0x2a,64);fixture(cm::Area::y,0x2b,6);fixture(cm::Area::y,0x16,1);fixture(cm::Area::y,0x17,0x7fffff);fixture(cm::Area::y,0x4a,word());
        fixture(cm::Area::x,0x5524a,0);fixture(cm::Area::y,0x55247,0x4a000);fixture(cm::Area::x,0x55249,std::array<int,4>{{-1,0,0x400000,0x700000}}[(scene/19)%4]);
        if(scene>=1024&&scene<1152){
            // Authored real retained-work record, declared nonphysical program.
            // P544EE selects it and performs the actual deferred-fade steal.
            fixture(cm::Area::x,0x548d4,0x400000);fixture(cm::Area::x,0x548d0,0x440000);fixture(cm::Area::x,0x548cf,0x500000);
            fixture(cm::Area::x,0x548d8,0);fixture(cm::Area::x,0x548d9,0);fixture(cm::Area::x,0x548da,0);fixture(cm::Area::x,0x548db,0);
            for(unsigned i=0;i<21;++i)fixture(cm::Area::x,0x72000+i,0);
            fixture(cm::Area::x,0x54134,0x72000);fixture(cm::Area::x,0x72000,0x70000);
            fixture(cm::Area::x,0x72007,0x20000);fixture(cm::Area::x,0x72008,0x10000);fixture(cm::Area::x,0x72010,scene%2?0x10000:0);
            fixture(cm::Area::x,0x54133,0x70000);fixture(cm::Area::x,0x54132,0x70000);
            fixture(cm::Area::x,0x1f3a,0);fixture(cm::Area::x,0x1f3d,1);fixture(cm::Area::x,0x1f3c,1);fixture(cm::Area::x,0x1f40,0);
            fixture(cm::Area::x,0x1f42,0);fixture(cm::Area::x,0x1f5b,0x200000);fixture(cm::Area::x,0x54142,0);
        }
        if(scene>=1088&&scene<1152){
            // Actual immediate-retirement path of a selected nonphysical work
            // record. Its declared allocation chain and resource queue are empty.
            fixture(cm::Area::x,0x72008,0x50000);fixture(cm::Area::x,0x5412e,1);
            fixture(cm::Area::x,0x1f43,0x72000);fixture(cm::Area::x,0x1f44,0x72000);fixture(cm::Area::x,0x5413c,0);
            for(unsigned i=0;i<4;++i)fixture(cm::Area::x,0x53b09+i,0);
        }
        if(scene>=1152){
            // All four API histories at exact signed24 RNG endpoints, including
            // the zero-count DO loop. Consume the same preceding RNG draws.
            fixture(cm::Area::x,0x55248,0);fixture(cm::Area::x,0x548d8,0);
            fixture(cm::Area::y,0x4a,std::array<int,8>{{-8388608,-8388607,-1,0,1,8388606,8388607,0x400000}}[(scene-1152)/4]);
        }
        if(resumeOnly)fixture(cm::Area::x,0x548ce,measured-(scene%3?0:measured/2));
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&8?0x12ffff:0xffffff;}
        initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        initial.r[7]=0x4a800+std::array<unsigned,8>{{0,7,8,3576,3584,4096,7000,8191}}[(scene/23)%8];
        wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
        for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
        for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
        for(unsigned part=0;part<(pair?2u:1u);++part){
        const bool prefix=prefixOnly||(pair&&!part);
        if(pair&&part){initial.r[7]=0x4a800+((initial.r[7]-0x4a800+256)&0x1fffu);wr(Reg_R7,initial.r[7]);}
        if(!part){
        original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,entry);original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);}

        const unsigned stop=prefix?0x54902u:0x1ef2u;
        unsigned steps=0,actualDelay=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<100000){const auto pc=unsigned(dsp.getPC().var);const auto before=dsp.getInstructionCounter();dsp.execInterpreter();if(pc==0x548f7)actualDelay+=unsigned(dsp.getInstructionCounter()-before-1);}
        if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("original watchdog");
        auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};
        c::Frontier frontier;const auto status=c::process(prefix?c::Entry::prefix548EA:resumeOnly||part?c::Entry::resume54902:c::Entry::service548EA,result,read,*writes,frontier);delayed+=frontier.delayNops!=0;steals+=frontier.steals;loads+=frontier.loads;qualityRequests+=frontier.qualityRequests;if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" entry="<<std::hex<<entry<<" status="<<unsigned(status)<<'\n';return 1;}
        if(!prefix&&!resumeOnly&&!part&&scene%2){
            auto bound=initial;boundWrites->clear();virion::ti2::canonical_frame_utilities::Reject reject;
            const auto resultBound=virion::ti2::canonical_frame_utilities::process(0x548ea,bound,read,*boundWrites,reject);
            if(!resultBound||bound.r!=result.r||bound.n!=result.n||bound.m!=result.m||bound.a!=result.a||bound.b!=result.b||bound.x0!=result.x0||bound.x1!=result.x1||bound.y0!=result.y0||bound.y1!=result.y1||boundWrites->size()!=writes->size())throw std::runtime_error("native utility binding mismatch");
            for(unsigned i=0;i<writes->size();++i)if(writes->at(i)->address!=boundWrites->at(i)->address||writes->at(i)->value!=boundWrites->at(i)->value)throw std::runtime_error("utility journal mismatch");
            ++utilityCalls;
        }
        if(frontier.delayNops!=actualDelay)throw std::runtime_error("busy-delay scene="+std::to_string(scene)+" part="+std::to_string(part)+" native="+std::to_string(frontier.delayNops)+" actual="+std::to_string(actualDelay));
        if(scene>=1024&&writes->latest(0x72007)==0x10000)++selected;
        if(scene>=1088&&writes->latest(0x5412e)==0&&writes->latest(0x54134)==0)++retired;maximumWrites=std::max(maximumWrites,unsigned(writes->size()));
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
        if(reg(Reg_SP)!=(prefix?1u:0u)||unsigned(stackCount.var)!=(prefix?1u:0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
        initial=result;++visits;
        }
    }
    if(!utilityCalls||!retired||!selected||!delayed||!steals||!loads||!qualityRequests)throw std::runtime_error("missing governor positive control");
    std::cout<<"PASS native governor CPU body/prefix full State and physical memory scenes=1184 busyPrefixEdges=8 visits="<<visits<<" checks="<<checked<<" delayed="<<delayed<<" stealCalls="<<steals<<" selectedSteals="<<selected<<" retired="<<retired<<" loads="<<loads<<" qualityRequests="<<qualityRequests<<" utilityCalls="<<utilityCalls<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained native RAM, actual profile/quality bodies and real empty and selected nonphysical retained-work scans; no host-time or ordinary renderer claim\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

#include <virion/ti2_canonical_pending_release.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_pending_release;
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
    std::mt19937 random(53632565);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,releases=0,decrements=0,queued=0;
    constexpr std::array<unsigned,3> parts{{0x3000,0x74040,0x76040}},programs{{0x78000,0x79000,0x7a000}};
    for(unsigned scene=0;scene<320;++scene){
        const auto entry=std::array<c::Entry,3>{{c::Entry::service53632,c::Entry::queue53045,c::Entry::work5650F}}[scene%3];
        const unsigned count=scene>=288?55:std::array<unsigned,6>{{0,1,2,17,54,55}}[scene/3%6],loaded=scene/9%3;
        std::array<int,3> counters{};
        for(unsigned i=0;i<3;++i){fixture(cm::Area::x,parts[i]+0x126,int(programs[i]));fixture(cm::Area::x,programs[i]+4,0);}
        for(unsigned row=0;row<55;++row){const unsigned physical=0x50+0x32*row,expanded=0x45c80+0x3b*row,work=0x72000+0x20*row;
            const unsigned owner=(scene+row)%3;const int state=std::array<int,7>{{-0x40000,-0x20000,-0x10000,0,0x10000,0x30000,0x50000}}[(scene/3+row)%7];
            const int workState=std::array<int,7>{{-0x10000,0,0x10000,0x20000,0x30000,0x40000,0x50000}}[(scene/9+row)%7];counters[owner]+=workState>0x20000;
            fixture(cm::Area::x,physical+0x2b,int(expanded));fixture(cm::Area::x,physical+0x2c,int(parts[owner]));fixture(cm::Area::y,physical+0x2c,state);
            fixture(cm::Area::x,physical+0x1a,word());fixture(cm::Area::y,physical+0x20,word());fixture(cm::Area::x,expanded+5,word());fixture(cm::Area::x,expanded+0x33,int(work));fixture(cm::Area::y,work+7,workState);
            fixture(cm::Area::x,physical+0x30,count>1&&row<count&&scene&8?int(0x50+0x32*((row+1)%count)):0);
        }
        for(unsigned i=0;i<3;++i)fixture(cm::Area::x,programs[i]+4,counters[i]);
        fixture(cm::Area::x,0x54133,int(programs[loaded]));fixture(cm::Area::x,0x1f3c,counters[loaded]);fixture(cm::Area::x,0x54132,word());fixture(cm::Area::x,0x54136,word());fixture(cm::Area::x,0x1f3a,0x100000);
        fixture(cm::Area::x,0x49236,int(count));fixture(cm::Area::x,0x4923c,count&&scene&4?int(0x50+0x32*(scene%count)):0);
        fixture(cm::Area::x,0x49a61,std::array<int,6>{{0,1,-1,0x7fffff,-8388608,0x10000}}[scene/18%6]);
        for(unsigned i=0;i<16;++i)for(unsigned field=0;field<5;++field)fixture(cm::Area::x,0x49a62+5*i+field,field?word():scene&32?0x7f0000:int((15-i)/2));
        if(scene>=288){
            // Tight full-pool budget: every actual physical identity is pending
            // and owns work above state2. All55 real decrements must finish.
            counters={};
            for(unsigned row=0;row<55;++row){fixture(cm::Area::y,0x50+0x32*row+0x2c,-0x10000);fixture(cm::Area::y,0x72000+0x20*row+7,0x40000);++counters[(scene+row)%3];}
            for(unsigned i=0;i<3;++i)fixture(cm::Area::x,programs[i]+4,counters[i]);fixture(cm::Area::x,0x1f3c,counters[loaded]);
        }
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        const unsigned selected=scene%55,part=parts[(scene+selected)%3];initial.r[0]=0x50+0x32*selected;initial.r[1]=part;initial.r[4]=part<0x4000?part:part+0x169;initial.n[4]=0x169;
        initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        for(unsigned tick=0;tick<3;++tick){
            if(entry!=c::Entry::service53632){initial.r[0]=0x50+0x32*selected;initial.r[1]=part;initial.r[4]=part<0x4000?part:part+0x169;}
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};c::Result output;
            const auto status=c::process(entry,result,read,*writes,output);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));releases+=output.releases;decrements+=output.workDecrements;queued+=writes->latest(0x49a61).has_value();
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
    if(!releases||!decrements||!queued)throw std::runtime_error("missing pending-release controls");
    std::cout<<"PASS native pending release scenes=320 fullPoolScenes=32 retainedVisits="<<visits<<" releases="<<releases<<" workDecrements="<<decrements<<" queueCalls="<<queued<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and complete State, all55 physical identities, actual queue/part/work bindings and deferred marker/pair histories; no ordinary playback or timing claim\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

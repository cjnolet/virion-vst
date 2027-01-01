#include <virion/ti2_canonical_arpeggiator.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_arpeggiator;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
static_assert(!g_useJIT,"Matching interpreter reference required");
struct Calls {unsigned count=0;template<class Read,class Writes>c::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return c::Status::unsupportedCall;}};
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
    std::mt19937 random(5148560);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,pulses=0,programVisits=0,chordOnVisits=0,typeSkipVisits=0;std::array<unsigned,23> originalEntries{};
    constexpr std::array<c::Entry,23> entries{{c::Entry::service5148C,c::Entry::programs560A6,c::Entry::pulse514FD,c::Entry::noteWords51569,c::Entry::retrigger51585,c::Entry::compact517DD,c::Entry::on5159F,c::Entry::on515A3,c::Entry::off515BF,c::Entry::played515CB,c::Entry::random515E6,c::Entry::chord51600,c::Entry::direction51601,c::Entry::up51607,c::Entry::up51608,c::Entry::down51622,c::Entry::findUp51610,c::Entry::findDown5162A,c::Entry::wrapUp5163B,c::Entry::wrapDown5166F,c::Entry::compile5186A,c::Entry::user5191F,c::Entry::align51597}};
    for(unsigned scene=0;scene<880;++scene){
        const auto entry=scene>=832?c::Entry::programs560A6:scene>=768?c::Entry::pulse514FD:scene>=736?std::array<c::Entry,3>{{c::Entry::wrapUp5163B,c::Entry::wrapDown5166F,c::Entry::direction51601}}[scene%3]:entries[scene%entries.size()];const unsigned count=scene>=736?1+scene%16:scene/20%17;
        const std::array<unsigned,2> parts{{scene&8?0x3000u:0x70040u,0x74040}},programs{{0x79000,0x7a000}};
        const unsigned selected=scene%2,part=parts[selected],partY=part<0x4000?part:part+0x169;
        for(unsigned index=0;index<2;++index){const unsigned at=parts[index],ay=at<0x4000?at:at+0x169,program=programs[index],pattern=0x78000+0x100*index;
            for(unsigned field=0;field<0x300;++field){fixture(cm::Area::x,at+field,0);if(at<0x4000)fixture(cm::Area::y,at+field,0);}
            for(unsigned field=0;field<0x3f;++field)fixture(cm::Area::x,program+field,0);
            fixture(cm::Area::x,program+1,index?0:programs[1]);fixture(cm::Area::x,program+2,int(0x100000+index*0x10000));fixture(cm::Area::x,program+3,int(scene/20%(entry==c::Entry::programs560A6?8:6))*0x10000);fixture(cm::Area::x,program+0x3e,int(at));
            fixture(cm::Area::x,program+0x10,word());fixture(cm::Area::x,program+0x3a,int(scene%4));fixture(cm::Area::x,program+0x3b,word());fixture(cm::Area::x,program+0x3c,int(scene%4)*0x10000);
            fixture(cm::Area::x,at+0x126,int(program));fixture(cm::Area::x,at+0x95,0x51607);fixture(cm::Area::x,at+0x96,int(scene%4));fixture(cm::Area::y,ay+0x96,int(scene/60%4));
            fixture(cm::Area::x,at+0x97,int(at+0xa1+(count?scene%count:0)));fixture(cm::Area::y,ay+0x97,int(at+0xa1+count));fixture(cm::Area::x,at+0x98,std::array<int,4>{{0,0x3c0000,0x7f0000,0x640000}}[scene/20%4]);fixture(cm::Area::y,ay+0x98,scene&4?0x51608:0x51622);
            fixture(cm::Area::x,at+0x99,std::array<int,4>{{-1,0,1,-0x10000}}[scene/20%4]);fixture(cm::Area::y,ay+0x99,0);
            fixture(cm::Area::x,at+0x9b,std::array<int,5>{{-1,0,1,0x400000,0x7fffff}}[scene/20%5]);fixture(cm::Area::y,ay+0x9b,int(scene%1024));fixture(cm::Area::x,at+0x9c,std::array<int,4>{{-1,0,1,2}}[scene/20%4]);fixture(cm::Area::x,at+0x9d,int(pattern+scene%4));fixture(cm::Area::y,ay+0x9d,int(scene%16));fixture(cm::Area::y,ay+0x9e,int(pattern));fixture(cm::Area::x,at+0x9f,scene/23%3==0?0:scene/23%3==1?int(1+scene%63)*0x10000+1:2);
            if(entry==c::Entry::align51597)fixture(cm::Area::x,at+0x9f,int(1+scene%63)*0x10000);
            fixture(cm::Area::y,ay+0x9c,*native.read(cm::Area::x,0x48576+scene%17)*64);fixture(cm::Area::y,ay+0x9f,int(16+scene%112)*0x10000);fixture(cm::Area::x,at+0xa0,0x400000+int(scene%128)*16384);fixture(cm::Area::y,ay+0xa0,0x400000-int(scene%128)*16384);fixture(cm::Area::x,at+0x9e,96);
            for(unsigned i=0;i<4;++i){fixture(cm::Area::x,pattern+0x81+3*i,0x400000);fixture(cm::Area::x,pattern+0x82+3*i,int(1+(i+scene)%4)*0x10000);fixture(cm::Area::x,pattern+0x83+3*i,int(48+i)*0x10000);}fixture(cm::Area::x,pattern+0x81+12,-0x10000);
            for(unsigned key=0;key<=16;++key){fixture(cm::Area::x,at+0xa1+key,int(36+(key*7)%13)*0x10000);fixture(cm::Area::y,ay+0xa1+key,scene&64&&key%3==0?-0x10000:0x640000);}
            for(unsigned i=0;i<6;++i)fixture(cm::Area::x,pattern+i,std::array<int,6>{{0x640001,-2,0,0x500003,-3,-0x10000}}[i]);
        }
        if(scene>=736&&scene<832)for(unsigned index=0;index<2;++index){const auto at=parts[index],ay=at<0x4000?at:at+0x169,pattern=0x78000+0x100*index;
            fixture(cm::Area::x,at+0x95,scene>=768?0x51600:0x51601);
            if(scene>=768){fixture(cm::Area::x,at+0x9c,0);fixture(cm::Area::x,at+0x9d,int(pattern));for(unsigned i=0;i<5;++i)fixture(cm::Area::x,pattern+i,i==4?-0x10000:int(1+i));}
            fixture(cm::Area::y,ay+0x99,0);
        }
        if(scene>=832)for(unsigned index=0;index<2;++index)fixture(cm::Area::x,programs[index]+2,std::array<int,6>{{-1,0,0xf0000,0x100000,0x110000,0x1f0000}}[(scene-832+index)%6]);
        const unsigned loaded=scene&16?programs[0]:0;fixture(cm::Area::x,0x54131,scene&32?0:programs[0]);fixture(cm::Area::x,0x54133,int(loaded));fixture(cm::Area::x,1,0);
        if(loaded)for(unsigned field=0;field<0x3f;++field)fixture(cm::Area::x,0x1f38+field,*native.read(cm::Area::x,loaded+field));
        fixture(cm::Area::x,0,int(part));fixture(cm::Area::y,0,int(partY));fixture(cm::Area::x,0x46eae,int(part+0xa1));fixture(cm::Area::x,0x46eb0,0x640001);fixture(cm::Area::x,0x48113,0);
        fixture(cm::Area::y,0x35,int(scene%17)*0x8000);fixture(cm::Area::y,0x36,word());fixture(cm::Area::y,0x37,int(scene%5)*0x10000);fixture(cm::Area::y,0x16,1);fixture(cm::Area::y,0x17,7);fixture(cm::Area::x,0x53ebd,0x400000);fixture(cm::Area::y,0x55865,0x10000);fixture(cm::Area::y,0x5586b,int(scene%2048));
        fixture(cm::Area::y,0x53eb7,*native.read(cm::Area::y,0x35));fixture(cm::Area::y,0x53eb8,*native.read(cm::Area::y,0x36));fixture(cm::Area::y,0x53ec0,*native.read(cm::Area::y,0x37));fixture(cm::Area::y,0x53eba,std::array<int,3>{{-1,0,1}}[scene/20%3]);
        fixture(cm::Area::x,0x47e4f,int(scene%32)*0x10000);fixture(cm::Area::y,0x48573,int(scene%24));
        for(unsigned i=0;i<32;++i){fixture(cm::Area::x,0x47e51+6*i,int(1+(scene+i)%127)*0x10000);fixture(cm::Area::x,0x47e53+6*i,int((scene+3*i)%128)*0x10000);fixture(cm::Area::x,0x47e55+6*i,(scene+i)%3?0x10000:0);}
        fixture(cm::Area::x,0x4c000,word());fixture(cm::Area::x,0x4c001,word());fixture(cm::Area::x,0x49236,int(1+scene%55));
        for(unsigned i=0;i<55;++i){fixture(cm::Area::x,0x50+0x32*i+0x2c,int(parts[i%2]));fixture(cm::Area::y,0x50+0x32*i+0x2c,std::array<int,5>{{-0x40000,-0x10000,0,0x10000,0x50000}}[(scene+i)%5]);}
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.r[1]=part;initial.r[4]=partY;initial.n[1]=0xa1;initial.x0=word();initial.x1=word();initial.y0=0x640000;initial.y1=entry==c::Entry::compile5186A?int(1+scene%63)*0x10000:entry==c::Entry::user5191F?0:0x3c0000;
        initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);Calls calls;
        for(unsigned tick=0;tick<3;++tick){
            initial.r[1]=part;initial.r[4]=partY;initial.n[1]=0xa1;
            // Actual compiler callers supply flags in Y1 on each invocation;
            // returned pitch/release scratch is not a subsequent flags input.
            if(entry==c::Entry::compile5186A)initial.y1=int(1+scene%63)*0x10000;
            if(entry==c::Entry::user5191F)initial.y1=0;
            fixture(cm::Area::x,0,int(part));fixture(cm::Area::y,0,int(partY));fixture(cm::Area::x,0x46eae,int(part+0xa1));
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000){const auto pc=unsigned(dsp.getPC().var);for(unsigned i=0;i<entries.size();++i)originalEntries[i]+=pc==unsigned(entries[i]);chordOnVisits+=pc==0x51544;if(pc==0x560b2&&acc(Reg_A)<c::I(0x100000)*0x1000000)++typeSkipVisits;dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog scene="+std::to_string(scene)+" tick="+std::to_string(tick)+" entry="+std::to_string(unsigned(entry))+" pc="+std::to_string(unsigned(dsp.getPC().var)));
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};c::Result output;
            const auto status=c::process(entry,result,read,*writes,calls,output);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));pulses+=output.pulses;programVisits+=output.programs;if(calls.count)throw std::runtime_error("unqualified terminal call");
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
    for(auto count:originalEntries)if(!count)throw std::runtime_error("missing original entry positive");
    if(!typeSkipVisits)throw std::runtime_error("missing nonpart program guard positive");
    if(!chordOnVisits)throw std::runtime_error("missing chord control positive");
    if(!pulses||!programVisits)throw std::runtime_error("missing arp controls");
    std::cout<<"PASS native arp State scenes=880 retainedVisits="<<visits<<" pulses="<<pulses<<" programVisits="<<programVisits<<" compilerVisits="<<originalEntries[20]<<" userVisits="<<originalEntries[21]<<" chordOnVisits="<<chordOnVisits<<" typeSkipVisits="<<typeSkipVisits<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and State, native mode51607 clock/pulse/key/selection and actual program/part admission, all23 original entry positives and native factory/user compile plus chord loops; no external note-voice callbacks qualified\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

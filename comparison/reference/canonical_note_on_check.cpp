#include <virion/ti2_canonical_note_on.hpp>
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
namespace c=virion::ti2::canonical_note_on;
namespace bus=virion::ti2::canonical_bus;
namespace arp=virion::ti2::canonical_arpeggiator;
struct ArpReject {unsigned count=0;template<class Read,class Writes>arp::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return arp::Status::unsupportedCall;}};
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
static_assert(!g_useJIT,"Matching interpreter reference required");
int main(int argc,char** argv){try {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;PeripheralsNop px,py;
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
    std::mt19937 random(53379534);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,allocations=0,initialized=0,queued=0,skipped=0,originalAllocations=0,originalInitializations=0,originalQueued=0,originalExhaustions=0,arpOns=0,contextWitnesses=0,contextKinds=0;std::array<unsigned,11> positives{};bus::Peripherals peripherals;if(peripherals.prepareActual(nullptr,0)!=bus::Status::applied)return 2;unsigned commandWords=0;
    constexpr std::array<c::Entry,11> entries{{c::Entry::on53379,c::Entry::physical53385,c::Entry::single533D5,c::Entry::pair533DE,c::Entry::fresh5340B,c::Entry::filtered5346B,c::Entry::forced53476,c::Entry::retained5347D,c::Entry::legato5348D,c::Entry::update534F5,c::Entry::queued53DE9}};
    for(unsigned scene=0;scene<1152;++scene){
        const auto entry=scene>=704?c::Entry(scene<768?0x515a3:scene<832?0x514fd:scene<896?0x560a6:scene<960?0x514fd:0x560a6):entries[scene%entries.size()];const unsigned part=scene&8?0x3000:0x72040,partY=part<0x4000?part:part+0x169,program=0x79000;
        for(unsigned at=0x1f38;at<=0x1f8b;++at)fixture(cm::Area::x,at,0);
        for(unsigned at=0;at<0x400;++at){fixture(cm::Area::x,part-0x40+at,0);if(part<0x4000)fixture(cm::Area::y,part-0x40+at,0);}
        fixture(cm::Area::x,0x1f3b,0x30000);fixture(cm::Area::x,0x1f3a,0x100000);fixture(cm::Area::x,0x1f76,part);fixture(cm::Area::x,part+0x126,program);fixture(cm::Area::x,0x54133,program);fixture(cm::Area::x,0x54132,program);fixture(cm::Area::x,0x54136,0x100000);
        fixture(cm::Area::x,0x1f52,int(scene%1536));fixture(cm::Area::x,0x1f5b,int(scene%16)*0x10000);fixture(cm::Area::x,0x54134,0);fixture(cm::Area::x,0x54135,0x74000);fixture(cm::Area::x,0x54141,0);fixture(cm::Area::x,0x54142,0);
        fixture(cm::Area::x,0x53983,0x80000);fixture(cm::Area::x,0x53984,0x10000);fixture(cm::Area::x,0x53b03,0x53983);fixture(cm::Area::x,0x53b04,0x53985);fixture(cm::Area::x,0x53b05,0x53b03);fixture(cm::Area::x,0x53b06,0x10000);for(unsigned at=0x53b08;at<=0x53b0d;++at)fixture(cm::Area::x,at,0);
        fixture(cm::Area::x,0x49235,100);fixture(cm::Area::x,0x49236,1);fixture(cm::Area::x,0x49237,0x50);fixture(cm::Area::x,0x49238,0);fixture(cm::Area::x,0x4923b,scene&16?0:0x200000);
        const bool retained=entry==c::Entry::legato5348D||entry==c::Entry::update534F5;const bool exhaust=scene>=640&&scene<704;
        for(unsigned i=0;i<55;++i){const unsigned at=0x50+0x32*i,expanded=0x94000+0x100*i,work=0x74000+0x40*i;
            for(unsigned f=0;f<0x32;++f){fixture(cm::Area::x,at+f,0);fixture(cm::Area::y,at+f,0);}for(unsigned f=0;f<0x3b;++f)fixture(cm::Area::x,expanded+f,0);for(unsigned f=0;f<0x15;++f)fixture(cm::Area::x,work+f,0);
            fixture(cm::Area::x,at+0x2b,expanded);fixture(cm::Area::x,expanded+0x33,work);fixture(cm::Area::x,at+0x2c,part);fixture(cm::Area::x,at+0x2d,int(i));fixture(cm::Area::x,at+0x2f,0x400000);
            fixture(cm::Area::y,at+0x2c,exhaust?0x50000:retained&&i==0?std::array<int,5>{{-0x20000,-0x10000,0,0x10000,0x30000}}[scene/11%5]:-0x40000);fixture(cm::Area::y,work+7,int(scene%5)*0x10000);fixture(cm::Area::y,work+8,int(scene%6)*0x10000);
        }
        if(exhaust)fixture(cm::Area::x,0x49236,55);
        fixture(cm::Area::x,0x1f3d,retained?1:0);fixture(cm::Area::x,part+0x111,scene&32?1:0);fixture(cm::Area::x,part+0xf,scene&16?1:0);fixture(cm::Area::x,part+0x93,scene/44%3==0?0x20000:0);fixture(cm::Area::x,part+0xb1,scene/33%3==0?0x30000:0);
        fixture(cm::Area::y,partY+0x117,retained?0:int(scene/11%4)*0x10000);fixture(cm::Area::y,partY+0x118,std::array<int,4>{{0,0x10000,0x30000,0x50000}}[scene/22%4]);fixture(cm::Area::y,partY+0x112,scene&64?1:0);fixture(cm::Area::y,partY+0x11b,part+0x11c);fixture(cm::Area::y,0x16,1);fixture(cm::Area::y,0x17,0x7fffff);
        for(unsigned lane=0;lane<3;++lane){fixture(cm::Area::x,part-0x26+8*lane,0x334);fixture(cm::Area::y,partY-0x26+8*lane,0x20000);fixture(cm::Area::y,partY-0x24+8*lane,0);}
        fixture(cm::Area::x,0x485a4,0);fixture(cm::Area::x,0x49a61,word());fixture(cm::Area::x,0x4c000,word());fixture(cm::Area::x,0x4c001,word());for(unsigned i=0;i<80;++i)fixture(cm::Area::x,0x49a62+i,0);
        for(unsigned i=0;i<112;++i)fixture(cm::Area::x,0x49951+i,0);fixture(cm::Area::x,0x55248,0);fixture(cm::Area::x,0x55865,0x10000);fixture(cm::Area::x,0x55868,0x10000);fixture(cm::Area::x,0x54145,0x10000);fixture(cm::Area::y,0x2a,64);fixture(cm::Area::x,0x548d8,0);fixture(cm::Area::x,0x548d4,scene&16?0x300000:0);fixture(cm::Area::x,0x54144,0);fixture(cm::Area::x,0x545fc,0);fixture(cm::Area::x,0x548cf,0x100000);fixture(cm::Area::x,0x548db,0);fixture(cm::Area::x,0x548d5,0x20000);
        fixture(cm::Area::x,0x48293,scene/55%4==0?1:0);fixture(cm::Area::x,0x53c58,0);fixture(cm::Area::x,0x53c60,scene&8?1:0);fixture(cm::Area::x,0x53c5c,scene&32?program:0);fixture(cm::Area::x,0x53c55,0x4c800);fixture(cm::Area::x,0x53c57,0x4cc00);fixture(cm::Area::x,0x5ccea,0x5cceb);fixture(cm::Area::y,0x4848f,0x48490);
        if(scene>=704){
            const unsigned keys=part+0xa1,keysY=partY+0xa1,pattern=0x78000;
            fixture(cm::Area::x,0,part);fixture(cm::Area::y,0,partY);fixture(cm::Area::x,0x54131,program);fixture(cm::Area::x,0x1f39,0);fixture(cm::Area::x,0x48113,0);fixture(cm::Area::x,0x46eae,keys);fixture(cm::Area::x,0x46eb0,0x400001);
            fixture(cm::Area::x,part+0x95,((scene>=896&&scene<1024)||scene>=1088)?0x51600:0x51608);fixture(cm::Area::x,part+0x97,keys);fixture(cm::Area::y,partY+0x97,keys+2);fixture(cm::Area::x,part+0x98,0);fixture(cm::Area::x,part+0x96,0);fixture(cm::Area::y,partY+0x96,0);
            fixture(cm::Area::x,keys,0x300000);fixture(cm::Area::x,keys+1,0x370000);fixture(cm::Area::y,keysY,0x400000);fixture(cm::Area::y,keysY+1,0x400000);fixture(cm::Area::x,part+0x9d,pattern);fixture(cm::Area::y,partY+0x9e,pattern);fixture(cm::Area::x,pattern,0x640001);fixture(cm::Area::x,pattern+1,-0x10000);fixture(cm::Area::x,part+0x9c,0);fixture(cm::Area::y,partY+0x9d,0);fixture(cm::Area::y,0x5586b,0x1000);fixture(cm::Area::y,0x53eba,0);
        }
        // The loaded program's real local clock must cross an arp tick.
        // A zero retained phase never reaches either program->onset handoff.
        if((scene>=832&&scene<896)||scene>=960)fixture(cm::Area::x,0x1f72,0x10000);
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.x0=word();initial.x1=word();initial.a=123;initial.b=-456;c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;const bool globalCall=scene>=1024;if(globalCall){stack.size=3;stack.top[0]=0x56330;stack.top[1]=0x1ef2;stack.top[2]=0x1eef;}const unsigned returned=globalCall?0x56330:0x1ef2;virion::ti2::canonical_voice_initialization::Reject calls;
        const bus::ReadView read{&native,&peripherals};
        for(unsigned tick=0;tick<3;++tick){
            initial.r[0]=0x50;initial.r[1]=part;initial.r[4]=partY;initial.r[5]=0x94000;initial.y1=int(scene%128)*0x10000;initial.y0=int(1+scene%127)*0x10000;
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1eec,0);original.set(MemArea_P,0x1eed,0xbf080);original.set(MemArea_P,0x1eee,0x1ef0);original.set(MemArea_P,0x1eef,0xc1eef);original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,globalCall?0x5632e:unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1eef);dsp.setPC(0x1eec);
            struct Witness{c::ReturnStack stack;unsigned la=0,entry=0;};std::vector<Witness> witnesses;std::vector<std::pair<unsigned,int>> originalCommands;unsigned steps=0;do{const auto pc=unsigned(dsp.getPC().var);
              if(scene>=704&&pc==0x515b4){Witness observed;observed.stack.size=reg(Reg_SP);observed.la=reg(Reg_LA);const auto& raw=dsp.readRegs();for(unsigned i=0;i<observed.stack.size;++i)observed.stack.top[i]=unsigned((std::uint64_t(raw.ss[(observed.stack.size-i)&0xfu].var)>>24)&0xffffffu);witnesses.push_back(observed);}
              if(!witnesses.empty()&&!witnesses.back().entry&&(pc==0x53379||pc==0x5348d))witnesses.back().entry=pc;
              switch(pc){case 0x53c0b:originalCommands.emplace_back(0xffffef,0x4d);break;case 0x53c0d:originalCommands.emplace_back(0xffffee,s::rc::pointer(reg(Reg_R6)));break;case 0x53c0e:originalCommands.emplace_back(0xffffed,virion::ti2::wave_cache::transfer(acc(Reg_A)));break;case 0x53c0f:originalCommands.emplace_back(0xffffec,s::rc::pointer(0xd802c1));break;default:break;}
              for(unsigned i=0;i<entries.size();++i)positives[i]+=pc==unsigned(entries[i]);originalAllocations+=pc==0x5346a;originalInitializations+=pc==0x564cb;originalQueued+=pc==0x53d43;originalExhaustions+=pc==0x1a2;dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=returned&&unsigned(dsp.getPC().var)!=0x1eef&&++steps<200000);if(steps>=200000)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();c::Statistics output;
            c::Result status;
            if(scene>=704){ArpReject reject;arp::Result actual;const auto applied=arp::process(arp::Entry(unsigned(entry)),result,read,*writes,reject,actual,4096,&stack,0x12345);if(applied!=arp::Status::applied){std::cerr<<"arp scene="<<scene<<" tick="<<tick<<" status="<<unsigned(applied)<<'\n';return 1;}if(reject.count||actual.callbacks)throw std::runtime_error("native onset escaped to external arp policy");output=actual.onset;arpOns+=actual.noteOns;if(witnesses.size()!=actual.noteOns)throw std::runtime_error("missing actual arp onset witness");if(!witnesses.empty()){const auto& observed=witnesses.back();if(!output.entryStackKnown||!output.entryLoopAddress||output.entryLoopAddress!=observed.la||output.entry!=observed.entry||output.entryStack.size!=observed.stack.size)throw std::runtime_error("arp onset entry context mismatch");for(unsigned i=0;i<observed.stack.size;++i){++checked;if(output.entryStack.top[i]!=observed.stack.top[i])throw std::runtime_error("arp onset actual SSH mismatch");}contextWitnesses+=actual.noteOns;contextKinds|=observed.stack.top[0]==0x560d5?1u:observed.stack.top[0]==0x51554?2u:4u;if(observed.stack.size>=4&&observed.stack.top[0]==0x51554&&observed.stack.top[1]==0x560d5)contextKinds|=8u;for(unsigned i=0;i<observed.stack.size;++i)if(observed.stack.top[i]==0x56330)contextKinds|=16u;}}
            else status=c::process(entry,result,read,*writes,calls,output,&stack,0x12345);
            if(!status){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" entry="<<std::hex<<unsigned(entry)<<" status="<<unsigned(status.status)<<" endpoint="<<status.endpoint<<'\n';return 1;}
            if(output.returned!=(unsigned(dsp.getPC().var)==returned)||output.continuation!=(output.returned?0u:0x1eefu))throw std::runtime_error("native continuation");
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));allocations+=output.allocations;initialized+=output.initialized;queued+=output.queued;skipped+=output.skippedAllocations;
        unsigned nextCommand=0;for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);if((e.address&0xffffffu)<bus::peripheralBegin)continue;if(nextCommand>=originalCommands.size()||originalCommands[nextCommand]!=std::make_pair(e.address,e.value))throw std::runtime_error("DMA command ordering/value mismatch");++nextCommand;++checked;}
        if(nextCommand!=originalCommands.size())throw std::runtime_error("missing DMA command");commandWords+=nextCommand;
        if(nextCommand%4)throw std::runtime_error("incomplete DMA command packet");
        if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("mixed RAM/command publication");
        for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){
            const auto expected=bank==0?result.r[i]:bank==1?result.m[i]:result.n[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checked;
            if(expected!=actual){std::cerr<<"register scene="<<scene<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}
        }
        for(unsigned i=0;i<4;++i){const auto expected=std::array<int,4>{{result.x0,result.x1,result.y0,result.y1}}[i],actual=s::rc::pointer(reg(EReg(Reg_X0+i)));++checked;if(expected!=actual){std::cerr<<"data scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(unsigned i=0;i<2;++i){const auto expected=i?result.b:result.a,actual=acc(i?Reg_B:Reg_A);++checked;if(expected!=actual){std::cerr<<"accumulator scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(auto area:{cm::Area::x,cm::Area::y,cm::Area::p})for(unsigned at=0;at<(area==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++at){
            if(area==cm::Area::p&&at>=0x1eec&&at<=0x1ef2)continue;
            const auto expected=native.read(area,at);const auto actual=s::rc::pointer(original.get(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,at));++checked;
            if(!expected||*expected!=actual){std::cerr<<"memory scene="<<scene<<" area="<<unsigned(area)<<" address="<<std::hex<<at<<" native="<<(expected?*expected:0)<<" original="<<actual<<'\n';return 1;}
        }
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        const unsigned depth=output.returned?(globalCall?2u:1u):0;
        if(reg(Reg_SP)!=depth||unsigned(stackCount.var)!=depth||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts()||(depth&&reg(Reg_SSH)!=(globalCall?0x1ef2u:0x1eefu)))throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    for(auto n:positives)if(!n)throw std::runtime_error("missing entry positive");if(!allocations||!initialized||!queued||!skipped||!commandWords||!arpOns||contextWitnesses!=arpOns||contextKinds!=31||allocations!=originalAllocations||initialized!=originalInitializations||queued!=originalQueued||skipped!=originalExhaustions){std::cerr<<"controls allocations="<<allocations<<"/"<<originalAllocations<<" initialized="<<initialized<<"/"<<originalInitializations<<" queued="<<queued<<"/"<<originalQueued<<" skipped="<<skipped<<"/"<<originalExhaustions<<" arpOns="<<arpOns<<" contextWitnesses="<<contextWitnesses<<" contextKinds="<<contextKinds<<" commandWords="<<commandWords<<"\n";throw std::runtime_error("missing/mismatched note-on controls");}
    std::cout<<"PASS native note on scenes=1152 retainedVisits="<<visits<<" allocations="<<allocations<<" initialized="<<initialized<<" queued="<<queued<<" skipped="<<skipped<<" arpOns="<<arpOns<<" contextWitnesses="<<contextWitnesses<<" contextKinds="<<contextKinds<<" commandWords="<<commandWords<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; PeripheralsNop CPU-body fixture, independent RAM/register-State, actual fresh/paired/queued/retained onset, native initialization and exact ordered DMA commands; separate real DMA/timer/IRQ execution remains unqualified; not incoming MIDI or ordinary playback qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

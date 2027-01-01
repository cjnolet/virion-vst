#include <virion/ti2_canonical_note_input.hpp>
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
namespace c=virion::ti2::canonical_note_input;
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
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,commandWords=0,onsets=0,allocations=0,initialized=0,rangeRejected=0,specialCalls=0,exponential=0,retainedTop=0,retainedMiddle=0,retainedSingle=0;std::array<unsigned,3>rangeAccepted{},rangeBlocked{};std::array<unsigned,4> positives{};bus::Peripherals peripherals;if(peripherals.prepareActual(nullptr,0)!=bus::Status::applied)return 2;
    constexpr std::array<c::Entry,4> entries{{c::Entry::on53337,c::Entry::off53548,c::Entry::retainedOff5351A,c::Entry::arpeggiatorOff51768}};
    for(unsigned scene=0;scene<1344;++scene){const auto entry=scene>=1280?c::Entry::on53337:entries[scene%entries.size()];const unsigned part=scene&8?0x3000:0x72040,partY=part<0x4000?part:part+0x169,program=0x79000;
        for(unsigned at=0x1f38;at<=0x1f8b;++at)fixture(cm::Area::x,at,0);
        for(unsigned at=0;at<0x400;++at){fixture(cm::Area::x,part-0x40+at,0);if(part<0x4000)fixture(cm::Area::y,part-0x40+at,0);}
        fixture(cm::Area::x,0x1f3b,0x30000);fixture(cm::Area::x,0x1f3a,0x100000);fixture(cm::Area::x,0x1f76,part);fixture(cm::Area::x,part+0x126,program);fixture(cm::Area::x,0x54133,program);fixture(cm::Area::x,0x54132,program);fixture(cm::Area::x,0x54136,0x100000);
        fixture(cm::Area::x,0x1f52,int(scene%1536));fixture(cm::Area::x,0x1f5b,int(scene%16)*0x10000);fixture(cm::Area::x,0x54134,0);fixture(cm::Area::x,0x54135,0x74000);fixture(cm::Area::x,0x54141,0);fixture(cm::Area::x,0x54142,0);
        fixture(cm::Area::x,0x53983,0x80000);fixture(cm::Area::x,0x53984,0x10000);fixture(cm::Area::x,0x53b03,0x53983);fixture(cm::Area::x,0x53b04,0x53985);fixture(cm::Area::x,0x53b05,0x53b03);fixture(cm::Area::x,0x53b06,0x10000);for(unsigned at=0x53b08;at<=0x53b0d;++at)fixture(cm::Area::x,at,0);
        fixture(cm::Area::x,0x49235,100);fixture(cm::Area::x,0x49236,1);fixture(cm::Area::x,0x49237,0x50);fixture(cm::Area::x,0x49238,0);fixture(cm::Area::x,0x4923b,scene&16?0:0x200000);
        const bool retained=false,exhaust=false;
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
        const unsigned keys=part+0xa1,keysY=partY+0xa1,pattern=0x78000,count=scene/4%17;
        constexpr unsigned modes[]{0,0x51607,0x51608,0x51600,0x515cb,0x515e6};
        fixture(cm::Area::x,0,part);fixture(cm::Area::y,0,partY);fixture(cm::Area::x,0x54131,program);fixture(cm::Area::x,0x1f39,0);fixture(cm::Area::x,0x48113,0);fixture(cm::Area::x,0x46eae,keys);fixture(cm::Area::x,0x46eb0,0x400001);fixture(cm::Area::x,0x53eba,scene&8?1:0);
        fixture(cm::Area::x,part+0x95,int(modes[scene/4%6]));fixture(cm::Area::x,part+0x97,keys);fixture(cm::Area::y,partY+0x97,keys+count);fixture(cm::Area::x,part+0x98,0);fixture(cm::Area::x,part+0x96,0);fixture(cm::Area::y,partY+0x96,0);fixture(cm::Area::y,partY+0x95,scene&16?1:0);fixture(cm::Area::x,part+0x9a,int(count));fixture(cm::Area::y,partY+0x99,scene&32?1:0);fixture(cm::Area::x,part+0x99,0);fixture(cm::Area::x,part+0x9f,0);
        for(unsigned i=0;i<=16;++i){fixture(cm::Area::x,keys+i,int((scene/4+(scene&256?i/2:i))%128)*0x10000);fixture(cm::Area::y,keysY+i,scene&64?(i%3==0?-0x10000:0x400001):0x400000);}
        fixture(cm::Area::x,part+0x9d,pattern);fixture(cm::Area::y,partY+0x9e,pattern);fixture(cm::Area::x,pattern,scene&128?-1:0x640001);fixture(cm::Area::x,pattern+1,-0x10000);fixture(cm::Area::x,part+0x9c,1);fixture(cm::Area::y,partY+0x9d,0);fixture(cm::Area::y,partY+0x9c,1536);fixture(cm::Area::y,partY+0x9f,0x400000);fixture(cm::Area::x,part+0xa0,0x400000);fixture(cm::Area::y,partY+0xa0,0x400000);
        fixture(cm::Area::x,pattern+0x81,0x10000);fixture(cm::Area::x,pattern+0x82,0x10000);fixture(cm::Area::x,pattern+0x83,0x640000);fixture(cm::Area::x,pattern+0x84,-0x10000);
        fixture(cm::Area::y,0x54145,0x10000+int(scene%128)*1024);fixture(cm::Area::y,0x55865,0x10000);fixture(cm::Area::y,0x53eb7,int(scene%8)*0x10000);fixture(cm::Area::y,0x53eb8,int(scene%128)*12345);fixture(cm::Area::y,0x53ec0,0x400000);
        fixture(cm::Area::y,partY+0x116,scene&128?0:0x7f0000);fixture(cm::Area::x,part+0x111,int(scene/16%4)*0x10000);fixture(cm::Area::x,part+0x93,std::array<int,4>{{0,0x20000,0x30000,0x40000}}[scene/64%4]);fixture(cm::Area::x,0x1f6f,scene&512?1:0);
        constexpr int lower[]{0,0x300000,0x480000,0x3c0000},upper[]{0x7f0000,0x480000,0x300000,0x3c0000};fixture(cm::Area::x,part+0x11a,lower[scene/32%4]);fixture(cm::Area::y,partY+0x11a,upper[scene/32%4]);
        const unsigned retainedKeys=part+0x11c,retainedY=partY+0x11c,retainedCount=scene/4%11;fixture(cm::Area::y,partY+0x11b,retainedKeys+retainedCount);for(unsigned i=0;i<=10;++i){fixture(cm::Area::x,retainedKeys+i,int((scene/4+i)%128)*0x10000);fixture(cm::Area::y,retainedY+i,0x400000);}fixture(cm::Area::x,part+0x126,program);
        if(entry==c::Entry::retainedOff5351A)fixture(cm::Area::y,partY+0x118,scene&16?0x10000:0x30000);if(entry==c::Entry::arpeggiatorOff51768&&!modes[scene/4%6])fixture(cm::Area::x,part+0x95,0x51607);
        fixture(cm::Area::x,0x566b0,scene/4%3==0?1:0);fixture(cm::Area::x,0x5eead,scene&256?program+1:program);fixture(cm::Area::x,0x5eeac,0x1234);for(unsigned at=0x5eeaf;at<=0x5eeb6;++at)fixture(cm::Area::x,at,0);fixture(cm::Area::x,0x5eeb1,scene&16?-0x800000:int(scene/4%128)*0x10000);fixture(cm::Area::x,0x53ec1,0x400000);fixture(cm::Area::x,0x5f04a,0x7fffff);fixture(cm::Area::x,0x5f04b,0x7fffff);fixture(cm::Area::y,0x43,0x400000);fixture(cm::Area::y,0x53ebb,0);fixture(cm::Area::y,0x53eba,0);fixture(cm::Area::x,0x5f159,0);fixture(cm::Area::x,0x5f158,0);fixture(cm::Area::x,0x5f15a,0);
        // Independent admitted/filtered and retained-top release controls.
        // These break the earlier mode/range/mask sampling correlations.
        if(scene>=1024){const unsigned i=(scene-1024)/4;fixture(cm::Area::y,partY+0x116,0x7f0000);fixture(cm::Area::x,part+0x111,0);fixture(cm::Area::x,part+0x93,0);fixture(cm::Area::x,0x1f6f,0);fixture(cm::Area::x,0x48293,0);fixture(cm::Area::y,partY+0x117,0);fixture(cm::Area::y,partY+0x112,0);fixture(cm::Area::y,partY+0x118,entry==c::Entry::retainedOff5351A||entry==c::Entry::arpeggiatorOff51768?0x10000:0);fixture(cm::Area::x,part+0x95,entry==c::Entry::arpeggiatorOff51768?0x51607:i%4==2?0x51607:i%4==3?0x51600:0);fixture(cm::Area::x,part+0x11a,i%4==1?0x300000:0);fixture(cm::Area::y,partY+0x11a,i%4==1?0x480000:0x7f0000);fixture(cm::Area::x,0x566b0,1);fixture(cm::Area::x,0x5eead,program);fixture(cm::Area::x,0x53eba,1);fixture(cm::Area::x,pattern,-1);fixture(cm::Area::y,partY+0x97,keys+2);fixture(cm::Area::x,part+0x9a,2);fixture(cm::Area::y,partY+0x99,0);fixture(cm::Area::y,partY+0x95,0);fixture(cm::Area::y,keysY,0x400000);fixture(cm::Area::y,keysY+1,0x400000);fixture(cm::Area::y,keysY+2,0);fixture(cm::Area::y,partY+0x11b,retainedKeys+2);fixture(cm::Area::x,retainedKeys,0x3c0000);fixture(cm::Area::x,retainedKeys+1,0x3e0000);fixture(cm::Area::y,retainedY,0x300000);fixture(cm::Area::y,retainedY+1,0x500000);}
        if(scene>=1280){const unsigned kind=(scene-1280)/8%3;fixture(cm::Area::x,part+0x95,0);fixture(cm::Area::y,partY+0x118,0);fixture(cm::Area::x,0x566b0,0);fixture(cm::Area::x,part+0x11a,kind==0?0x300000:kind==1?0x500000:0x3c0000);fixture(cm::Area::y,partY+0x11a,kind==0?0x480000:kind==1?0x200000:0x3c0000);fixture(cm::Area::x,0x548d4,0);}
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}initial.x0=word();initial.x1=word();initial.a=scene&1?0x1000000:0;initial.b=-456;c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;const bus::ReadView read{&native,&peripherals};
        for(unsigned tick=0;tick<3;++tick){initial.r[0]=0x50;initial.r[1]=part;initial.r[4]=partY;initial.r[5]=0x94000;initial.n[1]=0xa1;initial.y1=int((scene/4+tick)%128)*0x10000;if(scene>=1024)initial.y1=entry==c::Entry::retainedOff5351A||entry==c::Entry::arpeggiatorOff51768?std::array<int,3>{{0x3e0000,0x3c0000,0x3f0000}}[tick]:int(24+(scene-1024)/4+tick)*0x10000;initial.y0=tick==2&&(scene&4)?0:0x400000;if(scene>=1280){constexpr int pitches[3][8]{{0x300000,0x480000,0x2f0000,0x490000,0x3c1234,0x2fffff,0x480001,0},{0x200000,0x500000,0x210000,0x4f0000,0x100000,0x600000,0x200001,0x4fffff},{0x3c0000,0x3c0001,0x3bffff,0,0x7f0000,0x3c0000,0x1e0000,0x5a0000}};initial.y1=pitches[(scene-1280)/8%3][(scene-1280)%8];initial.y0=int(1+(scene+tick)%127)*0x10000;}fixture(cm::Area::x,3,initial.y1);fixture(cm::Area::y,3,initial.y0);
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1eec,0);original.set(MemArea_P,0x1eed,0xbf080);original.set(MemArea_P,0x1eee,0x1ef0);original.set(MemArea_P,0x1eef,0xc1eef);original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1eef);dsp.setPC(0x1eec);
            std::vector<std::pair<unsigned,int>> originalCommands;unsigned steps=0,visitAllocations=0,visitInitializations=0,visitRange=0,visitSpecial=0,rangeKind=3;do{const auto pc=unsigned(dsp.getPC().var);for(unsigned i=0;i<entries.size();++i)positives[i]+=pc==unsigned(entries[i]);if(pc==0x533fb){const auto lo=s::rc::pointer(original.get(MemArea_X,reg(Reg_R1)+0x11a));const auto hi=s::rc::pointer(original.get(MemArea_Y,reg(Reg_R4)+0x11a));rangeKind=lo==hi?2u:hi<lo?1u:0u;}if(pc==0x5336d&&rangeKind<3)++rangeAccepted[rangeKind];if(pc==0x1a2&&reg(Reg_SSH)==0x5336d&&rangeKind<3)++rangeBlocked[rangeKind];retainedTop+=pc==0x53538;retainedMiddle+=pc==0x5353d;retainedSingle+=pc==0x53527;exponential+=pc==0x12d;visitAllocations+=pc==0x5346a;visitInitializations+=pc==0x564cb;visitRange+=pc==0x1a2&&reg(Reg_SSH)==0x5336d;visitSpecial+=pc==0x5ef93||pc==0x5efa0;
              switch(pc){case 0x53c0b:originalCommands.emplace_back(0xffffef,0x4d);break;case 0x53c0d:originalCommands.emplace_back(0xffffee,s::rc::pointer(reg(Reg_R6)));break;case 0x53c0e:originalCommands.emplace_back(0xffffed,virion::ti2::wave_cache::transfer(acc(Reg_A)));break;case 0x53c0f:originalCommands.emplace_back(0xffffec,s::rc::pointer(0xd802c1));break;default:break;}dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=0x1ef2&&++steps<200000);if(steps>=200000)throw std::runtime_error("original watchdog scene="+std::to_string(scene));
            auto result=initial;writes->clear();c::Result output;const auto status=c::process(entry,result,read,*writes,output,4096,&stack,0x12345);if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" entry="<<std::hex<<unsigned(entry)<<" status="<<unsigned(status)<<'\n';return 1;}maximumWrites=std::max(maximumWrites,unsigned(writes->size()));if(output.notes.onset.allocations!=visitAllocations||output.notes.onset.initialized!=visitInitializations)throw std::runtime_error("onset owner count mismatch");allocations+=visitAllocations;initialized+=visitInitializations;onsets+=output.notes.noteOns;if(output.rangeRejected!=visitRange||output.specialCalls!=visitSpecial)throw std::runtime_error("frontend guard/special count mismatch");rangeRejected+=visitRange;specialCalls+=visitSpecial;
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
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);if(reg(Reg_SP)!=1||unsigned(stackCount.var)!=1||reg(Reg_SSH)!=0x1eef||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");initial=result;++visits;
        }
    }
    for(auto n:positives)if(!n)throw std::runtime_error("missing original entry positive");for(unsigned i=0;i<3;++i)if(!rangeAccepted[i]||!rangeBlocked[i])throw std::runtime_error("missing range-family acceptance/rejection");if(!retainedTop||!retainedMiddle||!retainedSingle)throw std::runtime_error("missing retained release branch");if(!allocations||!initialized||!rangeRejected||!specialCalls||!exponential){std::cerr<<"controls allocations="<<allocations<<" initialized="<<initialized<<" range="<<rangeRejected<<" special="<<specialCalls<<" exponential="<<exponential<<"\n";throw std::runtime_error("missing frontend source/range/special positives");}
    std::cout<<"PASS native note input scenes=1344 retainedVisits="<<visits<<" onsets="<<onsets<<" allocations="<<allocations<<" initialized="<<initialized<<" rangeRejected="<<rangeRejected<<" specialCalls="<<specialCalls<<" exponential="<<exponential<<" retainedTop="<<retainedTop<<" retainedMiddle="<<retainedMiddle<<" retainedSingle="<<retainedSingle<<" normalAccepted="<<rangeAccepted[0]<<" normalBlocked="<<rangeBlocked[0]<<" wrappedAccepted="<<rangeAccepted[1]<<" wrappedBlocked="<<rangeBlocked[1]<<" singletonAccepted="<<rangeAccepted[2]<<" singletonBlocked="<<rangeBlocked[2]<<" commandWords="<<commandWords<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; PeripheralsNop CPU-body fixture, independent retained RAM/register-State, native physical/arp/special owners; no real DMA/timer/IRQ, MIDI byte-parser or ordinary playback qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

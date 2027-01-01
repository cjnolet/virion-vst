#include <virion/ti2_canonical_source_midi_frame.hpp>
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
namespace c=virion::ti2::canonical_note_queue;
constexpr c::I unit=0x1000000;
namespace bus=virion::ti2::canonical_bus;
namespace arp=virion::ti2::canonical_arpeggiator;
struct ArpReject {unsigned count=0;template<class Read,class Writes>arp::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return arp::Status::unsupportedCall;}};
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
struct Reject {unsigned count=0;template<class Read>bool operator()(unsigned,virion::ti2::midi_router::State&,const Read&,c::Journal&)noexcept{++count;return false;}};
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
    std::mt19937 random(53379534);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,noteCalls=0,onsets=0,allocations=0,initialized=0,echoes=0,contextKinds=0,programCalls=0,programCreates=0,programQueued=0;
    bus::Peripherals peripherals;
    for(unsigned scene=0;scene<2048;scene+=31){const auto entry=c::Entry::parent53C6F;const unsigned part=scene&128?0x3000:0x72040,partY=part<0x4000?part:part+0x169,program=0x79000,part2=0x76040,partY2=part2+0x169,program2=0x7a000,channel=scene/12%16;const bool second=scene&32,forced=scene&8,retainedRoute=(scene&16)&&!forced;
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

        for(unsigned i=0;i<16;++i){const unsigned at=0x60040+0x400*i,ay=at+0x169;for(unsigned k=0;k<0x300;++k)fixture(cm::Area::x,at+k,0);fixture(cm::Area::x,at+0x116,int((channel+1)%16)*0x10000);fixture(cm::Area::y,ay+0x113,0);fixture(cm::Area::y,ay+0x116,0);fixture(cm::Area::x,0x48469+i,at);}
        for(unsigned i=0;i<0x400;++i)fixture(cm::Area::x,part2-0x40+i,0);
        for(unsigned index=0;index<2;++index){const unsigned at=index?part2:part,ay=index?partY2:partY,record=index?program2:program,pattern=0x78000+0x100*index;for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,record+i,0);fixture(cm::Area::x,record+1,index||!second?0:program2);fixture(cm::Area::x,record+2,scene%1024<512?0x100000:int(channel));fixture(cm::Area::x,record+3,0x30000);fixture(cm::Area::x,record+0x3e,at);fixture(cm::Area::x,at+0x126,record);fixture(cm::Area::x,at+0x116,int(channel)*0x10000);fixture(cm::Area::y,ay+0x116,0x7f0000);fixture(cm::Area::x,at+0x113,0);fixture(cm::Area::y,ay+0x113,1);fixture(cm::Area::x,at+0x111,0);fixture(cm::Area::x,at+0x93,0);fixture(cm::Area::x,at+0xb1,0);fixture(cm::Area::y,ay+0x117,0);fixture(cm::Area::y,ay+0x118,0);fixture(cm::Area::y,ay+0x112,0);fixture(cm::Area::x,at+0x11a,0);fixture(cm::Area::y,ay+0x11a,0x7f0000);fixture(cm::Area::y,ay+0x11b,at+0x11c);
            constexpr unsigned modes[]{0,0x51607,0x51608,0x51600};fixture(cm::Area::x,at+0x95,int(modes[scene/6%4]));fixture(cm::Area::x,at+0x97,at+0xa1);fixture(cm::Area::y,ay+0x97,at+0xa3);fixture(cm::Area::x,at+0x9a,2);fixture(cm::Area::y,ay+0x95,0);fixture(cm::Area::y,ay+0x99,0);fixture(cm::Area::x,at+0x99,0);fixture(cm::Area::x,at+0x9f,0);fixture(cm::Area::x,at+0x9d,pattern);fixture(cm::Area::y,ay+0x9e,pattern);fixture(cm::Area::x,pattern,-1);fixture(cm::Area::x,pattern+1,-0x10000);for(unsigned i=0;i<2;++i){fixture(cm::Area::x,at+0xa1+i,int(48+7*i)*0x10000);fixture(cm::Area::y,ay+0xa1+i,0x400000);}for(unsigned lane=0;lane<3;++lane){fixture(cm::Area::x,at-0x26+8*lane,0x334);fixture(cm::Area::y,ay-0x26+8*lane,0x20000);fixture(cm::Area::y,ay-0x24+8*lane,0);}
        }
        fixture(cm::Area::x,0x48469,part);if(second)fixture(cm::Area::x,0x4846a,part2);fixture(cm::Area::x,0x54131,program);fixture(cm::Area::x,0x54133,program);fixture(cm::Area::x,0x54132,program);for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,0x1f38+i,*native.read(cm::Area::x,program+i));
        fixture(cm::Area::x,0x48293,0);fixture(cm::Area::x,0x548d4,0);fixture(cm::Area::x,0x566b0,0);fixture(cm::Area::x,0x53eba,0);fixture(cm::Area::x,0x48113,scene&64?1:0);fixture(cm::Area::x,0x29,0x4c800);fixture(cm::Area::x,0x480c9,0);fixture(cm::Area::y,0x48468,part);fixture(cm::Area::y,0x48467,forced?1:0);fixture(cm::Area::y,0x48466,int(channel)*0x10000);fixture(cm::Area::x,0x48354,retainedRoute?1:0);fixture(cm::Area::x,0x48353,1);fixture(cm::Area::x,0x48355,0);fixture(cm::Area::x,0x1f39,second?program2:0);fixture(cm::Area::y,1,partY);fixture(cm::Area::x,0x53c5c,0);fixture(cm::Area::x,0x53c5d,0);fixture(cm::Area::x,0x53c60,0);fixture(cm::Area::x,0x46eb0,0x400001);
        fixture(cm::Area::x,0x55c5c,int(scene/8%3)*0x10000);fixture(cm::Area::x,0x55c5d,0);fixture(cm::Area::x,0x55c62,0);
        // Declared quiet clock/input context before the original active queue.
        if(native.read(cm::Area::p,0x5f54d)!=0xc)throw std::runtime_error("original input callback changed");
        for(const auto pair:std::array<std::pair<unsigned,int>,8>{{{0x5f158,0},{0x5f22f,0x500},{0x48572,0x140000},{0x5413b,0x800},{0x5595e,0x101},{0x482c2,0x101},{0x55867,0},{0xb57,0}}})fixture(cm::Area::x,pair.first,pair.second);
        for(unsigned at:{0x53eb7u,0x53eb8u,0x53eb5u,0x53eb6u,0x53ebfu,0x53ebbu,0x53ec0u,0x53ec1u,0x53ec2u,0x53ec3u,0x53ec4u,0xb57u})fixture(cm::Area::y,at,0);
        fixture(cm::Area::y,0x53ecc,0x101);fixture(cm::Area::y,0x53eb2,1);fixture(cm::Area::y,0x5586b,16);fixture(cm::Area::y,0x4a,1);fixture(cm::Area::y,0x4b,3);
        px.write(0xffffc2,0x40);const bus::Seed ioSeed{c::Space::x,0xffffc2,s::rc::pointer(px.read(0xffffc2,Instruction(0)))};if(peripherals.prepareActual(&ioSeed,1)!=bus::Status::applied)return 2;std::optional<int> control=ioSeed.value;
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=0xffffff;}initial.x0=word();initial.x1=word();initial.a=123;initial.b=0; c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;const bus::ReadView read{&native,&peripherals};
        for(unsigned tick=0;tick<3;++tick){initial.y1=int(60+(scene/24+tick)%24)*0x10000;initial.y0=scene/2%3==2?0:0x400000;initial.b=c::I(scene/2%3==1?-0x800000:-0x700000)*unit;
            constexpr unsigned cursor=0x4d000;const std::array<int,5> packet{{0x12345b,virion::ti2::wave_cache::transfer(initial.b),initial.y1,initial.y0,0}};for(unsigned i=0;i<packet.size();++i)fixture(cm::Area::x,cursor+32*i,packet[i]);initial.r[0]=cursor+(entry==c::Entry::midi53E07?32:0);initial.n[0]=32;
            if(scene>=1024){const int kind=scene%1024<512?0x100000:int(channel);const std::array<int,14> mixed{{0x123456,kind,initial.y1,initial.y0,0x50000,0x123457,initial.y1,0x320000,0x123458,0x12345b,virion::ti2::wave_cache::transfer(initial.b),initial.y1,initial.y0,0}};for(unsigned i=0;i<mixed.size();++i)fixture(cm::Area::x,cursor+32*i,mixed[i]);fixture(cm::Area::x,0x53c55,0x4e000);fixture(cm::Area::x,0x53c57,0x4f000);}

            fixture(cm::Area::x,0x55247,cursor-27);fixture(cm::Area::y,0x4a00b,s::rc::pointer(0xedc987));
            // Parent headers are real pre-existing retained words, independent of packet fields.
            for(unsigned i=0;i<7;++i)fixture(cm::Area::y,cursor-27+43+32*i,i?int(scene*17+i):int(tick)*0x10000);
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1eec,0);original.set(MemArea_P,0x1eed,0xbf080);original.set(MemArea_P,0x1eee,0x1ef0);original.set(MemArea_P,0x1eef,0xc1eef);original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,0x53840);original.set(MemArea_P,0x1ef2,0xc1eef);dsp.setPC(0x1eec);
            struct Witness{c::ReturnStack stack;unsigned la=0,entry=0;};std::vector<Witness> contexts,sources;const auto capture=[&](unsigned target){Witness out;out.entry=target;out.la=reg(Reg_LA);out.stack.size=reg(Reg_SP);const auto& raw=dsp.readRegs();for(unsigned i=0;i<out.stack.size;++i)out.stack.top[i]=unsigned((std::uint64_t(raw.ss[(out.stack.size-i)&0xfu].var)>>24)&0xffffffu);return out;};unsigned prefixAllocations=0,prefixInitializations=0,prefixCreates=0;bool queuedMidiReached=false;unsigned visitProgramCalls=0,visitProgramCreates=0,visitProgramQueued=0;unsigned pending=0,visitAllocations=0,visitInitializations=0,visitEchoes=0;bool inside=false,sourceKnown=false,insideProgram=false;unsigned steps=0;
            do{const auto pc=unsigned(dsp.getPC().var);if(pc==0x53e07)queuedMidiReached=true;if(!queuedMidiReached&&scene>=1024){prefixAllocations+=pc==0x5346a;prefixInitializations+=pc==0x564cb;if(scene%1024>=512)prefixCreates+=pc==0x54484;}if(pc==0x547da||pc==0x5483d){++visitProgramCalls;insideProgram=true;}if(pc==0x54f4c)insideProgram=false;if(insideProgram){visitProgramCreates+=pc==0x54484;visitProgramQueued+=pc==0x53d27||pc==0x53d44;}if(pc==0x56060||pc==0x56077||pc==0x52d37){const auto target=reg(Reg_R2);if(target==0x53337||target==0x53548)pending=target;}
                if(pending&&pc==pending){contexts.push_back(capture(pc));pending=0;inside=true;sourceKnown=false;}
                if(inside&&!sourceKnown&&(pc==0x53379||pc==0x5347d||pc==0x5348d)){sources.push_back(capture(pc));sourceKnown=true;}if(pc==0x56061||pc==0x56078||pc==0x52d38)inside=false;
                if(queuedMidiReached){visitAllocations+=pc==0x5346a;visitInitializations+=pc==0x564cb;visitEchoes+=pc==0x523eb||pc==0x523ed;}if(pc==0x53c0b)throw std::runtime_error("DMA-active route requires separate parent timing qualification");dsp.execInterpreter();
            }while(unsigned(dsp.getPC().var)!=0x5384b&&++steps<300000);if(steps>=300000)throw std::runtime_error("original watchdog scene="+std::to_string(scene));
            auto result=initial;writes->clear();Reject reject;c::State queue{result,control};c::Result queueResult;const auto programRead=[&](unsigned at){return native.read(cm::Area::p,at);};const auto applied=virion::ti2::canonical_source_midi_frame::prepare(queue,read,programRead,*writes,reject,queueResult,stack,0x12345);auto&state=queueResult.latestMidi;if(!applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(applied.status)<<'\n';return 1;}result=queue.registers;if(queueResult.midiPackets!=1||queueResult.physical.onset.allocations!=prefixAllocations||queueResult.physical.onset.initialized!=prefixInitializations||queueResult.program.created!=prefixCreates||queue.transmitControl!=state.transmitControl)throw std::runtime_error("queued MIDI wrapper result mismatch");if(reject.count)throw std::runtime_error("part note escaped to legacy policy");if(state.noteCalls!=contexts.size()||state.noteInput.notes.onset.allocations!=visitAllocations||state.noteInput.notes.onset.initialized!=visitInitializations||state.noteInput.notes.noteOns!=sources.size()||state.noteInput.notes.echoes!=visitEchoes)throw std::runtime_error("native note/owner call counts mismatch");
            const auto compare=[&](const Witness& observed,const c::ReturnStack& actual,std::optional<unsigned> la,unsigned target,bool known){if(!known||la!=observed.la||target!=observed.entry||actual.size!=observed.stack.size)throw std::runtime_error("entry context metadata mismatch");for(unsigned i=0;i<actual.size;++i){++checked;if(actual.top[i]!=observed.stack.top[i])throw std::runtime_error("actual SSH mismatch");}};
            if(!contexts.empty()){if(state.noteEntryStack.size<4||state.noteEntryStack.top[state.noteEntryStack.size-4]!=0x53e0f)throw std::runtime_error("missing actual53E0F parent frame");compare(contexts.back(),state.noteEntryStack,state.noteEntryLoopAddress,state.noteEntry,state.noteEntryStackKnown);const auto top=contexts.back().stack.top[0];contextKinds|=top==0x56061?1u:top==0x56078?2u:top==0x52d38?4u:0u;}
            if(!sources.empty()){const auto& actual=state.noteInput.notes.onset;compare(sources.back(),actual.entryStack,actual.entryLoopAddress,actual.entry,actual.entryStackKnown);}
            if(state.programNoteCalls!=visitProgramCalls||state.programNote.created!=visitProgramCreates)throw std::runtime_error("program note count mismatch");programCalls+=visitProgramCalls;programCreates+=visitProgramCreates;programQueued+=visitProgramQueued;noteCalls+=state.noteCalls;onsets+=state.noteInput.notes.noteOns;allocations+=visitAllocations;initialized+=visitInitializations;echoes+=visitEchoes;maximumWrites=std::max(maximumWrites,unsigned(writes->size()));
            if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("native mixed publication");control=state.transmitControl;if(!control||*control!=s::rc::pointer(px.read(0xffffc2,Instruction(0))))throw std::runtime_error("explicit TX-control result mismatch");if(peripherals.writeKey(0xffffc2,*control)!=bus::Status::applied)throw std::runtime_error("TX-control result publication");++checked;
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
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);if(reg(Reg_SP)!=2||unsigned(stackCount.var)!=2||reg(Reg_SSH)!=0x1ef2||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");initial=result;++visits;
        }
    }
    std::cout<<"coverage noteCalls="<<noteCalls<<" allocations="<<allocations<<" initialized="<<initialized<<" echoes="<<echoes<<" contextKinds="<<contextKinds<<" programCalls="<<programCalls<<" programCreates="<<programCreates<<" programQueued="<<programQueued<<std::endl;
    if(!programCalls||!programCreates||!noteCalls||!allocations||!initialized||!echoes||contextKinds!=7)throw std::runtime_error("missing native note/echo/caller-context positives");
    std::cout<<"PASS native source-clock prefix53840..5384B plus retained queue and mixed notes scenes=67 retainedVisits="<<visits<<" noteCalls="<<noteCalls<<" onsets="<<onsets<<" allocations="<<allocations<<" initialized="<<initialized<<" echoes="<<echoes<<" contextKinds="<<contextKinds<<" programCalls="<<programCalls<<" programCreates="<<programCreates<<" programQueued="<<programQueued<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independent retained RAM/register-State, unmodified original separate program/part classes and mixed direct on/off/clear plus queued MIDI, real C2-state profile and supplied formatter-control publication, actual53E0F and nested source SSH/LA, no legacy part/program-note calls; no DMA-active routes, serial/timer/IRQ timing, byte-parser or ordinary playback qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

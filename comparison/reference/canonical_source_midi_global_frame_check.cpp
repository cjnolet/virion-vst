#include <virion/ti2_canonical_global_frame.hpp>
#include <virion/ti2_canonical_pre_serial_frame.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include "canonical_global_reset_dependencies.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <string_view>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_global_frame;
namespace v=virion::ti2;
namespace bus=virion::ti2::canonical_bus;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
struct NoteReject {template<class Read,class Writes>v::canonical_arpeggiator::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{return v::canonical_arpeggiator::Status::unsupportedCall;}};
struct MidiReject {unsigned count=0;template<class Read>bool operator()(unsigned,v::midi_router::State&,const Read&,c::Journal&)noexcept{++count;return false;}};
static_assert(!g_useJIT,"Matching interpreter reference required");
int main(int argc,char** argv){try {
    const bool joined=argc==3&&std::string_view(argv[2])=="--joined-clock";
    if(argc!=2&&!joined)return 2;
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
    std::mt19937 random(56305206);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,controls=0,copies=0,resets=0,selected=0,arpPrograms=0,releases=0,saturationChanges=0;
    constexpr std::array<unsigned,15> entries{{0x560d8,0x560a6,0x53632,0x523cd,0x530b6,0x51a80,0x52f9d,0x922,0x50565,0xd84,0x25d,0x5231d,0x5148c,0x53045,0x524d1}};
    std::array<unsigned,15> positives{};
    constexpr std::array<unsigned,7> prefixEntries{{0x5f236,0x53105,0x53111,0x53c6f,0x5586e,0x529fd,0xd8f}};
    std::array<unsigned,7> prefixHits{};
    unsigned scenes=0,capturedPairs=0,rxVisits=0,txVisits=0;
    const std::array<unsigned,6> descriptors{{0x47b4d,0x47b4f,0x47b53,0x47b5f,0x47b67,0x47bd1}};
    std::array<int,6> authentic{};for(unsigned i=0;i<6;++i)authentic[i]=*native.read(cm::Area::x,descriptors[i]+1);bus::Peripherals peripherals;
    for(unsigned scene=0;scene<528;++scene){
        if(joined&&scene%4!=(scene/8)%4)continue;
        ++scenes;
        constexpr unsigned part=0x72040,partY=part+0x169;
        for(unsigned i=0;i<0x400;++i)fixture(cm::Area::x,part+i,0);
        fixture(cm::Area::y,0x48468,part);fixture(cm::Area::x,0x54131,0);fixture(cm::Area::x,0x54133,0);fixture(cm::Area::x,0x49236,0);fixture(cm::Area::x,0x4923c,0);
        fixture(cm::Area::x,0x55248,std::array<int,6>{{0,1,64,0x7fffff,-8388608,-1}}[scene%6]);
        for(unsigned at:{0x46dcau,0x46d77u})fixture(cm::Area::y,at,word());
        fixture(cm::Area::x,0x482e3,0);fixture(cm::Area::x,0x484a0,int(scene%752));fixture(cm::Area::x,0x484b3,int(scene%3)-1);
        for(unsigned i=0;i<112;++i)fixture(cm::Area::x,0x49951+i,0);
        for(unsigned at:{0xb51u,0xb52u,0xb53u})fixture(cm::Area::x,at,scene&1?1:0);
        for(unsigned at=0x4a000;at<0x4e000;++at)fixture(cm::Area::x,at,word());
        for(unsigned i=0;i<4;++i){const auto at=std::array<unsigned,4>{{0x51f00,0x51f03,0x51f42,0x51f45}}[i];fixture(cm::Area::y,at,scene&2?0x55440:0x55452);fixture(cm::Area::x,at+1,int(16*i));}
        fixture(cm::Area::y,0x55247,0x4a000+int(scene%64)*32);fixture(cm::Area::x,0x5524c,int(scene%2));fixture(cm::Area::y,0x27,int(scene%32));fixture(cm::Area::y,0x16,1);
        fixture(cm::Area::y,0x48293,int(scene/2%2));fixture(cm::Area::x,0x48297,scene&4?0x10000:0);fixture(cm::Area::x,0x48298,scene&8?1:0);
        for(unsigned i=0;i<7;++i)fixture(cm::Area::y,0x482a0+i,word());
        for(unsigned i=0;i<4;++i)fixture(cm::Area::x,std::array<unsigned,4>{{0x482ab,0x482af,0x482b3,0x482b7}}[i],0x70000+int(4*i));
        for(unsigned at=0x70000;at<0x70020;++at)fixture(cm::Area::x,at,word());
        fixture(cm::Area::y,0xb11,int(std::array<unsigned,11>{{0x4f1dc,0x4f233,0x4f1c4,0x4f23b,0x4f248,0x4f255,0x531e9,0x531e9,0x531e9,0x4f262,0x4f26a}}[scene%11]));
        fixture(cm::Area::p,0x4f265,0x4a100);fixture(cm::Area::p,0x4f267,0x4a140);fixture(cm::Area::p,0x4f26d,0x4a200);fixture(cm::Area::p,0x4f26f,0x4a240);
        for(unsigned i=0;i<3;++i){const int offset=std::array<int,3>{{-0x26,-0x1e,-0x16}}[i];fixture(cm::Area::x,part+offset,0x4f525);fixture(cm::Area::y,partY+offset,scene&16?0x20000:0);}
        fixture(cm::Area::x,0x5f158,0);fixture(cm::Area::x,0x4806d,int(scene/3%2));fixture(cm::Area::x,0x480b7,word());fixture(cm::Area::x,0x480bb,word());fixture(cm::Area::x,0x5f22f,word());
        for(unsigned at:{0xb0eu,0xb0fu})fixture(cm::Area::x,at,word());fixture(cm::Area::y,0xb0e,word());
        fixture(cm::Area::y,0x53eb7,word());fixture(cm::Area::y,0x53eba,int(scene%3)-1);fixture(cm::Area::y,0x53ebe,word());
        fixture(cm::Area::x,0xb10,0);fixture(cm::Area::y,0xb10,0);
        fixture(cm::Area::x,0x4829a,int(scene%2)*0x9600);fixture(cm::Area::x,0x4829b,int(scene%3)*0x9600);
        if(scene>=132){
            for(unsigned i=0;i<0x3f;++i){fixture(cm::Area::x,0x79000+i,0);fixture(cm::Area::x,0x1f38+i,0);}
            fixture(cm::Area::x,part+0x126,0x79000);fixture(cm::Area::x,0x79002,0x100000);fixture(cm::Area::x,0x79003,0x60000);fixture(cm::Area::x,0x7902c,0x7c000);fixture(cm::Area::x,0x79035,1);
            fixture(cm::Area::x,0x7c000,0xe1e);fixture(cm::Area::x,0x54132,0);fixture(cm::Area::x,0x54136,0);fixture(cm::Area::x,0x545fb,-1);fixture(cm::Area::x,0x54147,scene&16?1:0);fixture(cm::Area::x,0x5412d,int(scene%16));fixture(cm::Area::x,0x548de,int(scene%16)*0x1000);
            for(unsigned at:{0x53eb7u,0x53eb8u,0x53ec0u,0x53ec4u})fixture(cm::Area::y,at,word());fixture(cm::Area::y,0x53eba,scene&8?1:0);fixture(cm::Area::y,0x29,int(scene%7));fixture(cm::Area::y,0x48,int(scene%9));
            // Actual catalog Saturation receiver, with independent part words.
            fixture(cm::Area::x,part+0xb1,0x10000);fixture(cm::Area::y,partY+0x24,0x4541c);
            for(unsigned row=0;row<16;++row){const unsigned at=0x49951+7*row;fixture(cm::Area::x,at,0x10000);fixture(cm::Area::x,at+2,part);fixture(cm::Area::x,at+3,0x47bb4);fixture(cm::Area::x,at+4,int((scene+row)%128)*0x10000);fixture(cm::Area::x,at+5,int((scene*3+row)%128)*0x10000);fixture(cm::Area::x,at+6,row&1?0x100:-0x100);}
        }
        // A real reset scene clears all part state before replay, and restores
        // actual bootstrap callback words overwritten by earlier retained work.
        if(scene>=264&&scene<396){
            fixture(cm::Area::x,0x484a0,-2);fixture(cm::Area::y,0x48467,0);fixture(cm::Area::x,0x4810f,1);fixture(cm::Area::x,0x48111,1);
            for(unsigned i=0;i<6;++i){fixture(cm::Area::x,0x4819b+i,0);fixture(cm::Area::x,descriptors[i],0);fixture(cm::Area::x,descriptors[i]+1,authentic[i]);}
            for(unsigned channel=0;channel<16;++channel){const unsigned at=0x70040+0x400*channel;for(unsigned i=0;i<0x300;++i)fixture(cm::Area::x,at+i,0);fixture(cm::Area::x,0x48469+channel,int(at));fixture(cm::Area::x,at+0x116,int(channel)*0x10000);fixture(cm::Area::y,at+0x169+0x116,0);}
            for(unsigned i=0;i<112;++i)fixture(cm::Area::x,0x49951+i,0);
            fixture(cm::Area::x,0x49236,1+int(scene%55));for(unsigned i=0;i<55;++i)fixture(cm::Area::y,0x50+0x32*i+0x2c,0x10000);
        }
        if(scene>=396){
            // Real program iterator, native mode51607 (suppressed note-on),
            // factory compilation and pending physical release in one epoch.
            fixture(cm::Area::x,0x54131,0x79000);fixture(cm::Area::x,1,0);fixture(cm::Area::x,0x79003,0x40000);fixture(cm::Area::x,0x7903e,part);
            fixture(cm::Area::x,part+0x95,0x51607);fixture(cm::Area::x,part+0x96,2);fixture(cm::Area::y,partY+0x96,2);fixture(cm::Area::x,part+0x97,part+0xa1);fixture(cm::Area::y,partY+0x97,part+0xa3);fixture(cm::Area::x,part+0x98,0x3c0000);
            fixture(cm::Area::x,part+0x9b,0);fixture(cm::Area::y,partY+0x9b,16);fixture(cm::Area::x,part+0x9c,0);fixture(cm::Area::x,part+0x9d,0x78000);fixture(cm::Area::y,partY+0x9e,0x78000);fixture(cm::Area::x,part+0x9f,0x10001);
            fixture(cm::Area::y,partY+0x9c,1536);fixture(cm::Area::y,partY+0x9f,0x400000);fixture(cm::Area::x,part+0x9e,96);fixture(cm::Area::x,part+0xa0,0x400000);fixture(cm::Area::y,partY+0xa0,0x400000);
            for(unsigned i=0;i<3;++i){fixture(cm::Area::x,part+0xa1+i,int(36+i*7)*0x10000);fixture(cm::Area::y,partY+0xa1+i,0x640000);}
            fixture(cm::Area::x,0x78081,0x400000);fixture(cm::Area::x,0x78082,0x10000);fixture(cm::Area::x,0x78083,0x640000);fixture(cm::Area::x,0x78084,-0x10000);
            fixture(cm::Area::x,0x48113,0);fixture(cm::Area::y,0x17,7);fixture(cm::Area::x,0x53ebd,0x400000);fixture(cm::Area::y,0x55865,0x10000);fixture(cm::Area::y,0x5586b,16);fixture(cm::Area::y,0x48573,int(scene%24));
            fixture(cm::Area::y,0x53eb7,0);fixture(cm::Area::y,0x53eb8,0);fixture(cm::Area::y,0x53ec0,0x10000);fixture(cm::Area::y,0x53eba,1);
            fixture(cm::Area::x,0x49236,1);fixture(cm::Area::x,0x7c,part);fixture(cm::Area::y,0x7c,-0x10000);fixture(cm::Area::x,0x7b,0x45c80);fixture(cm::Area::x,0x6a,word());fixture(cm::Area::y,0x70,word());fixture(cm::Area::x,0x45c85,word());fixture(cm::Area::x,0x45cb3,0x71000);fixture(cm::Area::y,0x71007,0x20000);
            fixture(cm::Area::x,0x49a61,0);for(unsigned i=0;i<16;++i)fixture(cm::Area::x,0x49a62+5*i,0);
            // Actual dump startup can terminate at the genuine catalog sentinel.
            fixture(cm::Area::x,0x482e3,-1);fixture(cm::Area::x,0x482bf,0);fixture(cm::Area::x,0x48169,0x10000);
        }
        if(joined){
            const unsigned index=scene/4;
            const auto x=[&](unsigned at,int value){fixture(cm::Area::x,at,value);};
            const auto y=[&](unsigned at,int value){fixture(cm::Area::y,at,value);};
            y(0x4a,scene?word():0x400000);y(0x4b,scene?word():0x400000);
            for(unsigned at:{0x53eb7u,0x53eb8u,0x53eb5u,0x53eb6u,0x48574u,0x48573u,0xb57u})y(at,0);
            y(0x53ebf,0x30000+int(index%11)*0x1000);y(0x53ebb,int(index%17));
            y(0x53ecc,index%4?0x101:0x53f00);y(0x53ec1,0);y(0x53ec2,0);y(0x53ec3,0);y(0x53ebd,0x12345);
            y(0x53eb2,1);y(0x53ec4,0);x(0xb57,0);x(0x53eba,0);
            x(0x48572,index%2?0:0x140000);x(0x29,0x4cc00);x(0x480c9,0);
            y(0x4a00b,index%4?0:s::rc::pointer(0xedc987));x(0x53c5c,0);x(0x53c5d,0);
            // The idle transport cue is relative to this scene's ring base.
            y(0x4a000+(scene%64)*32+27,0);
            x(0x5413b,0x1c0+int(index%18)*0x040);y(0x2a,0x200);
            x(0x5586b,0x300+int(index%11));x(0x5595e,0x101);x(0x5412e,index%3);
            x(0x55865,0x10000+int(index%16)*1024);x(0x55867,0);x(0x55868,int(index%2)*0x7fff);x(0x483d7,0);
            x(0x48157,0);x(0x55866,0);x(0x5586a,0);x(0x482be,0);x(0x482bf,0);
            x(0x482c0,0x101);x(0x482c2,0x522be);x(0x482c8,0);x(0x482c9,0);x(0x482e2,0);
            x(0x25,index%3?0x4ca80:0x4ca81);x(0x26,0x4ca80);x(0x4ca80,s::rc::pointer(0xfe0000));
            x(0x27,0x4c400);x(0x28,0x4c400);
        }
        const std::array<bus::Seed,2> seeds{{{c::Space::x,0xffff8f,0x2800},{c::Space::x,0xffffc2,0x40}}};
        px.write(0xffff8f,0x2800);px.write(0xffffc2,0x40);if(peripherals.prepareActual(seeds.data(),seeds.size())!=bus::Status::applied)return 2;
        c::Registers initial;initial.m.fill(0xffffff);for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;}
        initial.r[7]=0x4a800+scene%512;initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();initial.a=123;initial.b=-456;
        const bus::ReadView read{&native,&peripherals};const auto program=[&](unsigned at){return native.read(cm::Area::p,at);};
        v::canonical_global_programs::Reject graph;
        reset_reference::Dependencies<decltype(read),decltype(program)> reset{&read,&program};
        c::Dependencies<v::canonical_global_programs::Reject,NoteReject,decltype(reset)> dependencies{graph,{},reset};
        for(unsigned tick=0;tick<3;++tick){
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,joined?0x53840:0x5630a);original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            const auto previousSaturation=native.read(cm::Area::y,partY+0x24);
            const auto oldRx=read(c::Space::x,0x26),oldTx=read(c::Space::x,0x29);
            std::array<int,2> phasePair{};
            unsigned steps=0;
            while(unsigned(dsp.getPC().var)!=0x5633f&&steps++<200000){
                const unsigned pc=dsp.getPC().var;
                for(unsigned i=0;i<entries.size();++i)positives[i]+=pc==entries[i];
                if(joined){
                    for(unsigned i=0;i<prefixEntries.size();++i)prefixHits[i]+=pc==prefixEntries[i];
                    if(pc==0x53844){
                        phasePair={s::rc::pointer(original.get(MemArea_Y,0x4a)),s::rc::pointer(original.get(MemArea_Y,0x4b))};
                        ++capturedPairs;
                    }
                }
                dsp.execInterpreter();
            }
            if(unsigned(dsp.getPC().var)!=0x5633f)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
            c::Result status;
            if(joined){
                v::canonical_note_queue::State midiState{result,read(c::Space::x,0xffffc2)};v::canonical_note_queue::Result queueResult;MidiReject midiCalls;const auto combined=v::canonical_pre_serial_frame::prepare(midiState,read,program,*writes,dependencies,midiCalls,queueResult,stack,0x12345);result=midiState.registers;if(midiCalls.count)throw std::runtime_error("native frame escaped to external MIDI policy");
                if(!combined){std::cerr<<"joined scene="<<scene<<" tick="<<tick<<" status="<<unsigned(combined.status)<<" at="<<std::hex<<combined.endpoint<<" dependency="<<combined.dependencyStatus<<'\n';return 1;}
                if(combined.serialCallerStack.size!=2||combined.serialCallerStack.top[0]!=0x5384d||combined.serialCallerStack.top[1]!=0x1ef2||combined.continuation!=0x5633f)
                    throw std::runtime_error("native joined continuation or stack");
                if(writes->latest(*bus::key(c::Space::y,0x4a))!=phasePair[0]||writes->latest(*bus::key(c::Space::y,0x4b))!=phasePair[1])
                    throw std::runtime_error("shared phase pair diverged before the global call");
                status=combined.globals;
            }else status=c::prepare(result,read,program,*writes,dependencies,stack,0x12345);
            if(!status){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status.status)<<" at="<<std::hex<<status.endpoint<<" dependency="<<status.dependencyStatus<<'\n';return 1;}
            // DSP::do_start executes the entire DO recursively in one outer
            // step. PC counters cannot see that nested Saturation receiver.
            // Require its actual original-memory effect instead, then compare
            // every represented register and physical RAM word independently.
            if(status.controls.callbacks&&previousSaturation&&original.get(MemArea_Y,partY+0x24)!=(unsigned(*previousSaturation)&0xffffffu))++saturationChanges;
            if(status.continuation!=0x5633f)throw std::runtime_error("wrong native boundary");
            if(dependencies.reset.callbacks)throw std::runtime_error("native frame/reset controller escaped to terminal policy");maximumWrites=std::max(maximumWrites,unsigned(writes->size()));controls+=status.controls.callbacks;copies+=writes->latest(0x4c200).has_value();resets+=status.reset.resetMessages;selected+=writes->latest(0x1f55).has_value();arpPrograms+=status.arpeggiator.programs;releases+=status.pendingRelease.releases;
        if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("publication");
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
        if(peripherals.read(c::Space::x,0xffff8f)!=s::rc::pointer(px.read(0xffff8f,Instruction(0)))){std::cerr<<"peripheral scene="<<scene<<" tick="<<tick<<" entry="<<std::hex<<0x5630a<<" native="<<*peripherals.read(c::Space::x,0xffff8f)<<" original="<<s::rc::pointer(px.read(0xffff8f,Instruction(0)))<<" stores="<<std::dec<<writes->size()<<"\n";throw std::runtime_error("peripheral mismatch");}++checked;
        if(joined){
            if(peripherals.read(c::Space::x,0xffffc2)!=s::rc::pointer(px.read(0xffffc2,Instruction(0))))throw std::runtime_error("transmit peripheral mismatch");
            rxVisits+=read(c::Space::x,0x26)!=oldRx;txVisits+=read(c::Space::x,0x29)!=oldTx;
            ++checked;
        }
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        const unsigned depth=joined?2:1;
        if(reg(Reg_SP)!=depth||unsigned(stackCount.var)!=depth||reg(Reg_SSH)!=(joined?0x5384d:0x1ef2)||
           reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
        if(joined&&unsigned(hiword(dsp.readRegs().ss[1]).var)!=0x1ef2)throw std::runtime_error("lower frame caller changed");
            initial=result;++visits;
        }
    }
    if(!controls||!selected||!resets||!arpPrograms||!releases||!saturationChanges)throw std::runtime_error("missing selected/control positives");
    for(unsigned i=0;i<positives.size();++i){std::cout<<"outerObservedPC="<<std::hex<<entries[i]<<" visits="<<std::dec<<positives[i]<<"\n";if(!positives[i])throw std::runtime_error("missing global service PC "+std::to_string(entries[i]));}
    if(joined){
        for(unsigned i=0;i<prefixHits.size();++i)if(prefixHits[i]!=visits)throw std::runtime_error("missing prefix service PC "+std::to_string(prefixEntries[i]));
        if(capturedPairs!=visits||!rxVisits||!txVisits)throw std::runtime_error("missing original clock or MIDI queue coverage");
        std::cout<<"Joined source clock retention through genuine JSR at P5384B: pairs="<<capturedPairs
                 <<" receiveVisits="<<rxVisits<<" transmitVisits="<<txVisits<<'\n';
    }
    std::cout<<"PASS MIDI-aware native pre-serial global frame scenes="<<scenes<<" retainedVisits="<<visits<<" callbacks="<<controls<<" saturationChanges="<<saturationChanges<<" selectedCalls="<<selected<<" arpPrograms="<<arpPrograms<<" pendingReleases="<<releases<<" resetMessages="<<resets<<" inputWrites="<<copies<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independent physical RAM/I-O and complete represented State at actual PC5633F, caller SSH/LA retained; no serial completion or ordinary playback claim\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

#include <virion/ti2_canonical_program_messages.hpp>
#include <virion/ti2_canonical_frame_service.hpp>
#include <virion/ti2_canonical_midi_router.hpp>
#include <virion/ti2_canonical_boot_defaults.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_program_messages;
namespace v=virion::ti2;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
struct Calls {
 unsigned count=0,zeroReceivers=0;
 template<class Read,class Writes>c::Status operator()(unsigned entry,c::Registers&r,const Read&read,Writes&writes,const c::ReturnStack*stack=nullptr,std::optional<unsigned>la=std::nullopt)noexcept {
  ++count;if(entry==0x50eec||entry==0x53319){if(!stack)return c::Status::unsupportedCall;v::canonical_boot_defaults::Cursor cursor;v::canonical_boot_defaults::detail::Machine<Read,Writes> owner{read,writes,r,cursor,*stack,la};if(!owner.system(entry,*stack)||owner.status()!=v::canonical_boot_defaults::Status::applied)return c::Status::unsupportedCall;++zeroReceivers;return c::Status::applied;}
  if(entry!=0x519b2)return c::Status::unsupportedCall;const auto status=v::canonical_frame_service::process(entry,r,read,writes);return status==v::canonical_frame_service::Status::applied?c::Status::applied:status==v::canonical_frame_service::Status::capacity?c::Status::capacity:status==v::canonical_frame_service::Status::missingWord?c::Status::missingWord:c::Status::invalidInput;
 }
};
struct RouterProbe {unsigned* observed=nullptr;template<class R>bool operator()(unsigned,v::midi_router::State&,const R&,c::Journal&)noexcept {++*observed;return true;}};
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
    std::mt19937 random(55991550);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,created=0,retargeted=0,receivers=0,stateMessages=0,routerFrames=0,routerMessages=0,zeroReceivers=0,originalKeyScale=0,routerContexts=0,protocolBodyVisits=0;
    std::array<unsigned,3> positives{};
    constexpr std::array<c::Entry,3> entries{{c::Entry::controller54FF0,c::Entry::value55991,c::Entry::allocate55AA5}};
    for(unsigned scenario=0;scenario<1344;++scenario){const unsigned scene=scenario<832?scenario:scenario<1088?scenario-256:(scenario-1088)%832;const bool protocolBody=scenario>=1088,routed=!protocolBody&&((scene>=384&&scene<576)||scenario>=832);
        const auto entry=protocolBody?c::Entry(0x19b):routed?c::Entry(0x5231d):scene>=576?c::Entry::value55991:scene>=384?c::Entry(0x5231d):entries[scene%3];constexpr unsigned program=0x79000,table=0x74000,buffer=0x7c000;
        const bool loaded=bool(scene&8),selected=bool(scene&4);const unsigned parameter=std::array<unsigned,8>{{0,7,15,16,63,64,71,80}}[scene/3%8];
        for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,program+i,0);
        fixture(cm::Area::x,program+2,0x100000);fixture(cm::Area::x,program+0x24,0x20);fixture(cm::Area::x,program+0x26,16);fixture(cm::Area::x,program+0x27,buffer);fixture(cm::Area::x,program+0x28,table);fixture(cm::Area::x,program+0x29,scene&16?table+34:table);fixture(cm::Area::x,program+0x2a,scene&32?0x78100:0);
        fixture(cm::Area::x,0x54147,program);fixture(cm::Area::x,0x54148,selected?0x100000:0x200000);fixture(cm::Area::x,0x54132,program);fixture(cm::Area::x,0x54133,loaded?program:0);fixture(cm::Area::x,0x54136,0);fixture(cm::Area::x,0x54137,0);
        for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,0x1f38+i,*native.read(cm::Area::x,program+i));
        for(unsigned segment=0;segment<2;++segment){const auto at=table+34*segment;fixture(cm::Area::x,at,int(64*segment));fixture(cm::Area::x,at+1,32);for(unsigned i=0;i<16;++i){fixture(cm::Area::x,at+2+2*i,int(0x20+i));fixture(cm::Area::x,at+3+2*i,0x519b2);}}
        fixture(cm::Area::x,table+68,-1);fixture(cm::Area::x,table+69,0);
        for(unsigned i=0;i<32;++i){fixture(cm::Area::x,0x20+i,word());fixture(cm::Area::x,buffer+0x20+i,word());}
        for(unsigned index=0;index<2;++index){const unsigned at=0x78100+0x20*index;for(unsigned i=0;i<9;++i)fixture(cm::Area::x,at+i,0);fixture(cm::Area::x,at,index?0x78100:0x78120);fixture(cm::Area::x,at+1,index?int(parameter):100);fixture(cm::Area::x,at+2,0x20);fixture(cm::Area::x,at+3,buffer);fixture(cm::Area::x,at+4,word());fixture(cm::Area::x,at+5,word());fixture(cm::Area::x,at+7,scene&64?10:0);fixture(cm::Area::x,at+8,0x519b2);}
        fixture(cm::Area::x,0x559f9,0x78000);fixture(cm::Area::x,0x559fd,word());for(unsigned i=0;i<9;++i)fixture(cm::Area::x,0x78000+i,0);
        fixture(cm::Area::x,0x53b03,0x53983);fixture(cm::Area::x,0x53b04,0x53985);fixture(cm::Area::x,0x53b06,0x1000);fixture(cm::Area::x,0x53983,0x78009);fixture(cm::Area::x,0x53984,0x1000);
        fixture(cm::Area::x,0x54ec5,std::array<int,8>{{0x630000,0x620000,0x060000,0x260000,0x070000,0x0f0000,0x400000,0x470000}}[scene/3%8]);fixture(cm::Area::x,0x54ec6,int((scene*37)%128)*0x10000);
        fixture(cm::Area::x,0x54ec9,int(parameter));fixture(cm::Area::x,0x54fef,scene&128?-0x10000:0x7f0000);fixture(cm::Area::x,0x54ed0,std::array<int,4>{{0,7,14,23}}[scene/12%4]);
        if(routed){
            // Stock54FA5 ->54F3C fans out to real54FF0 on a matching
            // global-program identity. Part channels deliberately do not match.
            const int channel=int(scene%4);fixture(cm::Area::x,program+1,0);fixture(cm::Area::x,program+2,channel);fixture(cm::Area::x,0x54131,program);fixture(cm::Area::x,1,0);fixture(cm::Area::x,0x54148,selected?channel:16);fixture(cm::Area::y,0x48467,0);fixture(cm::Area::y,0x16,1);
            for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,0x1f38+i,*native.read(cm::Area::x,program+i));
            for(unsigned i=0;i<16;++i){const unsigned part=0x70040+0x400*i;fixture(cm::Area::x,0x48469+i,int(part));fixture(cm::Area::x,part+0x116,-1);}
        }
        if(scene>=576){
            fixture(cm::Area::x,program+0x2a,0);fixture(cm::Area::x,0x1f62,0);
            for(unsigned segment=0;segment<2;++segment)for(unsigned i=0;i<16;++i)fixture(cm::Area::x,table+34*segment+3+2*i,0x50eec);
        }
        if(scene>=704){
            for(unsigned segment=0;segment<2;++segment)for(unsigned i=0;i<16;++i)fixture(cm::Area::x,table+34*segment+3+2*i,0x53319);
            fixture(cm::Area::x,0x485a4,scene&1?1:0);fixture(cm::Area::x,0x485a6,scene&2?0x555:0);
            for(unsigned i=0;i<12;++i){fixture(cm::Area::x,0x49b50+i,word());fixture(cm::Area::x,0x49b32+i,word());}
        }
        c::Registers initial;initial.m.fill(0xffffff);for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;}
        initial.r[1]=loaded?0x1f38:program;initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=int(parameter);initial.a=123;initial.b=-456;Calls calls;
        const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};const auto code=[&](unsigned at){return native.read(cm::Area::p,at);};
        unsigned externalInvocations=0;RouterProbe route{&externalInvocations};
        if(protocolBody){initial.a=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);constexpr std::array<unsigned,8> modifiers{{0xffffff,0x12ffff,63,0x27f,0x7fd,0x1ff,0,2}};for(unsigned i=0;i<8;++i)initial.m[i]=modifiers[(scene+i)%modifiers.size()];}
        for(unsigned tick=0;tick<3;++tick){
            initial.r[1]=loaded?0x1f38:program;initial.y1=int(parameter);
            if(routed){initial.b=c::I(-0x500000+int(scene%4)*0x10000)*0x1000000;initial.y1=*native.read(cm::Area::x,0x54ec5);initial.y0=int((scene*37)%128)*0x10000;}
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            c::ReturnStack handlerStack;unsigned handlerLa=0,handlerCalls=0;unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000){for(unsigned i=0;i<entries.size();++i)positives[i]+=unsigned(dsp.getPC().var)==unsigned(entries[i]);originalKeyScale+=unsigned(dsp.getPC().var)==0x53319;if(routed&&unsigned(dsp.getPC().var)==0x54ff0){++handlerCalls;handlerLa=reg(Reg_LA);handlerStack.size=reg(Reg_SP);const auto& raw=dsp.readRegs();for(unsigned i=0;i<handlerStack.size;++i)handlerStack.top[i]=unsigned((std::uint64_t(raw.ss[(handlerStack.size-i)&0xfu].var)>>24)&0xffffffu);}dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;c::Result output;
            auto status=c::Status::applied;
            if(routed){v::midi_router::State state{result,0x40};const auto routed=v::midi_router::process(v::midi_router::Entry::mirror5231D,state,read,code,*writes,route,4096,&stack,0x12345);if(routed!=v::midi_router::Status::applied){std::cerr<<"router scene="<<scene<<" tick="<<tick<<" status="<<unsigned(routed)<<'\n';return 1;}result=state.registers;if(externalInvocations)throw std::runtime_error("native controller escaped to accepting policy");if(!handlerCalls||state.programMessageCalls!=handlerCalls||!state.handlerEntryStackKnown||state.handlerEntry!=0x54ff0||state.handlerEntryLoopAddress!=handlerLa||state.handlerEntryStack.size!=handlerStack.size)throw std::runtime_error("native program handler context metadata mismatch");for(unsigned i=0;i<handlerStack.size;++i){++checked;if(state.handlerEntryStack.top[i]!=handlerStack.top[i])throw std::runtime_error("native program handler SSH mismatch");}++routerContexts;output=state.programMessage;routerMessages+=state.programMessageCalls;++routerFrames;}
            else if(protocolBody){const auto applied=virion::ti2::canonical_frame_service::process(0x19b,result,read,*writes);if(applied!=virion::ti2::canonical_frame_service::Status::applied)throw std::runtime_error("native actual19B body rejected");++protocolBodyVisits;}
            else status=c::process(entry,result,read,code,*writes,calls,output,&stack,0x12345);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));created+=output.created;retargeted+=output.retargeted;receivers+=output.receivers;stateMessages+=output.controllerState;if(scene>=576)zeroReceivers+=output.receivers;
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
    for(auto count:positives)if(!count)throw std::runtime_error("missing actual program-message entry");
    if(!created||!retargeted||!receivers||!stateMessages||!routerFrames||!routerMessages||!zeroReceivers||!originalKeyScale||!routerContexts||!protocolBodyVisits)throw std::runtime_error("missing program-message positives");
    std::cout<<"PASS built-in matching-program MIDI controls scenes=1344 retainedScenes=1088 directProtocolResetScenes=256 retainedVisits="<<visits<<" routerFrames="<<routerFrames<<" routerMessages="<<routerMessages<<" created="<<created<<" retargeted="<<retargeted<<" receivers="<<receivers<<" stateMessages="<<stateMessages<<" routerContexts="<<routerContexts<<" protocolBodyVisits="<<protocolBodyVisits<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" originalKeyScale="<<originalKeyScale<<" zeroReceivers="<<zeroReceivers<<" maxError=0; independent physical RAM and complete represented State, real descriptor search, existing/new smoothing records and allocator; actual519B2, native50EEC and native53319 key-scale receivers in this cohort\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

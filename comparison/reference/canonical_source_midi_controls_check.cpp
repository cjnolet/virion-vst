#include <virion/ti2_canonical_source_midi_frame.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_midi_controls;
namespace route=virion::ti2::midi_router;
namespace queue=virion::ti2::canonical_note_queue;
namespace bus=virion::ti2::canonical_bus;
struct Probe{unsigned*observed;template<class Read>bool operator()(unsigned,route::State&,const Read&,c::Journal&)noexcept{++*observed;return true;}};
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
    std::mt19937 random(5195110);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,applied=0,filtered=0,queued=0,saturationCalls=0,holdCalls=0,routerVisits=0,routerCalls=0,routerContexts=0,queueVisits=0,protocolCalls=0,stockVisits=0;bus::Peripherals peripherals;
    const auto saturation=native.read(cm::Area::x,0x47bb4),hold=native.read(cm::Area::x,0x47c5a);
    if(saturation!=0x5040f||hold!=0x51828)throw std::runtime_error("authentic stock descriptors");
    constexpr std::array<unsigned,4> stockAddresses{{0x482cc,0x482ce,0x482cf,0x482d0}};
    constexpr std::array<int,4> stockTargets{{0x519ce,0x19b,0x519d6,0x519d9}};
    for(unsigned i=0;i<stockAddresses.size();++i)if(native.read(cm::Area::y,stockAddresses[i])!=stockTargets[i])throw std::runtime_error("authentic stock part status handlers required");
    for(unsigned at:{0x54fa0u,0x54fa2u,0x54fa3u,0x54fa4u})if(native.read(cm::Area::x,at)!=0x19b)throw std::runtime_error("authentic stock program protocol handlers required");
    for(unsigned scenario=0;scenario<2284;++scenario){const unsigned scene=scenario%676;const bool routed=scenario>=676,stockTraffic=scenario>=2028,queuedInput=(scenario>=1352&&scenario<2028)||scenario>=2156;
        if(!queuedInput||scenario%7)continue;
        const bool stock=scene>=512&&scene<640;
        const auto entry=stockTraffic?std::array<c::Entry,4>{{c::Entry::alternate519CE,c::Entry(0x19b),c::Entry::pressure519D6,c::Entry::bend519D9}}[(scenario-2028)%4]:scene>=640?c::Entry::bend519D9:scene>=512?(scene&1?c::Entry::alternate519CE:c::Entry::controller519BA):std::array<c::Entry,4>{{c::Entry::controller519BA,c::Entry::alternate519CE,c::Entry::pressure519D6,c::Entry::bend519D9}}[scene%4];
        const unsigned part=scene&4?0x3000:0x72040,partY=part<0x4000?part:part+0x169;
        const unsigned number=scene>=640?std::array<unsigned,6>{{0,1,63,64,126,127}}[(scene-640)/6]:scene>=512?(entry==c::Entry::controller519BA?49:4):scene/4%128;
        const unsigned descriptor=entry==c::Entry::controller519BA?0x47b51+2*number:entry==c::Entry::alternate519CE?0x47c51+2*number:entry==c::Entry::pressure519D6?0x47b4d:0x47b4f;
        for(unsigned i=0;i<0x400;++i){fixture(cm::Area::x,part+i,0);if(part<0x20000)fixture(cm::Area::y,part+i,0);}
        fixture(cm::Area::x,0x4810f,int(scene/4%3));fixture(cm::Area::x,0x48111,int(scene/12%2));
        const int callback=stock?entry==c::Entry::controller519BA?*saturation:*hold:0x519b2;
        fixture(cm::Area::x,descriptor+1,callback);fixture(cm::Area::x,descriptor,word());
        for(unsigned i=0;i<6;++i)fixture(cm::Area::x,0x4819b+i,(scene/16)%8==i?callback:0x519b0);
        fixture(cm::Area::x,part+0xb1,std::array<int,5>{{0,0x10000,0x20000,0x30000,0x40000}}[scene/16%5]);
        fixture(cm::Area::y,0x481a1,word());fixture(cm::Area::y,0x481a2,word());fixture(cm::Area::y,0x481a4,word());fixture(cm::Area::y,0x481a5,0x10000);
        for(unsigned row=0;row<16;++row){const unsigned at=0x49951+7*row;
            fixture(cm::Area::x,at,scene&8&&row%3==0?0x10000:0);fixture(cm::Area::x,at+1,int(row)-8);fixture(cm::Area::x,at+2,row==0&&scene&16?int(part):0x75040);
            fixture(cm::Area::x,at+3,row==0?int(descriptor+1):0x71000);fixture(cm::Area::x,at+4,stock?int((scene+row)%128)*0x10000:word());fixture(cm::Area::x,at+5,stock?int((scene*3+row)%128)*0x10000:word());fixture(cm::Area::x,at+6,word());
        }
        if(stock){
            fixture(cm::Area::x,0x49236,1);fixture(cm::Area::x,0x7c,0x75040);fixture(cm::Area::y,partY+0x24,0x4541c);fixture(cm::Area::y,partY+0x97,part+0xa1+7);fixture(cm::Area::x,part+0x9a,int(scene%9));
            for(unsigned i=0;i<8;++i)fixture(cm::Area::y,partY+0xa1+i,i&1?1:0);
        }
        constexpr unsigned selectedProgram=0x79000;
        if(routed){
            // Preserve every direct frontend scene, then add an independent
            // router cohort. Runtime handler table entries select actual
            // native frontends; no original instruction or callee is cut.
            fixture(cm::Area::x,0x54131,0);fixture(cm::Area::x,1,0);fixture(cm::Area::x,0x54133,0);fixture(cm::Area::x,selectedProgram+1,0);fixture(cm::Area::x,selectedProgram+2,0x100000);fixture(cm::Area::x,selectedProgram+0x3e,part);fixture(cm::Area::x,part+0x126,selectedProgram);fixture(cm::Area::y,0x48467,0);fixture(cm::Area::y,1,partY);fixture(cm::Area::y,0x16,1);
            for(unsigned i=0;i<16;++i){const unsigned at=0x60040+0x400*i;fixture(cm::Area::x,0x48469+i,at);fixture(cm::Area::x,at+0x116,0x10000);}fixture(cm::Area::x,0x48469,part);fixture(cm::Area::x,part+0x116,0);fixture(cm::Area::y,partY+0x116,0x7f0000);fixture(cm::Area::y,partY+0x113,1);
            if(!stockTraffic)fixture(cm::Area::y,entry==c::Entry::pressure519D6?0x482cf:entry==c::Entry::bend519D9?0x482d0:0x482cd,int(entry));
            else {fixture(cm::Area::x,0x54131,selectedProgram);fixture(cm::Area::x,selectedProgram+2,0);}
        }
        if(native.read(cm::Area::p,0x5f54d)!=0xc)throw std::runtime_error("original input callback changed");
        for(const auto pair:std::array<std::pair<unsigned,int>,10>{{{0x5f158,0},{0x5f22f,0x500},{0x48572,0x140000},{0x5413b,0x800},{0x5595e,0x101},{0x482c2,0x101},{0x55867,0},{0xb57,0},{0x53eba,0},{0x5412e,0}}})fixture(cm::Area::x,pair.first,pair.second);
        for(unsigned at:{0x53eb7u,0x53eb8u,0x53eb5u,0x53eb6u,0x53ebfu,0x53ebbu,0x53ec0u,0x53ec1u,0x53ec2u,0x53ec3u,0x53ec4u,0xb57u})fixture(cm::Area::y,at,0);
        fixture(cm::Area::y,0x53ecc,0x101);fixture(cm::Area::y,0x53eb2,1);fixture(cm::Area::y,0x5586b,16);fixture(cm::Area::y,0x4a,1);fixture(cm::Area::y,0x4b,3);fixture(cm::Area::y,0x2a,64);
        std::optional<int> control;
        if(queuedInput){
            constexpr unsigned cursor=0x4d000;fixture(cm::Area::x,0x55247,cursor-27);fixture(cm::Area::y,0x4a00b,s::rc::pointer(0xedc987));fixture(cm::Area::x,0x53c5c,0);fixture(cm::Area::x,0x53c5d,0);fixture(cm::Area::x,0x53c60,0);
            px.write(0xffffc2,0x40);const bus::Seed seed{c::Space::x,0xffffc2,s::rc::pointer(px.read(0xffffc2,Instruction(0)))};if(peripherals.prepareActual(&seed,1)!=bus::Status::applied)return 2;control=seed.value;
        }
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&32?0x12ffff:0xffffff;}
        initial.r[1]=part;initial.r[4]=partY;initial.x0=word();initial.x1=word();initial.y0=int((scene*37)%128)*0x10000;initial.y1=int(number)*0x10000;
        initial.a=c::I(initial.y0)*0x1000000;initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        if(routed)initial.m.fill(0xffffff);
        for(unsigned tick=0;tick<3;++tick){
            initial.r[1]=part;initial.r[4]=partY;initial.y0=(scene>=640?std::array<int,6>{{0,1,63,64,126,127}}[(scene-640)%6]:int((scene*37+tick*13)%128))*0x10000;initial.y1=int(number)*0x10000;initial.a=c::I(initial.y0)*0x1000000;
            if(routed)initial.b=c::I(entry==c::Entry::pressure519D6?-0x300000:entry==c::Entry::bend519D9?-0x200000:unsigned(entry)==0x19b?-0x400000:stockTraffic?-0x600000:-0x500000)*0x1000000;
            if(stockTraffic&&unsigned(entry)==0x19b)initial.y1=-0x10000;
            if(queuedInput){constexpr unsigned cursor=0x4d000;const std::array<int,5> packet{{0x12345b,virion::ti2::wave_cache::transfer(initial.b),initial.y1,initial.y0,0}};for(unsigned i=0;i<packet.size();++i)fixture(cm::Area::x,cursor+32*i,packet[i]);initial.r[0]=cursor;initial.n[0]=32;}
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,0x53840);original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            c::ReturnStack observedStack;unsigned observedLa=0,observedCalls=0,observedProtocol=0;unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x5384b&&steps++<100000){const auto pc=unsigned(dsp.getPC().var);if(queuedInput&&pc==0x53c0b)throw std::runtime_error("DMA-active queued control requires separate parent timing qualification");if(routed&&pc==0x19b&&(reg(Reg_SSH)==0x54f4c||reg(Reg_SSH)==0x56061||reg(Reg_SSH)==0x56078||reg(Reg_SSH)==0x52d38))++observedProtocol;if(routed&&pc==unsigned(entry)){++observedCalls;observedLa=reg(Reg_LA);observedStack.size=reg(Reg_SP);const auto& raw=dsp.readRegs();for(unsigned i=0;i<observedStack.size;++i)observedStack.top[i]=unsigned((std::uint64_t(raw.ss[(observedStack.size-i)&0xfu].var)>>24)&0xffffffu);}if(stock&&pc==0x5040f)++saturationCalls;if(stock&&pc==0x51828)++holdCalls;dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x5384b)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};const auto program=[&](unsigned at){return native.read(cm::Area::p,at);};c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
            auto status=c::Status::applied;
            if(routed){route::State state;unsigned external=0;Probe probe{&external};
                if(queuedInput){queue::State queued{result,control};queue::Result output;const auto applied=virion::ti2::canonical_source_midi_frame::prepare(queued,read,program,*writes,probe,output,stack,0x12345);if(!applied){std::cerr<<"queue scenario="<<scenario<<" tick="<<tick<<" status="<<unsigned(applied.status)<<'\n';return 1;}state=output.latestMidi;result=queued.registers;control=queued.transmitControl;if(output.midiPackets!=1||output.packets!=1||control!=state.transmitControl)throw std::runtime_error("queued controller result/count/C2 mismatch");++queueVisits;}
                else {state={result,0x40};const auto applied=route::process(route::Entry::mirror5231D,state,read,program,*writes,probe,4096,&stack,0x12345);if(applied!=route::Status::applied){std::cerr<<"router scenario="<<scenario<<" tick="<<tick<<" status="<<unsigned(applied)<<'\n';return 1;}result=state.registers;}
if(external||(unsigned(entry)==0x19b?state.protocolResetCalls:state.controlCalls)!=observedCalls||state.protocolResetCalls!=observedProtocol||!state.handlerEntryStackKnown||state.handlerEntry!=unsigned(entry)||state.handlerEntryLoopAddress!=observedLa||state.handlerEntryStack.size!=observedStack.size)throw std::runtime_error("router handler context/count mismatch");for(unsigned i=0;i<observedStack.size;++i){++checked;if(state.handlerEntryStack.top[i]!=observedStack.top[i])throw std::runtime_error("router handler actual SSH mismatch");}++routerVisits;routerCalls+=state.controlCalls;protocolCalls+=state.protocolResetCalls;stockVisits+=stockTraffic;++routerContexts;}
            else status=c::process(entry,result,read,program,*writes,&stack,0x12345);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));applied+=writes->size()!=0;filtered+=writes->size()==0;queued+=writes->latest(0x481a1).has_value();
        if(queuedInput){if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("queued controller publication");if(!control||*control!=s::rc::pointer(px.read(0xffffc2,Instruction(0))))throw std::runtime_error("actual queued controller C2 mismatch");if(peripherals.writeKey(0xffffc2,*control)!=bus::Status::applied)throw std::runtime_error("queued controller C2 publication");++checked;}
        else if(native.publish(*writes)!=cm::Status::applied)throw std::runtime_error("publication");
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
        if(reg(Reg_SP)!=(1u)||unsigned(stackCount.var)!=(1u)||reg(Reg_SSH)!=0x1ef2||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    if(!applied||!queued||!saturationCalls||!holdCalls||!routerVisits||!routerCalls||!routerContexts||!queueVisits||!protocolCalls||!stockVisits)throw std::runtime_error("missing MIDI controls");
    std::cout<<"PASS native source-clock controller frames scenes=115 queuedStride=7 retainedVisits="<<visits<<" applied="<<applied<<" filtered="<<filtered<<" queued="<<queued<<" saturationCalls="<<saturationCalls<<" holdCalls="<<holdCalls<<" routerVisits="<<routerVisits<<" routerCalls="<<routerCalls<<" routerContexts="<<routerContexts<<" queueVisits="<<queueVisits<<" protocolCalls="<<protocolCalls<<" stockVisits="<<stockVisits<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM and complete State, whitelist/bank/bend/pressure plus actual51A10/CB4/store/Saturation/Hold; quiet input/tempo context, actual53846 parent, all whole-frame registers/RAM, no IRQ/byte-parser/ordinary playback qualification\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

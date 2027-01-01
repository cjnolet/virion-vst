#include <virion/ti2_canonical_note_queue.hpp>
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
namespace bus=virion::ti2::canonical_bus;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
struct Policy {unsigned*observed;template<class R>bool operator()(unsigned,virion::ti2::midi_router::State&,const R&,c::Journal&)noexcept{++*observed;return true;}};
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

    std::mt19937 random(53515389);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,onPackets=0,offPackets=0,midiPackets=0,clears=0,created=0,packets=0,searches=0,searchEnds=0;
    unsigned captures=0,replays=0,resyncs=0;std::array<unsigned,1> positives{};constexpr std::array<c::Entry,1> entries{{c::Entry::parent53C6F}};
    for(unsigned scene=0;scene<512;++scene){
        const auto entry=entries[0];constexpr unsigned program=0x79000,work=0x74000,node=0x74300,cursor=0x4d000;const unsigned k=scene;const bool loaded=scene&8,mono=k&1,empty=(entry==c::Entry::parent53C6F||entry==c::Entry::dispatch53CDC||entry==c::Entry::on53D51)&&k%3==0;
        for(unsigned at=0x1f38;at<=0x1f8b;++at)fixture(cm::Area::x,at,0);
        for(unsigned at=0;at<0x3f;++at)fixture(cm::Area::x,program+at,0);
        fixture(cm::Area::x,program+3,0x80000);fixture(cm::Area::x,program+4,3);fixture(cm::Area::x,program+6,k%3?3:0);fixture(cm::Area::x,program+0xb,work);fixture(cm::Area::x,program+0x1b,mono&&k%4?node:0);fixture(cm::Area::x,program+0x39,int(k)*13);
        constexpr unsigned part=0x72040,partY=part+0x169;fixture(cm::Area::x,program+0x3e,part);
        for(unsigned lane=0;lane<3;++lane){fixture(cm::Area::x,part-0x21+8*lane,word());fixture(cm::Area::x,0x53c65+lane,word());}fixture(cm::Area::y,partY+0x9a,word());fixture(cm::Area::x,0x53c68,word());
        for(unsigned at=0;at<0x3f;++at)fixture(cm::Area::x,0x1f38+at,*native.read(cm::Area::x,program+at));
        fixture(cm::Area::x,0x54131,program);fixture(cm::Area::x,0x54132,program);fixture(cm::Area::x,0x54133,loaded?program:0);fixture(cm::Area::x,0x54134,0);fixture(cm::Area::x,0x54135,work);fixture(cm::Area::x,0x54141,0);fixture(cm::Area::x,0x54142,0);fixture(cm::Area::x,0x5412e,0);fixture(cm::Area::x,1,0);
        fixture(cm::Area::x,0x53c5d,empty?0:program);fixture(cm::Area::x,0x53c5e,0);fixture(cm::Area::x,0x53c5c,k%4?program:0);fixture(cm::Area::x,0x53c55,0x4e000);fixture(cm::Area::x,0x53c57,0x4f000);fixture(cm::Area::x,0x53c60,0);
        fixture(cm::Area::x,0x55c5d,mono?1:0);fixture(cm::Area::x,0x55c5c,int(k%3)*0x10000);fixture(cm::Area::x,0x55c62,int(k%3)-1);fixture(cm::Area::x,0x55868,0x12345);fixture(cm::Area::x,0x55865,0x10000);fixture(cm::Area::x,0x5ccea,0x5cceb);fixture(cm::Area::y,0x16,1);fixture(cm::Area::y,0x17,0x7fffff);fixture(cm::Area::y,0x2a,64);
        fixture(cm::Area::x,0x53983,0x80000);fixture(cm::Area::x,0x53984,0x10000);fixture(cm::Area::x,0x53b03,0x53983);fixture(cm::Area::x,0x53b04,0x53985);fixture(cm::Area::x,0x53b05,0x53b03);fixture(cm::Area::x,0x53b06,0x10000);
        const int pitch=int(48+scene%36)*0x10000,velocity=int(1+scene%127)*0x10000;
        for(unsigned i=0;i<3;++i){const unsigned at=work+0x100*i;for(unsigned f=0;f<0x15;++f)fixture(cm::Area::x,at+f,0);fixture(cm::Area::x,at,program);fixture(cm::Area::x,at+2,i<2?int(at+0x100):0);fixture(cm::Area::x,at+7,int(2+k%4)*0x10000);fixture(cm::Area::x,at+9,pitch+(mono&&k%3==1?0x20000:0));fixture(cm::Area::x,at+0xa,0x230000);fixture(cm::Area::x,at+0xd,11);}
        fixture(cm::Area::x,node,0);fixture(cm::Area::x,node+1,pitch);fixture(cm::Area::x,node+2,0x270000);
        const int stamp=std::array<int,6>{{-0x800000,-1,0,0x3ffff,0x40000,0x7fffff}}[k%6];
        const std::array<int,12> stream{{0x123456,empty&&k%5==0?1:0,pitch,velocity,stamp,0x123457,pitch,0x320000,0x123458,0x123459,0x12345a,0}};
        for(unsigned i=0;i<stream.size();++i)fixture(cm::Area::x,cursor+32*i,stream[i]);
        if(entry==c::Entry::midi53E07){fixture(cm::Area::x,cursor,123);fixture(cm::Area::x,cursor+32,pitch);fixture(cm::Area::x,cursor+64,velocity);}
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();initial.a=123;initial.b=-456;
        const unsigned offset=entry==c::Entry::on53D51?1:entry==c::Entry::off53D89?6:entry==c::Entry::clear53DB7?9:entry==c::Entry::hold53DC4?10:entry==c::Entry::release53DCD?11:0;
        const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};
        for(unsigned tick=0;tick<3;++tick){initial.r[0]=cursor+32*offset;initial.n[0]=32;
            fixture(cm::Area::x,0x55247,cursor-27);fixture(cm::Area::y,0x4a00b,scene%4?s::rc::pointer(0xedc987):0);fixture(cm::Area::y,0x4a02b,s::rc::pointer(0xedc987));fixture(cm::Area::x,0x48293,int(scene%3));
            for(unsigned i=0;i<7;++i)fixture(cm::Area::y,cursor-27+43+32*i,i?int(scene*17+i):int(tick)*0x10000);
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned countOn=0,countOff=0,countMidi=0,countClears=0,countCreated=0,countPackets=0;unsigned steps=0;
            do{const auto pc=unsigned(dsp.getPC().var);for(unsigned i=0;i<entries.size();++i)positives[i]+=pc==unsigned(entries[i]);captures+=pc==0x560ed&&*native.read(cm::Area::x,0x53c5c)!=0;replays+=pc==0x56103&&*native.read(cm::Area::x,0x53c5d)!=0;resyncs+=pc==0x53e85;countOn+=pc==0x53d51;countOff+=pc==0x53d89;countMidi+=pc==0x53e07;countClears+=pc==0x53dc3;countCreated+=pc==0x547f8;countPackets+=pc==0x53cdf;searches+=pc==0x53d5a;searchEnds+=pc==0x53d5c&&acc(Reg_A)==0;dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=0x1ef2&&++steps<300000);if(steps>=300000)throw std::runtime_error("original queue watchdog scene="+std::to_string(scene));
            c::State state{initial,std::nullopt};writes->clear();c::Result output;unsigned observed=0;Policy policy{&observed};c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
            const auto status=c::process(entry,state,read,*writes,policy,output,4096,&stack,0x12345);if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}if(observed||state.transmitControl)throw std::runtime_error("unexpected policy or TX in program/control queue cohort");
            if(output.onPackets!=countOn||output.offPackets!=countOff||output.midiPackets!=countMidi||output.clears!=countClears||output.program.created!=countCreated||output.packets!=countPackets||output.physical.noteOns)throw std::runtime_error("native/original queue count mismatch");
            auto result=state.registers;onPackets+=countOn;offPackets+=countOff;midiPackets+=countMidi;clears+=countClears;created+=countCreated;packets+=countPackets;
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));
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
        if(reg(Reg_SP)!=0u||unsigned(stackCount.var)!=0u||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }

    for(auto n:positives)if(!n)throw std::runtime_error("missing queue entry positive");if(!captures||!replays||!resyncs)throw std::runtime_error("missing retained parent branches");if(!onPackets||!offPackets||!created||!clears||!searches||!searchEnds)throw std::runtime_error("missing program/control queue branch positive");
    std::cout<<"PASS native retained queue parent header/capture/replay/resync scenes=512 retainedVisits="<<visits<<" packets="<<packets<<" onPackets="<<onPackets<<" offPackets="<<offPackets<<" midiGuards="<<midiPackets<<" clears="<<clears<<" created="<<created<<" searches="<<searches<<" searchEnds="<<searchEnds<<" captures="<<captures<<" replays="<<replays<<" resyncs="<<resyncs<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independent RAM/register-State and unmodified original packet bodies; no physical-class, negative MIDI, real DMA/timer/IRQ or ordinary streaming qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

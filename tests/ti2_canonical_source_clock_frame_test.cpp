#include <virion/ti2_canonical_source_clock_frame.hpp>
#include <virion/ti2_canonical_tempo_frame.hpp>
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>
#include <map>
#include <memory>

namespace frame=virion::ti2::canonical_source_clock_frame;
namespace v=virion::ti2;

static bool same(const frame::Registers& a,const frame::Registers& b){
    return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&
           a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
}

static void checkTempoRetirement(){
    namespace tempo=v::canonical_tempo_frame;
    using Status=tempo::Status;
    using Writes=dsp_lab::runtime::FixedWriteJournal<int,unsigned,1>;
    const auto read=[](tempo::Space space,unsigned at)->std::optional<int>{
        if(space==tempo::Space::y&&at==0x16)return 1;
        return {};
    };
    Writes writes;
    tempo::Cursor cursor;
    cursor.counters={100,200,true,false};
    cursor.status=0x15;
    cursor.returns.size=1;
    cursor.returns.top[0]=0x1ef2;
    assert(tempo::step(cursor,read,writes,true)==Status::applied);
    assert(cursor.pc==0x53105&&cursor.returns.top[0]==0x53844&&cursor.outerStatus==0x15);
    assert(tempo::step(cursor,read,writes,true)==Status::applied);
    assert(cursor.pc==0x53ed0&&cursor.returns.top[0]==0x53107&&cursor.tempoStatus==0x15);
    assert(tempo::step(cursor,read,writes,true)==Status::missingWord);
    assert(cursor.pc==0x53ed0&&cursor.counters.instructions==102&&cursor.counters.cycles==208);

    // Captured divide entry. A masked/unserviced board boundary leaves the
    // complete group unretired, and a deadline within the group is seen at
    // the following NOP rather than a hypothetical intermediate DIV step.
    cursor.pc=0x53f32;
    cursor.registers.a=0x8000000000;
    cursor.counters={158,325,true,false};
    cursor.status=0x10;
    const auto before=cursor;
    assert(tempo::step(cursor,read,writes,false)==Status::eventBoundary);
    assert(cursor.pc==before.pc&&cursor.counters.instructions==158&&same(cursor.registers,before.registers));
    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    const auto repeat=tempo::step(cursor,read,writes,true);
    allocation_probe::trackAllocations=false;
    assert(repeat==Status::applied&&!allocation_probe::allocations);
    assert(cursor.pc==0x53f34&&cursor.counters.instructions==183&&cursor.counters.cycles==354&&
           cursor.registers.a==0x7fff7f&&cursor.status==0x51);
    assert(tempo::step(cursor,read,writes,false)==Status::eventBoundary);
    assert(tempo::step(cursor,read,writes,true)==Status::applied&&cursor.pc==0x53f35);
    assert(writes.stage(1,7));
    assert(tempo::step(cursor,read,writes,true)==Status::capacity);
    assert(cursor.pc==0x53f35&&cursor.counters.instructions==184&&writes.latest(1)==7);
    writes.clear();
    assert(tempo::step(cursor,read,writes,true)==Status::applied&&cursor.pc==0x53f37);
    assert(writes.latest(v::wave_cache::key(tempo::Space::y,0x53ec4))==0x7fff7f);
    assert(tempo::step(cursor,read,writes,true)==Status::complete);
    assert(cursor.returns.size==2&&cursor.returns.top[0]==0x53844&&cursor.outerStatus==0x15&&
           !cursor.tempoStatus&&cursor.counters.instructions==186&&cursor.counters.cycles==361);
}

int main(){
    checkTempoRetirement();
    std::map<unsigned,int> memory;
    const auto x=[&](unsigned at,int word){memory[*v::canonical_bus::key(frame::Space::x,at)]=word;};
    const auto y=[&](unsigned at,int word){memory[*v::canonical_bus::key(frame::Space::y,at)]=word;};
    const auto keyY=[](unsigned at){return *v::canonical_bus::key(frame::Space::y,at);};
    const auto read=[&](frame::Space space,unsigned at)->std::optional<int>{
        const auto key=v::canonical_bus::key(space,at);
        if(!key)return {};
        const auto found=memory.find(*key);
        return found==memory.end()?std::nullopt:std::optional<int>{found->second};
    };

    for(unsigned at:{0x5f158u,0x53ebau,0xb57u,0x48293u,0x5412eu,0x55867u,0x55865u,
                    0x55868u,0x483d7u,0x482c9u,0x482c8u})x(at,0);
    for(unsigned at:{0x53eb7u,0x53eb8u,0x53eb5u,0x53eb6u,0x53ebfu,0x53ebbu,0x53ec1u,
                    0x53ebau,0x48574u,0xb57u,0x4a00bu})y(at,0);
    x(0x5f22f,0x500);x(0x5f54d,0xc);x(0x48572,0x140000);
    x(0x5586b,0x300);x(0x5413b,0x800);x(0x5595e,0x101);
    x(0x482c2,0x101);y(0x53ecc,0x101);y(0x53eb2,1);
    y(0x16,1);y(0x2a,0x200);y(0x4a,1);y(0x4b,3);
    frame::Registers initial;
    initial.m.fill(0xffffff);
    auto registers=initial;
    auto writes=std::make_unique<frame::Journal>();

    using Timing=v::canonical_wait_epoch::BridgeStatus;
    const frame::InputCaller inputCaller{0x340,1,true};
    const v::canonical_wait_epoch::BridgeInterval quiet{13,true,false};
    assert(writes->stage(9,7));
    for(const auto limit:{v::canonical_wait_epoch::BridgeInterval{12,true,false},
                         v::canonical_wait_epoch::BridgeInterval{13,true,true},
                         v::canonical_wait_epoch::BridgeInterval{13,false,false}}){
        assert(frame::stepQuietInput(registers,read,*writes,inputCaller,limit).timing.status==Timing::eventBoundary);
        assert(same(registers,initial)&&writes->size()==1&&writes->latest(9)==7);
    }
    assert(frame::stepQuietInput(registers,read,*writes,{0x340,14,true},quiet).timing.status==Timing::invalidInput);
    assert(frame::stepQuietInput(registers,read,*writes,{0x340,1,false},quiet).timing.status==Timing::invalidInput);
    assert(same(registers,initial)&&writes->size()==1&&writes->latest(9)==7);
    assert(writes->stage(0x5f54d,0));
    assert(frame::stepQuietInput(registers,read,*writes,inputCaller,quiet).timing.status==Timing::unknownTiming);
    assert(same(registers,initial)&&writes->size()==2&&writes->latest(0x5f54d)==0);
    writes->clear();
    assert(writes->stage(0x5f158,1));
    assert(frame::stepQuietInput(registers,read,*writes,inputCaller,quiet).timing.status==Timing::unknownTiming);
    assert(same(registers,initial)&&writes->size()==1&&writes->latest(0x5f158)==1);
    writes->clear();

    assert(writes->stage(0x5f22f,0x260));
    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    const auto inputStep=frame::stepQuietInput(registers,read,*writes,inputCaller,quiet);
    allocation_probe::trackAllocations=false;
    assert(inputStep&&inputStep.timing.continuation==0x53842&&inputStep.timing.instructions==13&&
           inputStep.timing.cycles==34&&inputStep.status==0x355&&!allocation_probe::allocations);
    assert(writes->latest(0x5f22f)==0&&registers.a==0&&registers.x0==0x261);
    assert(memory[0x5f22f]==0x500);
    writes->clear();registers=initial;

    v::canonical_registers::ReturnStack stack;
    stack.size=1;
    stack.top[0]=0x1ef2;
    const frame::InputCaller unmasked{0x40,1,true};
    frame::InputTail tail;
    assert(frame::stepInputToReturn(registers,read,*writes,unmasked,{11,true,false},stack,tail).timing.status==
           Timing::eventBoundary);
    assert(same(registers,initial)&&!writes->size()&&!tail.prepared);
    const auto split=frame::stepInputToReturn(registers,read,*writes,unmasked,{12,true,false},stack,tail);
    assert(split&&split.timing.continuation==0x101&&split.timing.instructions==12&&split.timing.cycles==31);
    assert(tail.prepared&&tail.status==0x54&&tail.returns.size==2&&tail.returns.top[0]==0x53842&&
           tail.returns.top[1]==0x1ef2&&writes->latest(0x5f22f)==0x29f);

    v::canonical_audio_peripherals::State<> audio;
    const v::canonical_esai_clock::Counters counts{100,200,true,false};
    const v::canonical_irq_arbitration::Context epoch{100,{0,0,v::canonical_serial_sync::Processing::ordinary,false},true,true};
    const v::canonical_irq_arbitration::Pending pending{0x7e,100};
    assert(audio.interrupts.prepareActual(epoch,&pending,1,true)==v::canonical_irq_arbitration::Status::ready);
    const auto blocked=frame::stepInputReturn(tail,audio,counts,{},100,true);
    assert(!blocked&&blocked.returned.timing.status==Timing::eventBoundary&&blocked.blockingVector==0x7e);
    assert(audio.interrupts.pendingCount()==1&&tail.prepared&&tail.returns.size==2);

    assert(audio.interrupts.prepareActual(epoch,nullptr,0,true)==v::canonical_irq_arbitration::Status::ready);
    const auto completed=frame::stepInputReturn(tail,audio,counts,{},101,true);
    assert(completed&&!completed.servicedAudio&&completed.returned.timing.continuation==0x53842&&
           completed.returned.timing.instructions==1&&completed.returned.timing.cycles==3);
    assert(!tail.prepared&&tail.returns.size==1&&tail.returns.top[0]==0x1ef2&&tail.status==0x54);
    assert(!frame::stepInputReturn(tail,audio,counts,{},101,true));
    writes->clear();registers=initial;

    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    const auto ready=frame::prepare(registers,read,*writes);
    allocation_probe::trackAllocations=false;
    if(!ready)std::cerr<<"endpoint "<<std::hex<<ready.endpoint<<" status "<<ready.dependencyStatus<<"\n";
    assert(ready&&ready.continuation==0x5630a&&!allocation_probe::allocations);
    assert(writes->latest(keyY(0x4a))==4&&writes->latest(keyY(0x4b))==5);
    assert(writes->latest(0x5f22f)==0x500-0x261&&writes->latest(0x5586b)==0x310);
    assert(writes->latest(0x55865)==0x10000&&writes->latest(0x5586c)==0x3ff);
    assert(memory[keyY(0x4a)]==1&&memory[keyY(0x4b)]==3);
    unsigned clockIndex=0,scaleIndex=0;
    for(unsigned i=0;i<writes->size();++i){
        if(writes->at(i)->address==keyY(0x4a))clockIndex=i+1;
        if(writes->at(i)->address==0x5586b)scaleIndex=i+1;
    }
    assert(clockIndex&&scaleIndex>clockIndex);
    const auto needed=writes->size();
    const auto publish=[&]{for(unsigned i=0;i<writes->size();++i)memory[writes->at(i)->address]=writes->at(i)->value;writes->clear();};
    publish();
    assert(frame::prepare(registers,read,*writes));
    assert(writes->latest(keyY(0x4a))==9&&writes->latest(keyY(0x4b))==11);
    writes->clear();registers=initial;

    // Provisional clock words from an earlier boundary are visible, even
    // when the current bank still holds the previous note's phase seed.
    assert(writes->stage(keyY(0x4a),-8)&&writes->stage(keyY(0x4b),3));
    assert(frame::prepare(registers,read,*writes));
    assert(writes->latest(keyY(0x4a))==-5&&writes->latest(keyY(0x4b))==-4);
    writes->clear();registers=initial;

    // A late unknown MIDI action rejects the entire frame prefix, including
    // its otherwise valid random advance and all prior stores.
    x(0x482c2,0x77777);
    assert(writes->stage(0x5f22f,1234));
    const auto late=frame::prepare(registers,read,*writes);
    assert(!late&&late.endpoint==0xd8f&&late.continuation==0&&same(registers,initial));
    assert(writes->size()==1&&writes->latest(0x5f22f)==1234&&!writes->latest(keyY(0x4a)));
    writes->clear();x(0x482c2,0x101);

    // Capacity errors after successful subcalls may not leak partial state.
    while(writes->size()<writes->capacity()-needed+1)assert(writes->stage(9,7));
    const auto retained=writes->size();
    const auto capacity=frame::prepare(registers,read,*writes);
    assert(!capacity&&writes->size()==retained&&same(registers,initial)&&writes->latest(9)==7);
    writes->clear();

    // An unavailable external-input body is reported before the clock.
    x(0x5f158,1);x(0x55248,0);
    const auto input=frame::prepare(registers,read,*writes);
    assert(!input&&input.status==frame::Status::rejectedInput&&input.endpoint==0x5f25b);
    assert(same(registers,initial)&&!writes->size());
    std::cout<<"PASS native source clock frame order, retained random state, journal forwarding, rollback and zero allocations\n"
             <<"PASS clocked input countdown, callback and event boundary admission, caller status and zero allocations\n"
             <<"PASS resumable input return stack, pending vector preservation and one-time RTS\n";
}

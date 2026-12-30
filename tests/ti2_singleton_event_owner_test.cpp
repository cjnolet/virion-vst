#include "virion/ti2_singleton_event_owner.hpp"
#include <cassert>
#include <iostream>
namespace s=virion::ti2::singleton_event;
namespace a=virion::ti2::voice_admission;
// Authored control-flow double ONLY. No original graph/source/audio claim.
// All actual arithmetic/arbitration slices are checked separately against
// original instructions. Missing graph kernels remain rejected in the owner.
struct Kernels {
    bool supported=true,available=true;unsigned initializations=0,rebuilds=0;
    std::array<unsigned,512> order{};unsigned used=0;
    bool supports(const s::Startup&)const{return supported;}
    bool preparePhysical(std::size_t,const virion::ti2::voice_work::PhysicalVoice&){return available;}
    bool initializeFresh(std::size_t,const virion::ti2::voice_work::PhysicalVoice& physical,
                         virion::ti2::voice_work::Saved& saved,int trigger){
        assert(trigger==0x10000);assert(physical.state==0x10000);
        assert(physical.note==saved.at(0x1f80));++initializations;return available;
    }
    bool beforeReleaseScan(a::Budget&){order[used++]=1000;return available;}
    bool cacheReleasePhase(std::size_t physical){order[used++]=1100+unsigned(physical);return available;}
    bool afterReleaseScan(a::Budget&){order[used++]=1200;return available;}
    bool rebuild(std::size_t,virion::ti2::voice_work::Saved&){++rebuilds;return available;}
    std::optional<int> visit(s::WorkVisit visit){
        order[used++]=unsigned(visit.physical*100+visit.sourceOffset);
        assert(visit.saved);assert(visit.ring<1536);return available?std::optional<int>{0x200000}:std::nullopt;
    }
    std::optional<int> setControl(unsigned cc,unsigned value){return cc==64&&value>=64?1:0;}
    std::optional<int> releaseVelocity(unsigned velocity){return int(velocity*66052);}
};
int main() {
    s::Startup startup;startup.part=0x70000;startup.midiChannel=3;
    startup.scan={0x50,1};startup.originalY17=0x7fffff;
    startup.graphExponent=6;startup.voiceExponentLimit=4;startup.freshSingletonSupported=true;
    startup.activationWords[0]=1234;startup.activationWords[1]=5678;
    Kernels kernel;s::FreshSingletonOwner<8,Kernels> owner(startup,kernel);
    assert(owner.midi(0x92,60,100,0)==s::Status::ignored);
    assert(owner.midi(0x93,60,100,0)==s::Status::applied);
    assert(owner.midi(0x93,64,99,0)==s::Status::applied);
    assert(owner.midi(0x93,67,98,0)==s::Status::applied);
    assert(owner.partVoiceCount()==3&&kernel.initializations==3);
    assert(owner.works()[0].saved.at(0x1f85)==1234);
    assert(owner.works()[1].saved.at(0x1f85)==5678);
    assert(owner.visitProgram(0x100)==s::Status::applied);
    // Original circular insertion A,B,C -> B,A,C, four partitions apiece.
    assert(kernel.order[0]==100&&kernel.order[4]==0&&kernel.order[8]==200);
    assert(kernel.rebuilds==3&&kernel.used==12);
    assert(owner.midi(0xb3,64,127,0)==s::Status::applied);
    assert(owner.midi(0x83,60,70,0)==s::Status::applied);
    assert(owner.physical().voices[0].state==0);
    assert(owner.midi(0xb3,64,0,0)==s::Status::applied);
    assert(owner.physical().voices[0].state==-0x10000);
    assert(owner.beginEventService()==s::Status::applied);
    assert(owner.budget().epoch==0x10000);
    assert(owner.globalService()==s::Status::applied);
    assert(kernel.order[12]==1000&&kernel.order[13]==1100&&kernel.order[14]==1200);
    assert(owner.partVoiceCount()==2&&owner.physical().voices[0].state==-0x20000);
    assert(owner.visitProgram(0x100)==s::Status::applied);
    assert(owner.works()[0].saved.releasesEnvelopes());
    // Delayed insertion preserves the old anchor rather than making a FIFO.
    assert(owner.midi(0x93,72,80,0x30000)==s::Status::applied);
    assert(owner.works()[3].saved.at(0x1f7f)==0x60000);
    const auto before=kernel.used;assert(owner.visitProgram(0x100)==s::Status::applied);
    assert(kernel.order[before]==100&&kernel.order[before+4]==0&&
           kernel.order[before+8]==300&&kernel.order[before+12]==200);
    // Explicit unsupported states leave physical/storage admission intact.
    startup.budget.programState=0x80000;
    Kernels blocked;s::FreshSingletonOwner<1,Kernels> pending(startup,blocked);
    assert(pending.midi(0x93,60,100,0)==s::Status::unsupportedPending);
    assert(!pending.works()[0].occupied&&blocked.initializations==0);
    startup.budget.programState=0;blocked.supported=false;
    s::FreshSingletonOwner<1,Kernels> unsupported(startup,blocked);
    assert(unsupported.midi(0x93,60,100,0)==s::Status::unsupportedProgram);
    blocked.supported=true;blocked.available=false;
    s::FreshSingletonOwner<1,Kernels> missing(startup,blocked);
    assert(missing.midi(0x93,60,100,0)==s::Status::missingOriginalKernel);
    assert(!missing.works()[0].occupied);
    blocked.available=true;s::FreshSingletonOwner<1,Kernels> small(startup,blocked);
    assert(small.midi(0x93,60,100,0)==s::Status::applied);
    assert(small.midi(0x93,62,100,0)==s::Status::storageFull);
    assert(small.visitProgram(0)==s::Status::applied);
    assert(small.visitProgram(0)==s::Status::applied);
    assert(small.visitProgram(0x7fffff)==s::Status::unsupportedRetirement);
    assert(!a::eventGroupReady(0x30000,0x10000,64,0,0));
    assert(a::eventGroupReady(0x20000,0x10000,64,0,0));
    assert(!a::eventGroupReady(0x20000,0x10000,64,1,0));
    assert(a::finishRequestTime(0,0x10000)==0);
    assert(a::finishRequestTime(0x20000,0x10000)==0x20000);
    std::cout<<"PASS raw MIDI lifecycle, circular work order, delayed insertion, release phase/visit markers, partition producer, explicit missing graph/pending/retirement gates\n";
}

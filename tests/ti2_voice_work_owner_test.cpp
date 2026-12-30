#include "virion/ti2_voice_work_owner.hpp"
#include <cassert>
namespace w=virion::ti2::voice_work;
int main() {
    w::PhysicalPool pool;
    const auto a=pool.admitSingleton(0x70000,60*65536,100*66052);assert(a&&*a==0);
    assert(pool.voices[0].state==0x10000&&pool.voices[0].spread==0);
    const auto b=pool.admitSingleton(0x70000,60*65536,90*66052);assert(b&&*b==1);
    pool.voices[1].state=0x30000;
    assert(pool.noteOff(0x70000,60*65536,1,1234,55));
    assert(pool.voices[0].state==0&&pool.voices[0].offVelocity==1234);
    assert(pool.voices[1].state==0x20000&&pool.voices[1].offVelocity==90*66052);
    assert(pool.pedalUp(0x70000,55)&&pool.voices[0].state==-0x10000);
    const auto old=pool.voices;assert(!pool.noteOff(0,0,0,0,56));assert(pool.voices[0].state==old[0].state);
    for(auto& voice:pool.voices)voice.state=1;
    assert(!pool.admitSingleton(0,0,0));
    auto saved=w::activate(0x70000,60*65536,100*65536,0x7fffff,123);
    assert(saved.x.size()==21&&saved.fade()==0x7fffff);
    assert(saved.at(0x1f83)==1&&!saved.releasesEnvelopes());
    saved.at(0x1f7e)=0x20000;auto visit=w::beginVisit(saved,8);assert(visit&&visit->dispatch==w::Dispatch::graph);
    assert(saved.at(0x1f7f)==0x20000&&saved.at(0x1f84)==1);
    w::beginVisit(saved,8);assert(saved.at(0x1f84)==1);
    saved.at(0x1f7e)=0x10000;visit=w::beginVisit(saved,8);
    assert(visit&&visit->graphAdaptiveShift==6&&visit->restoreAdaptiveShift==8&&saved.fade()==0);
    assert(saved.at(0x1f7f)==0x20000); // repeated state1 visits continue fade branch
    saved.at(0x1f89)=0x5f0;assert(w::advanceRing(saved,0x40)==0x5f0&&saved.at(0x1f89)==0x30);
    saved.at(0x1f89)=0x600;assert(!w::advanceRing(saved,64));
    auto silent=w::prepareSilent(7);assert(silent.fade()==0);
    assert(w::beginVisit(silent,6)->dispatch==w::Dispatch::rebuildGraph&&silent.at(0x1f7f)==0x40000);
    auto bound=w::activate(0x70000,0,0,0x7fffff,0);w::Word ownerVoices=1;
    pool.voices[0].state=-0x10000;
    assert(w::servicePendingRelease(pool.voices[0],bound,ownerVoices));
    assert(ownerVoices==0&&pool.voices[0].state==-0x20000&&bound.at(0x1f7e)==0x20000);
    assert(!bound.releasesEnvelopes());w::beginVisit(bound,6);assert(bound.releasesEnvelopes());
    assert(!w::servicePendingRelease(pool.voices[0],bound,ownerVoices)&&ownerVoices==0);
    w::retriggerWork(bound,ownerVoices);assert(ownerVoices==1&&!bound.releasesEnvelopes());
    assert(bound.at(0x1f7e)==0x40000&&bound.at(0x1f7f)==0x40000&&bound.at(0x1f87)==-1);
    w::retriggerWork(bound,ownerVoices);assert(ownerVoices==1);
    w::EventBindings<1> queue;ownerVoices=1;
    const auto queued=queue.storage.store(w::activate(0x70000,0,0,0x7fffff,0));assert(queued);
    pool.voices[0].state=-0x10000;
    assert(queue.servicePending(pool,1).blocked&&pool.voices[0].state==-0x10000);
    assert(queue.bind(0,*queued,ownerVoices));
    const auto serviced=queue.servicePending(pool,1);assert(!serviced.blocked&&serviced.released==1&&ownerVoices==0);
    assert(queue.storage.entries[*queued].saved.at(0x1f7e)==0x20000);
    assert(!queue.storage.entries[*queued].saved.releasesEnvelopes());
    w::beginVisit(queue.storage.entries[*queued].saved,6);
    assert(queue.storage.entries[*queued].saved.releasesEnvelopes());
    const auto oldGeneration=queue.storage.entries[*queued].generation;
    assert(queue.storage.retireObserved(*queued,oldGeneration));assert(queue.storage.store(silent));
    pool.voices[0].state=-0x10000;
    assert(queue.servicePending(pool,1).blocked&&pool.voices[0].state==-0x10000);
    w::Storage<1> storage;const auto slot=storage.store(saved);assert(slot&&*slot==0);
    const auto generation=storage.entries[0].generation;assert(!storage.store(silent));
    assert(!storage.retireObserved(0,generation+1));assert(storage.retireObserved(0,generation));
    assert(storage.store(silent)&&!storage.retireObserved(0,generation));
}

#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
using namespace virion;
int main() {
    using namespace virion::ti2;
    assert(matrixDepthWord(-64)==-0x800000 && matrixDepthWord(0)==0 && matrixDepthWord(63)==0x7fffff);
    MatrixTarget target(100*65536);
    const auto retained=target.retained();
    assert(target.replaceSource(0,0x7fffff,matrixDepthWord(-64))==0);
    assert(target.retained()<0); // publication must not destroy negative history.
    assert(target.replaceSource(0x7fffff,0,matrixDepthWord(-64))==100*65536);
    assert(target.retained()==retained);
    target.restore(-1,0xffffff);
    assert(target.coordinate()==0 && target.retained()==-1);
    const auto tables=[] {EnvelopeTables t;t.hasSustainSlope=true;t.attack.fill(16384);t.decay.fill(8192);
        for(unsigned i=0;i<33;++i)t.sustain[i]=std::int32_t(std::int64_t(i)*i*0x7fffff/1024);return t;}();
    assert(channelVolumeWordAtControl(tables,0x7fffff));
    assert(!channelVolumeWordAtControl(tables,0x800000));
    assert(*channelVolumeWordAtControl(tables,0x7f0001)>=*channelVolumeWordAtControl(tables,0x7f0000));
    // A repeated notification republishes the retained rounded state even
    // when its cached source word is identical (ordinary snapshots do not).
    PatchVolumeMatrixTarget retainedTarget;
    std::array<PatchVolumeMatrixRoute,18> route{};
    route[0]={true,1234567,matrixDepthWord(7)};
    retainedTarget.update(100,route,true);
    const auto attached=*retainedTarget.coordinate();
    retainedTarget.update(100,route,true);
    assert(*retainedTarget.coordinate()==attached);
    retainedTarget.update(100,route,true,1);
    assert(*retainedTarget.coordinate()!=attached);
    auto engine=std::make_unique<Engine>();Patch p;
    p.tiModulation.enabled=true;p.ti2PatchVolumeControls=true;p.ti2PatchVolumeRaw=100;
    p.tiModulation.slots[0]={13,{{1,0,0}},{{-64,0,0}}};
    assert(engine->loadSingleProgram(p));assert(*engine->ti2PatchVolumeCoordinate()==100*65536);
    engine->midiControllerByte(14,127);
    assert(*engine->ti2PatchVolumeCoordinate()==0);
    assert(engine->tiMatrixControllerSlot(0)->word==0x7fffff);
    assert(engine->tiMatrixControllerSlot(0)->rawQ16==0x7f0000);
    const auto negative=engine->ti2PatchVolumeRetainedForAudit();assert(negative<0);
    assert(engine->setPatch(engine->patch()));assert(engine->ti2PatchVolumeRetainedForAudit()==negative);
    engine->midiControllerByte(14,0);assert(*engine->ti2PatchVolumeCoordinate()==100*65536);
    engine->midiControllerByte(14,127);assert(engine->assignTIMatrixSource(0,13));
    assert(*engine->ti2PatchVolumeCoordinate()==100*65536);
    assert(engine->tiMatrixControllerSlot(0)->rawQ16==0);
    engine->midiControllerByte(14,127);p=engine->patch();p.tiModulation.slots[0].amounts[0]=0;
    assert(engine->setPatch(p));assert(*engine->ti2PatchVolumeCoordinate()==100*65536);
    p.tiModulation.slots[0].amounts[0]=63;assert(engine->setPatch(p));
    assert(*engine->ti2PatchVolumeCoordinate()==0x7fffff);
    auto worker=engine->prepareVoiceBank(48000,false,false,false);assert(worker);
    assert(worker->syncIdleVoiceBankFrom(*engine));
    assert(worker->ti2PatchVolumeCoordinate()==engine->ti2PatchVolumeCoordinate());
    assert(worker->ti2PatchVolumeRetainedForAudit()==engine->ti2PatchVolumeRetainedForAudit());
    assert(worker->tiMatrixControllerSlot(0)->rawQ16==0x7f0000);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned value=0;value<128;++value)engine->midiControllerByte(14,value);
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    p.tiModulation.slots[0].source=21;assert(engine->setPatch(p));
    assert(!engine->ti2PatchVolumeCoordinate()); // unavailable original producer.
    assert(engine->loadSingleProgram(Patch{}));assert(!engine->ti2PatchVolumeCoordinate());
    assert(!engine->tiMatrixControllerSlot(0));
    std::cout<<"PASS: retained target recovery, exact receiver bounds, source/raw provenance, patch edits, worker copies and allocation-free controller updates\n";
}

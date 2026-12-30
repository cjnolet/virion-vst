#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <limits>
#include <vector>
int main() {
    auto engine=std::make_unique<virion::Engine>();
    engine->prepare(48000);
    virion::Patch patch;
    patch.tiModulation.enabled=true;patch.matrixMode=virion::MatrixMode::ti;
    for(auto& slot:patch.tiModulation.slots)slot.source=8;
    assert(engine->loadSingleProgram(patch));
    const auto check=[&](int word) {
        for(unsigned row=0;row<6;++row)assert(engine->tiMatrixControllerSlot(row)->word==word);
    };
    engine->midiControllerByte(8,126);check(0x7e0000);
    assert(engine->setPatch(patch));check(0x7e0000);
    assert(engine->loadSingleProgram(patch));check(0);
    engine->midiControllerByte(8,127);check(0x7fffff);
    for(unsigned cc:{121u,123u,120u}) {
        engine->noteOn(60,100);
        engine->midiControllerByte(cc,0);check(0x7fffff);
    }
    engine->panic();check(0x7fffff);
    auto worker=engine->prepareVoiceBank(48000,false,false,false);
    assert(worker && worker->syncIdleVoiceBankFrom(*engine));
    for(unsigned row=0;row<6;++row)assert(worker->tiMatrixControllerSlot(row)->word==0x7fffff);
    assert(engine->assignTIMatrixSource(2,8));
    assert(engine->tiMatrixControllerSlot(2)->word==0);
    assert(worker->tiMatrixControllerSlot(2)->word==0x7fffff);
    // Invalid program load is transactional for cache history.
    auto invalid=patch;invalid.ti2ControlSmoothMode=21;
    assert(!engine->loadSingleProgram(invalid));
    assert(engine->tiMatrixControllerSlot(0)->word==0x7fffff);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const bool loaded=engine->loadSingleProgram(patch);
    engine->midiControllerByte(8,126);
    engine->midiControllerByte(121,0);
    engine->midiControllerByte(123,0);
    engine->midiControllerByte(120,0);
    allocation_probe::trackAllocations=false;
    assert(loaded && allocation_probe::allocations==0);check(0x7e0000);
    // Raw sample-scheduled events keep MIDI bytes and ignore invalid values.
    float l[32]{},r[32]{};
    for(auto value:{126.,127.,-1.,128.,.5,std::numeric_limits<double>::quiet_NaN()}) {
        engine->midiControllerByte(8,64);
        virion::Event event{13,virion::EventType::midiController,8,value};
        assert(engine->renderEvents(l,r,32,&event,1));
        check(value==126.?0x7e0000:value==127.?0x7fffff:0x400000);
    }
    for(int controller:{-1,128}) {
        virion::Event event{0,virion::EventType::midiController,controller,127};
        assert(engine->renderEvents(l,r,32,&event,1));check(0x400000);
    }
    // CC123's raw byte controls whether existing note voices are released.
    patch.amplitude={0,0,1,.001};
    for(unsigned value=0;value<128;++value) {
        engine->panic();assert(engine->setPatch(patch));engine->noteOn(60,100);
        engine->render(l,r,32);assert(engine->activeVoices()>0);
        engine->midiControllerByte(123,value);
        for(unsigned i=0;i<16;++i)engine->render(l,r,32);
        if(value==0 || value==85)assert(engine->activeVoices()==0);
        else assert(engine->activeVoices()>0);
    }
    // All Sound Off preserves an existing postmix delay tail; native panic
    // remains a stronger host reset. This is native state-continuity evidence.
    engine->panic();patch.effects.delaySeconds=.1;patch.effects.delayMix=.5;
    assert(engine->setPatch(patch));
    for(unsigned i=0;i<375;++i)engine->render(l,r,32);
    engine->noteOn(60,100);for(unsigned i=0;i<75;++i)engine->render(l,r,32);
    engine->midiControllerByte(120,0);assert(engine->activeVoices()==0);
    double tail=0;
    for(unsigned i=0;i<300;++i){engine->render(l,r,32);for(float v:l)tail+=v*v;}
    assert(tail>1e-5);
    engine->panic();engine->render(l,r,32);for(float v:l)assert(v==0);
    std::cout<<"PASS: full/same Single reload versus snapshot, all six caches, channel modes, panic, idle copies and zero allocations\n";
}

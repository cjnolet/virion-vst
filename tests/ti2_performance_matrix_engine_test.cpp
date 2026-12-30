#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <vector>
using namespace virion;
static Patch fixture(unsigned source=8) {
    Patch p;p.oscillator1=p.oscillator2=Waveform::saw;p.oscillatorMix=0;
    p.gain=.03;p.amplitude={0,0,1,0};p.tiModulation.enabled=true;
    p.tiModulation.slots[0]={std::uint8_t(source),{{9,0,0}},{{63,0,0}}};
    return p;
}
static std::vector<float> audio(unsigned source,unsigned cc,unsigned value,unsigned block=32,bool selectAgain=false,bool depth=false) {
    auto p=fixture(source);
    if(depth) {
        p.tiModulation.slots[0].destinations[0]=83;
        p.tiModulation.slots[1]={33,{{9,0,0}},{{0,0,0}}};
    }
    auto e=std::make_unique<Engine>();assert(e->setPatch(p));
    e->midiControllerByte(cc,value);
    if(selectAgain)assert(e->assignTIMatrixSource(0,source));
    e->noteOn(60,100);std::vector<float> out(2048),right(2048);
    for(unsigned n=0;n<out.size();) {
        auto count=std::min(block,unsigned(out.size())-n);
        e->render(out.data()+n,right.data()+n,count);n+=count;
    }
    return out;
}
int main() {
    auto e=std::make_unique<Engine>();auto p=fixture();
    for(unsigned source=3;source<=18;++source) {
        for(unsigned row=0;row<6;++row)assert(e->assignTIMatrixSource(row,source));
        for(unsigned raw=0;raw<128;++raw) {
            e->midiControllerByte(ti2::performanceMatrixControllers[source-3],raw);
            for(unsigned row=0;row<6;++row)
                assert(e->tiMatrixControllerSlot(row)->word==std::int32_t(raw==127?0x7fffff:raw*65536));
        }
    }
    for(unsigned row=0;row<6;++row)p.tiModulation.slots[row].source=8;
    assert(e->setPatch(p));e->midiControllerByte(8,126);
    for(unsigned row=0;row<6;++row)assert(e->tiMatrixControllerSlot(row)->word==0x7e0000);
    assert(e->assignTIMatrixSource(1,8));
    assert(e->tiMatrixControllerSlot(1)->word==0);
    e->restoreNativeControllerByte(8,127);
    assert(e->tiMatrixControllerSlot(1)->word==0);
    assert(e->tiMatrixControllerSlot(0)->word==0x7e0000);
    assert(e->setPatch(e->patch()));assert(e->tiMatrixControllerSlot(0)->word==0x7e0000);
    e->midiControllerByte(8,127);
    for(unsigned row=0;row<6;++row)assert(e->tiMatrixControllerSlot(row)->word==0x7fffff);
    p=e->patch();p.tiModulation.slots[0].source=10;assert(e->setPatch(p));
    assert(e->tiMatrixControllerSlot(0)->word==0);
    e->midiControllerByte(8,4);assert(e->tiMatrixControllerSlot(0)->word==0);
    e->midiControllerByte(11,64);assert(e->tiMatrixControllerSlot(0)->word==0x400000);
    assert(e->assignTIMatrixSource(2,3));e->midiControllerByte(1,126);
    assert(e->tiMatrixControllerSlot(2)->word==0x7e0000);
    e->restoreNativeControllerByte(1,0);assert(e->tiMatrixControllerSlot(2)->word==0x7e0000);
    e->modWheel(0);assert(e->tiMatrixControllerSlot(2)->word==0);
    e->modWheel(.5);assert(e->tiMatrixControllerSlot(2)->word==0x3f8000);
    e->modWheel(1);assert(e->tiMatrixControllerSlot(2)->word==0x7fffff);
    e->midiControllerByte(1,128);assert(e->tiMatrixControllerSlot(2)->word==0x7fffff);
    assert(e->assignTIMatrixSource(3,24));assert(!e->tiMatrixControllerSlot(3));
    auto worker=e->prepareVoiceBank(48000,false,false,false);assert(worker);
    assert(worker->syncIdleVoiceBankFrom(*e));
    for(unsigned row:{0u,1u,2u,4u,5u}) {
        assert(worker->tiMatrixControllerSlot(row)->sourceId==e->tiMatrixControllerSlot(row)->sourceId);
        assert(worker->tiMatrixControllerSlot(row)->word==e->tiMatrixControllerSlot(row)->word);
    }
    e->midiControllerByte(11,1);assert(worker->tiMatrixControllerSlot(0)->word==0x400000);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned raw=0;raw<128;++raw) {
        e->midiControllerByte(8,raw);assert(e->assignTIMatrixSource(1,8));
        assert(worker->syncIdleVoiceBankFrom(*e));
    }
    float l[32]{},r[32]{};e->noteOn(60,100);e->render(l,r,32);
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    for(auto pair:{std::pair<unsigned,unsigned>{8,8},{10,11},{3,1}}) {
        const auto zero=audio(pair.first,pair.second,0);
        const auto positive=audio(pair.first,pair.second,127);
        double energy=0;for(auto x:positive)energy+=x*x;
        assert(energy>0);assert(positive!=zero);
        assert(audio(pair.first,pair.second,126)!=positive);
        assert(audio(pair.first,pair.second,127,37)==positive);
        assert(audio(pair.first,pair.second,127,32,true)==zero);
        assert(audio(pair.first,2,127)==zero);
        const auto depthZero=audio(pair.first,pair.second,0,32,false,true);
        assert(audio(pair.first,pair.second,127,32,false,true)!=depthZero);
        assert(audio(pair.first,pair.second,127,32,true,true)==depthZero);
    }
    std::cout<<"PASS: six live matrix caches, byte endpoints, CC1/8/11 audio positive/null, reselection, snapshot, idle worker, callback partition and zero allocations\n";
}

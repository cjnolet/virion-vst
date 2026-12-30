#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
using namespace virion;
namespace wb=ti2::engine_word_bus;
static ti2::FilterTables filters() {
    ti2::FilterTables t;for(auto& gain:t.gain)gain.fill(0x7fffff);
    t.hasParallelMix=true;
    for(unsigned i=0;i<9;++i)t.balanceCurve[i]=std::int32_t(-8388608+2097152*int(i));
    t.balanceCurve.back()=8388607;
    t.parallelProfile={1048576,2097152,0,2097152,-1048576,0};return t;
}
static Patch patch() {
    Patch p;p.oscillator1=p.oscillator2=Waveform::sine;p.oscillatorMix=0;
    p.amplitude={0,0,1,.1};p.filter1Mode=p.filter2Mode=FilterMode::lowpass12;
    p.filterRouting=FilterRouting::serial;p.filterBalance=0;
    p.ti2ClassicFilters=true;p.tiModulation.enabled=true;
    p.filterSaturation=0;return p;
}
static std::array<ti2::insert_bus::InsertVector,2> check(unsigned notes,bool paired,unsigned block,unsigned unison,unsigned frames=16) {
    const auto pan=ti2::voice_gain::PanCoefficients{{{4194304,0,0}},{{4194304,0,0}}};
    auto candidate=std::make_unique<Engine>();auto baseline=std::make_unique<Engine>();
    Engine::TI2WordBus::Rings initial{};
    assert(candidate->setTI2WordBus(pan,initial));
    for(auto* engine:{candidate.get(),baseline.get()}) {
        assert(engine->setTI2FilterTables(filters()) && engine->setPairedFilterProcessing(paired));
        assert(engine->setNeonVoiceBatching(paired)==(!paired || Engine::supportsNeonVoiceBatching()));
        auto p=patch();p.unison=UnisonCount(unison);
        assert(engine->setPatch(p));
        engine->prepare(48000);
        for(unsigned n=0;n<notes;++n)engine->noteOn(57+int(n)*7,100);
    }
    unsigned exponent=2;while((1u<<exponent)<frames)++exponent;
    wb::Visit visit;visit.context=*ti2::voice_vector::prepare(
        std::max(64u,frames),std::max(6u,exponent),exponent);
    visit.controls.amplitudeSource=0x400000;visit.controls.amplitudeVelocity=0x400000;
    visit.controls.fade=0x7fffff;visit.graphPointer=0xa92;
    visit.voiceLevel=0x7f0000;
    std::array<std::array<unsigned,2>,128> ids{};unsigned count=0;
    for(unsigned i=0;i<Engine::voiceCount;++i)for(unsigned lane=0;lane<unison;++lane)
        if(candidate->ti2WordVoiceGeneration(i,lane)) {
            ids[count++]={i,lane};assert(candidate->initializeTI2WordVoice(i,lane,{}));
            assert(candidate->armTI2WordVoiceVisit(i,lane,visit));
        }
    assert(count==notes*unison);
    // Worker construction copies ordinary engine state, but must not clone an
    // explicitly bound original graph's ring, collected source or visit owner.
    auto worker=std::make_unique<Engine>(*candidate);
    std::array<ti2::insert_bus::InsertVector,2> workerWords{};
    assert(!worker->takeTI2InsertWords(0,workerWords));
    assert(worker->ti2WordVoiceResult(ids[0][0],ids[0][1]).status==wb::Status::uninitialized);
    assert(candidate->ti2WordVoiceResult(ids[0][0],ids[0][1]).status==wb::Status::collecting);
    worker->panic(); // Explicit original setup is idle-only, including copied native state.
    assert(worker->setTI2WordBus(pan,initial));
    *worker=*candidate;
    assert(!worker->takeTI2InsertWords(0,workerWords));
    assert(candidate->ti2WordVoiceResult(ids[0][0],ids[0][1]).status==wb::Status::collecting);
    worker.reset();
    std::array<float,512> left{},right{},originalLeft{},originalRight{};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned frame=0;frame<frames;) {
        const auto n=std::min(block,frames-frame);
        candidate->render(left.data()+frame,right.data()+frame,n);
        baseline->render(originalLeft.data()+frame,originalRight.data()+frame,n);frame+=n;
    }
    allocation_probe::trackAllocations=false;
    assert(allocation_probe::allocations==0 && left==originalLeft && right==originalRight);
    std::array<ti2::insert_bus::Ring,2> expected{};
    for(unsigned n=0;n<count;++n) {
        const auto result=candidate->ti2WordVoiceResult(ids[n][0],ids[n][1]);
        if(result.status!=wb::Status::applied)std::cerr<<"word bus status="<<int(result.status)<<" collected="<<result.collected<<" notes="<<notes<<" unison="<<unison<<" paired="<<paired<<" block="<<block<<'\n';
        assert(result.status==wb::Status::applied && result.collected==frames);
        std::array<std::int32_t,512> source{};
        assert(candidate->copyTI2WordVoiceSource(ids[n][0],ids[n][1],source));
        std::array<std::int32_t,128> legacy{};legacy.fill(123);
        const auto savedLegacy=legacy;
        if(frames<=128) {
            assert(candidate->copyTI2WordVoiceSource(ids[n][0],ids[n][1],legacy));
            assert(std::equal(legacy.begin(),legacy.end(),source.begin()));
        } else {
            assert(!candidate->copyTI2WordVoiceSource(ids[n][0],ids[n][1],legacy));
            assert(legacy==savedLegacy);
        }
        assert(std::any_of(source.begin(),source.begin()+frames,[](auto x){return x!=0;}));
        auto dirty=visit.voiceDirty;ti2::voice_gain::History history;
        const auto oracle=ti2::voice_gain::processAndAccumulate(visit.controls,pan,history,
            source.data(),frames,visit.voiceLevel,visit.rampControl,visit.graphPointer,dirty,
            expected[0],expected[1],0,visit.context.gainShift);
        assert(oracle.status==ti2::voice_gain::VectorStatus::applied);
        assert(history.gain==result.history.gain && history.left==result.history.left &&
               history.right==result.history.right && dirty==result.voiceDirty);
    }
    std::array<ti2::insert_bus::InsertVector,2> actual{},wanted{};
    for(unsigned ch=0;ch<2;++ch)assert(ti2::insert_bus::takeInsertVector(expected[ch],0,wanted[ch])==ti2::insert_bus::Status::applied);
    assert(candidate->takeTI2InsertWords(0,actual) && actual==wanted);
    const auto output=actual;
    assert(std::any_of(actual[0].begin(),actual[0].end(),[](auto x){return x!=0;}));
    assert(candidate->takeTI2InsertWords(0,actual));
    for(const auto& channel:actual)for(auto x:channel)assert(x==0);
    float l=0,r=0;candidate->render(&l,&r,1);
    assert(candidate->ti2WordVoiceResult(ids[0][0],ids[0][1]).status==wb::Status::needsVisit);
    auto unsupported=patch();unsupported.unison=UnisonCount(unison);unsupported.filterBalance=.5;
    assert(candidate->setPatch(unsupported));
    assert(candidate->armTI2WordVoiceVisit(ids[0][0],ids[0][1],visit));
    candidate->render(left.data(),right.data(),16);
    assert(candidate->ti2WordVoiceResult(ids[0][0],ids[0][1]).status==wb::Status::unsupportedTopology);
    candidate->panic();assert(candidate->ti2WordVoiceResult(ids[0][0],ids[0][1]).status==wb::Status::uninitialized);
    return output;
}
int main() {
    for(unsigned notes:{1u,2u})for(unsigned unison:{1u,4u}) {
        const auto baseline=check(notes,false,1,unison);
        for(bool paired:{false,true})for(unsigned block:{1u,7u,16u})
            assert(check(notes,paired,block,unison)==baseline);
    }
    for(unsigned frames:{256u,512u}) {
        const auto baseline=check(1,false,1,1,frames);
        for(bool paired:{false,true})for(unsigned block:{7u,64u,512u})
            assert(check(1,paired,block,1,frames)==baseline);
    }
    const ti2::voice_gain::PanCoefficients pan{};Engine::TI2WordBus::Rings initial{};
    wb::Bus<1> bus(pan,initial);assert(bus.initialize(0,1,{}));
    wb::Visit v;v.context=*ti2::voice_vector::prepare(64,6,4);v.graphPointer=0x50201;
    assert(!bus.arm(0,1,v));v.graphPointer=0xa92;
    assert(bus.arm(0,1,v));bus.append(0,2,1,true);
    assert(bus.result(0).status==wb::Status::generationChanged);
    std::cout<<"PASS Engine literal filter endpoint -> original per-voice gain/ring; scalar/paired and block invariance; native audio unchanged; no render allocation\n";
}

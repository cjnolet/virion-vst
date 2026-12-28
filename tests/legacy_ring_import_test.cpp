#include "virion/virus_import.hpp"
#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>

namespace {
void check(bool condition,const char* message) {
    if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
virion::VirusSingle fixture(unsigned version) {
    virion::VirusSingle value;value.parameterCount=512;
    value.parameters[0]=static_cast<std::uint8_t>(version);
    value.parameters[36]=64;value.parameters[38]=93;value.parameters[50]=17;
    value.parameters[20]=value.parameters[25]=value.parameters[93]=64;
    value.parameters[220]=value.parameters[223]=value.parameters[224]=64;
    return value;
}
std::vector<float> ringRender(unsigned saturation,virion::FilterRouting route,bool resource,
                              bool ring,bool batched,unsigned block) {
    using namespace virion;
    auto engine=std::make_unique<Engine>();
    if(resource) {
        ti2::OscillatorTables sources;sources.hasMix=true;
        sources.mixProfile={0x600000,0x600000,-0x200000,0x600000,-0x600000,0x200000};
        for(unsigned i=0;i<65;++i)sources.exponential[i]=0x400000+int32_t((int64_t(0x3fffff)*i)/64);
        sources.density.back()=sources.spread.back()=0x7fffff;
        check(engine->setTI2OscillatorTables(sources),"synthetic mix source binds");
        check(engine->setTI2FilterTables(ti2::FilterTables{}),"routing marker binds without a recovered F1");
    }
    Patch patch;patch.oscillator1=patch.oscillator2=Waveform::sine;
    patch.oscillator2Semitones=7;patch.oscillatorMix=.5;
    patch.ti2OscillatorMix=true;patch.tiModulation.enabled=true;patch.ti2ClassicFilters=false;
    patch.filterRouting=route;patch.filterSaturation=saturation;
    patch.filter1Mode=patch.filter2Mode=FilterMode::lowpass12;
    patch.cutoffHz=patch.cutoff2Hz=20000;
    patch.oscillatorSectionGain=0;patch.ringModLevel=ring?1:0;
    patch.amplitude={0,0,1,0};patch.amplitudeVelocityAmount=0;patch.gain=.01;
    patch.unison=UnisonCount::four;
    if(Engine::supportsNeonVoiceBatching())check(engine->setNeonVoiceBatching(batched),"batch mode accepted");
    check(engine->setPatch(patch),"post-volume Ring fixture accepted");
    engine->prepare(48000);engine->noteOn(60,100);
    constexpr unsigned frames=2048;std::vector<float> audio(frames*2);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<frames;) {
        const unsigned count=std::min(block,frames-at);
        engine->render(audio.data()+at,audio.data()+frames+at,count);at+=count;
    }
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations,"Ring routing render does not allocate");
    return audio;
}
void routing() {
    using namespace virion;
    for(unsigned saturation=0;saturation<=14;++saturation)
        for(auto route:{FilterRouting::serial,FilterRouting::parallel,FilterRouting::split}) {
            const auto active=ringRender(saturation,route,true,true,false,256);
            const auto off=ringRender(saturation,route,true,false,false,256);
            double energy=0;for(unsigned i=0;i<active.size();++i){check(std::isfinite(active[i]),"finite Ring output");const double delta=double(active[i])-off[i];energy+=delta*delta;}
            const bool expected=route==FilterRouting::split?active==off:energy>1e-9;
            if(!expected)std::cerr<<"saturation="<<saturation<<" route="<<unsigned(route)<<" energy="<<energy<<'\n';
            check(expected,
                  "Ring bypasses zero section volume in Serial/Parallel and remains null in Split");
            check(active==ringRender(saturation,route,true,true,true,37),
                  "Ring routing agrees across scalar/batched kernels and callback partitions");
        }
    const auto missing=ringRender(7,FilterRouting::serial,false,true,false,256);
    for(float value:missing)check(value==0,"missing resources retain the volume-controlled fallback");
}
}
int main() {
    using namespace virion;
    routing();
    for(unsigned version:{9u,10u})for(unsigned route:{0u,1u,2u,3u})
        for(unsigned saturation:{0u,4u,7u,10u,13u})for(unsigned analog:{0u,1u,2u,3u,4u}) {
            auto original=fixture(version);
            original.parameters[53]=static_cast<std::uint8_t>(route);
            original.parameters[49]=static_cast<std::uint8_t>(saturation);
            original.parameters[160]=static_cast<std::uint8_t>(analog);
            const auto converted=importVirusSingle(original);
            check(converted.patch.ringModLevel==93./127,
                  "legacy Ring level is independent of filter routing, saturation and analog admission");
            check(converted.source.parameters==original.parameters,"legacy source remains lossless");
            if(saturation==7 && analog==0)
                check(!converted.patch.ti2ClassicFilters,"alias correction does not admit an unsupported filter backend");
        }
    for(unsigned version:{11u,12u}) {
        auto original=fixture(version);
        check(importVirusSingle(original).patch.ringModLevel==17./127,
              "modern explicit Ring control does not inherit obsolete legacy data");
        original.parameters[50]=0;
        check(importVirusSingle(original).patch.ringModLevel==0,
              "modern Ring Off stays off despite nonzero legacy storage");
    }
    std::cout<<"PASS: 200 legacy topology/selector/analog combinations, modern explicit values/Off and lossless sources\n";
}

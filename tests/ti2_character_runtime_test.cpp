#include "virion/ti2_character_runtime.hpp"
#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
namespace c=virion::ti2::character;
namespace {
void check(bool ok){if(!ok)std::abort();}
c::FixedCoefficientBank bank(unsigned rate) {
    c::FixedCoefficientBank b;b.sampleRate=rate;b.rateWord=1;
    for(unsigned i=0;i<b.selectors.size();++i) {
        const auto topology=*c::fixedTopology(b.selectors[i]);
        for(unsigned stage=0;stage<topology.sections;++stage) {
            auto& row=b.profiles[i].sections[stage];
            if(topology.chain[stage]==c::Section::firstOrder)row={2097152,524288,1048576,0,0};
            else row={topology.chain[stage]==c::Section::scaledBiquad?65536:2097152,32768,-16384,1048576,-524288};
        }
        b.profiles[i].gain=topology.postGain?4194304:0;
    }
    return b;
}
c::WordStereo input(unsigned i){return {{std::int32_t(i*7919u%1048576u)-524288,std::int32_t(i*1213u%524288u)-262144}};}
}
int main() {
    using Status=c::FixedRuntime::Status;
    c::FixedRuntime runtime;
    check(runtime.status()==Status::unsupportedRate && !runtime.process({{0,0}}));
    runtime.prepare(48000);check(runtime.status()==Status::missingResource);
    auto b=bank(48000);check(b.valid()&&runtime.setResource(b));
    check(runtime.status()==Status::unconstructed && !runtime.construct(3));
    check(runtime.setResource(bank(44100)));
    check(!runtime.resource(96000));
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned rate:{44100u,48000u})for(unsigned selector:c::FixedCoefficientBank::selectors) {
        runtime.prepare(rate);check(runtime.construct(selector));
        const auto* profile=runtime.resource(rate)->profile(selector);
        c::FixedGraph expected;check(expected.construct(selector,profile->sections,profile->gain));
        // Deliberately partition around vector edges; a copy at sample37
        // must preserve both sample history and original vector-edge history.
        unsigned frame=0;
        for(unsigned block:{1u,36u,28u,127u,3u,61u}) {
            auto fork=runtime;
            for(unsigned n=0;n<block;++n,++frame) {
                if(frame%64==0)check(expected.beginVector(64,6));
                const auto signal=input(frame);
                const auto result=runtime.process(signal);
                check(result==expected.step(signal) && result==fork.process(signal));
            }
        }
        check(frame==256 && !runtime.graph().active());
        check(!runtime.process({{8388608,0}}) && !runtime.graph().active());
        check(runtime.process(input(256)).has_value());
        check(!runtime.construct(selector));
        runtime.reset();check(runtime.status()==Status::unconstructed && runtime.construct(selector));
    }
    allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0);
    runtime.prepare(48000);check(runtime.construct(6));
    auto invalid=b;invalid.sampleRate=96000;
    check(!runtime.setResource(invalid) && runtime.status()==Status::ready);
    check(runtime.setResource(bank(44100)) && runtime.status()==Status::ready);
    check(runtime.setResource(b) && runtime.status()==Status::unconstructed);
    runtime.prepare(96000);check(runtime.status()==Status::unsupportedRate);
    runtime.clearResources();runtime.prepare(44100);check(runtime.status()==Status::missingResource);
    using Admission=virion::Effects::TI2FixedCharacterStatus;
    auto effects=std::make_unique<virion::Effects>();effects->prepare(48000);
    virion::EffectsSettings settings;settings.characterEnabled=true;settings.characterType=6;
    effects->setSettings(settings,120,true,true);
    check(effects->ti2FixedCharacterStatus()==Admission::missingResource);
    check(effects->setTI2FixedCharacterResource(b));
    check(effects->ti2FixedCharacterStatus()==Admission::unqualifiedBoundary);
    effects->prepare(96000);effects->setSettings(settings,120,true,true);
    check(effects->ti2FixedCharacterStatus()==Admission::unsupportedRate);
    settings.characterType=0;effects->setSettings(settings,120,true,true);
    check(effects->ti2FixedCharacterStatus()==Admission::notSelected);
    std::cout<<"PASS: fixed Character owned resources, original64 vectors, partition/copy continuation, guarded explicit construction and zero allocations\n";
}

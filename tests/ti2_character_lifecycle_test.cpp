#include "virion/ti2_character_lifecycle.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
namespace c=virion::ti2::character;
void check(bool ok){if(!ok)std::abort();}
c::FixedCoefficientBank bank(unsigned rate) {
    c::FixedCoefficientBank b;b.sampleRate=rate;b.rateWord=1;
    for(unsigned i=0;i<b.selectors.size();++i){
        const auto topology=*c::fixedTopology(b.selectors[i]);
        for(unsigned s=0;s<topology.sections;++s){
            auto& row=b.profiles[i].sections[s];
            row=topology.chain[s]==c::Section::firstOrder?std::array<std::int32_t,5>{2097152,524288,1048576,0,0}:
                std::array<std::int32_t,5>{topology.chain[s]==c::Section::scaledBiquad?65536:2097152,32768,-16384,1048576,-524288};
        }
        b.profiles[i].gain=topology.postGain?4194304:0;
    }return b;
}
c::WordStereo input(unsigned i){return {{std::int32_t(i*7919u%1048576u)-524288,std::int32_t(i*1213u%524288u)-262144}};}
int main(){
    using P=c::FixedLifecycle::Pending;
    c::FixedLifecycle life;c::FixedRuntime retired;
    check(life.pending()==P::none&&!life.process({{0,0}}));
    life.receiveSelector(6);check(life.pending()==P::unsupportedRate);
    life.prepare(48000);check(life.pending()==P::missingResource);
    check(life.setResource(bank(48000))&&life.setResource(bank(44100)));
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned rate:{44100u,48000u})for(unsigned selector:c::FixedCoefficientBank::selectors){
        life.prepare(rate);life.receiveProgram(selector);
        check(life.reason()==c::FixedLifecycle::Reason::programReceived&&life.constructPending());
        check(life.activatePending(retired)&&life.pending()==P::none);
        for(unsigned n=0;n<64;++n)check(life.process(input(n)).has_value());
        auto continuation=life.active();
        // Every explicit same-selector receipt requires fresh construction;
        // ordinary processing/settings polling supplies no receipt implicitly.
        life.receiveSelector(selector);check(life.pending()==P::needsConstruction);
        check(life.constructPending()&&life.pending()==P::constructed);
        check(life.process(input(64))==continuation.process(input(64)));
        check(!life.activatePending(retired));
        for(unsigned n=65;n<128;++n)check(life.process(input(n))==continuation.process(input(n)));
        check(life.activatePending(retired));
        c::FixedRuntime fresh;fresh.prepare(rate);check(fresh.setResource(bank(rate))&&fresh.construct(selector));
        for(unsigned n=128;n<256;++n){
            check(life.process(input(n))==fresh.process(input(n)));
            check(retired.process(input(n))==continuation.process(input(n)));
        }
        // Unsupported algorithms have no identity or stale-profile fallback.
        for(unsigned unsupported:{0u,3u,7u,8u,127u}){
            life.receiveSelector(unsupported);check(life.pending()==P::unsupportedSelector);
            check(!life.constructPending()&&!life.activatePending(retired));
        }
        life.receiveProgram(selector);check(life.constructPending()&&life.activatePending(retired));
        check(life.setResource(bank(rate==44100?48000:44100)));
        check(life.active().status()==c::FixedRuntime::Status::ready);
        auto invalid=bank(rate);invalid.rateWord=0;
        check(!life.setResource(invalid)&&life.active().status()==c::FixedRuntime::Status::ready);
        check(life.setResource(bank(rate))&&life.active().status()==c::FixedRuntime::Status::unconstructed);
        life.receiveProgram(selector);check(life.constructPending());
        life.reset();check(life.pending()==P::needsConstruction);
    }
    allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0);
    life.clearResources();check(life.pending()==P::missingResource);
    std::cout<<"PASS Character received-event reconstruction, fresh/retired continuation, vector activation, resource/rate guards and zero allocations\n";
}

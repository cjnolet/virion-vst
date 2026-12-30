#include "virion/ti2_shared_noise_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace noise=virion::ti2::shared_noise;
int main() {
    noise::Owner owner;noise::Buffer input{};input.fill(123);const auto initial=input;
    assert(!owner.feedbackVector(64,false,input)&&input==initial&&!owner.lfoContext());
    assert(!owner.mixWhite(64,0,input)&&!owner.advancePhase()&&!owner.clearFirst64());
    noise::Buffer seed{};for(unsigned i=0;i<512;++i)seed[i]=int(i)*7919-1000000;
    seed[0]=8388607;seed[1]=1;
    assert(owner.initialize(seed,7)&&owner.advancePhase());
    assert(owner.cells()[0]==-8388608&&owner.output46AC3()==-8388608);
    const auto before=owner.cells();assert(owner.clearFirst64());
    for(unsigned i=0;i<512;++i)assert(owner.cells()[i]==(i<64?0:before[i]));
    assert(owner.output46AC3()==-8388608);
    assert(owner.initialize(seed,7));
    const auto saved=owner.cells();
    assert(owner.mixWhite(512,0,input)&&input==initial&&owner.cells()==saved);
    input[511]=8388608;const auto bad=input;
    assert(!owner.mixWhite(512,1,input)&&input==bad&&owner.cells()==saved);
    assert(!owner.feedbackVector(513,false,input)&&input==bad&&owner.cells()==saved);
    assert(!owner.mixWhite(512,8388608,input)&&input==bad&&owner.cells()==saved);
    assert(owner.lfoContext()&&owner.lfoContext()->noise4C000==owner.cells()[0]);
    virion::ti2::phase_history::Cache cache;
    virion::ti2::phase_history::PhaseWords phase;
    auto expectedPhase=phase;auto expectedCache=cache;
    virion::ti2::phase_history::RandomState random(owner.cells()[0],owner.cells()[1],owner.output46AC3());
    assert(expectedCache.admit(123,expectedPhase,random).applied);
    assert(owner.admitPhase(cache,123,phase));
    assert(phase.xPhysical1A==expectedPhase.xPhysical1A&&phase.yPhysical20==expectedPhase.yPhysical20&&
           phase.xExpanded5==expectedPhase.xExpanded5&&owner.cells()[0]==random.current4C000&&
           owner.output46AC3()==random.output46AC3&&cache.serial==expectedCache.serial);
    assert(cache.release(123,phase).applied);
    const auto hitNoise=owner.cells();const auto hitOutput=owner.output46AC3();
    assert(owner.admitPhase(cache,123,phase)&&owner.cells()==hitNoise&&owner.output46AC3()==hitOutput);
    input=initial;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<1024;++i) {
        assert(owner.advancePhase());
        assert(owner.feedbackVector(64u<<(i%4),bool(i&1),input));
        assert(owner.mixWhite(64u<<(i%4),4194304,input));
    }
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    std::cout<<"PASS shared noise ownership, phase wrap, exact64-cell clear, zero-amount null, rollback and zero allocations\n";
}

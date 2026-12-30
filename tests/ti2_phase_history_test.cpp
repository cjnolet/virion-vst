#include "virion/ti2_phase_history.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace p=virion::ti2::phase_history;
static bool same(const p::PhaseWords& a,const p::PhaseWords& b) {
    return a.xPhysical1A==b.xPhysical1A&&a.yPhysical20==b.yPhysical20&&a.xExpanded5==b.xExpanded5;
}
int main() {
    p::Cache cache; p::RandomState random{0x7fffff,2,-7};p::PhaseWords phase{9,8,7};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    auto result=cache.admit(0x70000,phase,random);
    assert(result.applied&&!result.record&&cache.serial==2);
    assert(same(phase,{-8388607,-8388605,-8388603})&&random.current4C000==-8388603);
    result=cache.release(0x70000,phase);assert(result.applied&&result.record==0&&cache.serial==1);
    // A negative/zero cached timestamp never supplies a phase on admission.
    cache.records[1]={4,0x70000,{1,2,3}};cache.records[2]={4,0x70000,{4,5,6}};
    const auto before=random;result=cache.admit(0x70000,phase,random);
    assert(result.applied&&result.record==1&&same(phase,{1,2,3}));
    assert(cache.records[1].timestamp==0&&cache.records[2].timestamp==4);
    assert(random.current4C000==before.current4C000&&random.output46AC3==before.output46AC3);
    cache.serial=0x7fffff;result=cache.admit(0x70000,phase,random);
    assert(result.applied&&result.record==2&&cache.serial==0x7fffff);
    cache.serial=-0x800000;result=cache.release(0x70000,phase);
    assert(result.applied&&cache.serial==-0x800000);
    for(auto& record:cache.records)record.timestamp=0x7f0000;
    const auto oldSerial=cache.serial;assert(!cache.release(0x70000,phase).applied&&cache.serial==oldSerial);
    p::Record external;result=cache.release(0x70000,phase,&external);
    assert(result.applied&&!result.record&&external.timestamp==cache.serial&&same(external.phase,phase));
    cache.reset();assert(cache.serial==0);
    for(const auto& record:cache.records)assert(record.timestamp==0&&record.part==0&&same(record.phase,{}));
    random.current4C000=0x800000;phase={6,7,8};
    assert(!cache.admit(0x70000,phase,random).applied&&cache.serial==0&&same(phase,{6,7,8}));
    assert(!random.advance());cache.records[3]={2,0x70000,{3,2,1}};
    // A cache hit never touches or requires the unused random source.
    result=cache.admit(0x70000,phase,random);assert(result.record==3&&same(phase,{3,2,1}));
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    std::cout<<"PASS original phase-cache lifecycle, strict tie order, saturation, external destination, explicit random ownership and allocation-free calls\n";
}

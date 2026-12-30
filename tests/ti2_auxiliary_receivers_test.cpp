#include "virion/ti2_auxiliary_receivers.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace a=virion::ti2::auxiliary_receivers;
int main(){
    const auto missing=[](a::Space,unsigned)->std::optional<a::Word>{return {};};
    a::Journal journal;assert(journal.stage(0x70000,7));
    const a::Input lookup{0x50982,0xc40,0xc40,0x47b51,0,0};
    assert(a::process(lookup,missing,journal)==a::Status::missingWord&&journal.size()==1);
    auto curve=lookup;curve.callback=0x4fc94;
    assert(a::process(curve,missing,journal)==a::Status::missingWord&&journal.size()==1);
    auto modern=lookup;modern.callback=0x56ca5;
    assert(a::process(modern,missing,journal)==a::Status::missingWord&&journal.size()==1);
    auto store=lookup;store.callback=0x50998;store.accumulator=1;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto result=a::process(store,missing,journal);
    allocation_probe::trackAllocations=false;
    assert(!allocation_probe::allocations&&result==a::Status::applied&&journal.size()==2);
    assert(journal.latest(0xc78)==9*65536);
    auto copied=journal;assert(copied.stage(0xc78,3)&&journal.latest(0xc78)==9*65536);
    auto invalid=store;invalid.part=0xbffff;
    assert(a::process(invalid,missing,journal)==a::Status::invalidInput&&journal.size()==2);
    invalid=store;invalid.callback=0x101;
    assert(a::process(invalid,missing,journal)==a::Status::unsupportedCallback&&journal.size()==2);
    while(journal.size()<journal.capacity())assert(journal.stage(0x70000,7));
    assert(a::process(store,missing,journal)==a::Status::capacity&&journal.size()==journal.capacity());
    std::cout<<"PASS bare callback sparse reads, actual initializer writes, late rejection/capacity rollback, journal copies and zero allocations\n";
}

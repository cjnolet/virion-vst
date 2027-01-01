#include "virion/ti2_canonical_timers.hpp"
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>

namespace timers=virion::ti2::canonical_timers;

namespace {
bool same(const timers::Snapshot& a,const timers::Snapshot& b){
    if(a.observed!=b.observed||a.lastUpdate!=b.lastUpdate||a.nextService!=b.nextService||
       a.interval!=b.interval)return false;
    for(unsigned i=0;i<a.timers.size();++i){
        const auto& left=a.timers[i];
        const auto& right=b.timers[i];
        if(left.control!=right.control||left.load!=right.load||
           left.compare!=right.compare||left.count!=right.count)return false;
    }
    return true;
}
}

int main(){
    using timers::Status;
    timers::Owner timer;
    const unsigned control0=0xffff8f;
    assert(!timer.read(control0)&&timer.service(0).status==Status::unprepared);
    assert(timer.prepareCold(2)==Status::applied);
    assert(timer.write(0xffff83,1,0)==Status::unknownRegister);
    assert(timer.write(control0,0x1277,0)==Status::unsupportedMode);
    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<3;++i){
        const auto control=control0-4*i;
        assert(timer.write(control-1,0xfffff0,0)==Status::applied);
        assert(timer.write(control-2,0xfffff2,0)==Status::applied);
        assert(timer.write(control,0x1277,0)==Status::applied);
        assert(timer.read(control-3)==0xfffff0u);
    }
    const auto early=timer.service(1);
    assert(early&&!early.updated&&early.delayInstructions==1);
    const auto odd=timer.service(3);
    assert(odd&&odd.updated&&odd.eventCount==0&&odd.delayInstructions==1);
    assert(timer.snapshot().lastUpdate==2&&timer.read(control0-3)==0xfffff1u);
    const auto saved=timer.snapshot();
    assert(timer.service(4,2).status==Status::capacity&&same(timer.snapshot(),saved));
    assert(timer.write(control0,0x9277,4)==Status::unsupportedMode&&same(timer.snapshot(),saved));
    assert(timer.write(control0-1,0,4)==Status::unsupportedMode&&same(timer.snapshot(),saved));
    assert(timer.service(2).status==Status::invalidInput&&same(timer.snapshot(),saved));
    assert(timer.service(std::numeric_limits<std::uint64_t>::max()).status==Status::overflow&&same(timer.snapshot(),saved));

    timers::Owner resumed;
    assert(resumed.prepareActual(saved)==Status::applied);
    const auto compare=timer.service(4,3);
    const auto replay=resumed.service(4,3);
    assert(compare&&compare.vectors==replay.vectors&&same(timer.snapshot(),resumed.snapshot()));
    assert(compare.eventCount==3&&compare.vectors[0]==0x54&&compare.vectors[1]==0x58&&compare.vectors[2]==0x5c);
    assert(timer.read(control0)==0x200277u&&timer.read(control0-3)==0xfffff2u);
    const auto overflow=timer.service(32,3);
    assert(overflow&&overflow.delayInstructions==0&&overflow.eventCount==3);
    assert(overflow.vectors[0]==0x56&&overflow.vectors[1]==0x5a&&overflow.vectors[2]==0x5e);
    assert(timer.read(control0-3)==0u);
    assert(timer.service(34).eventCount==0&&timer.read(control0-3)==0xfffff0u);
    assert(timer.write(control0,0x201277,37)==Status::applied&&timer.read(control0)==0x0277u);
    assert(timer.write(control0-2,0,36)==Status::invalidInput);
    assert(timer.service(37).eventCount==0);
    allocation_probe::trackAllocations=false;
    assert(allocation_probe::allocations==0);
    std::cout<<"PASS TI2 PWM timers, compare/overflow order, pause/resume, rejected writes and zero allocations\n";
}

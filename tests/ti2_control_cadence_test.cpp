#include "virion/ti2_control_cadence.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>

namespace s=virion::ti2_control_smooth;
namespace {
void check(bool value,const char* text){if(!value){std::cerr<<"FAIL: "<<text<<'\n';std::exit(1);}}
bool same(const s::Controller& a,const s::Controller& b) {
    for(unsigned i=0;i<16;++i){const auto& x=a.records()[i];const auto& y=b.records()[i];
        if(x.active!=y.active || x.sequence!=y.sequence || x.owner!=y.owner ||
           x.receiver!=y.receiver || x.current!=y.current || x.target!=y.target ||
           x.increment!=y.increment)return false;}
    return a.modeWord()==b.modeWord()&&a.countdown()==b.countdown();
}
}
int main(){
    for(unsigned total=2;total<=10;++total)for(unsigned span=2;span<=10;++span){
        const auto p=s::partBlockLayout(1u<<total,total,span);check(bool(p),"valid original graph coordinates");
        const auto exponent=std::min(total,span);
        check(p->spanExponent==exponent && p->controlShift==exponent-2 &&
              p->spanFrames==(1u<<exponent) && p->spanMask+1==p->spanFrames &&
              p->halfSpan*2==p->spanFrames &&
              (p->extraSpans+1)*p->spanFrames==(1u<<total) &&
              p->totalMask+1==(1u<<total),"original layout words");
    }
    check(!s::partBlockLayout(63,6,4)&&!s::partBlockLayout(64,6,1)&&
          !s::partBlockLayout(2048,11,6),"invalid layouts are unavailable");
    const auto global=s::globalBlockLayout(64,6);check(global&&global->controlShift==4&&
        global->extraSpans==0,"observed64frame global graph uses explicit shift4");
    s::Controller primary;primary.setMode(1);
    for(unsigned i=0;i<8;++i){primary.receive(0x12001+2*i,0x200000,true);
        primary.receive(0x12001+2*i,0x600000,true);}
    unsigned calls=0;const auto apply=[&](unsigned,std::int32_t){++calls;};
    const auto primaryWork=s::primaryService(primary,*global,apply);
    check(primaryWork&&*primaryWork,"primary marker follows emitted callbacks");
    const auto frozen=primary;
    const auto part=*s::partBlockLayout(64,6,2);
    s::ReplayBank a,b;check(a.begin(primary,0x10000,part,true)&&
        b.begin(primary,0x10000,part,true),"independent replay copies prepare");
    check(a.working()&&same(*a.working(),primary),"complete primary state copied");
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<15;++i)check(a.next(0,apply)==s::ReplayStep::serviced,"secondary span advances only its copy");
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations,"original replay has no processing allocation");
    check(same(primary,frozen)&&same(*b.working(),frozen)&&!same(*a.working(),frozen),
        "secondary replay never advances primary or another bank");
    check(a.next(0,apply)==s::ReplayStep::unavailable,"span exhaustion is explicit");
    s::ReplayBank gated;check(gated.begin(primary,0x10000,part,true)&&
        gated.begin(primary,0x10000,part,false),"marker gate setup");
    check(gated.next(0,apply)==s::ReplayStep::suppressed&&same(*gated.working(),frozen),"absent primary work suppresses replay");
    check(gated.begin(primary,0x10000,part,true),"service gate setup");
    check(gated.next(127,apply)==s::ReplayStep::suppressed&&same(*gated.working(),frozen),"original signed service-word upper bound");
    check(gated.next(-1,apply)==s::ReplayStep::serviced,"signed negative service word is admitted by original comparison");
    check(!gated.begin(primary,0x10001,part,true),"mismatched Single owner rejected");
    auto corrupt=part;++corrupt.controlShift;check(!gated.begin(primary,0x10000,corrupt,true),"inconsistent graph unavailable");
    check(!s::primaryService(primary,corrupt,apply),"partitioned graph cannot become primary service");
    gated.clear();check(!gated.working()&&gated.next(0,apply)==s::ReplayStep::unavailable,"clear retires working bank");
    check(gated.begin(primary,0x10000,part,false)&&!gated.working()&&
        gated.next(0,apply)==s::ReplayStep::suppressed,"zero marker never copies an uninitialized bank");
    s::Controller retired;retired.setMode(1);retired.receive(0x12001,0x200000,true);
    const auto retiredWork=s::primaryService(retired,*global,apply);
    check(retiredWork&&*retiredWork&&!retired.records()[0].active,"retiring callback still sets original work marker");
    const auto noWork=s::primaryService(retired,*global,apply);check(noWork&&!*noWork,"no callbacks clear original work marker");
    s::Controller music;music.setMode(4);music.receive(0x12001,0x200000,true);music.receive(0x12001,0x600000,true);
    calls=0;check(s::musicalService(music,{1,-1,1},apply)&&music.countdown()==3&&!calls,
        "cancelled signed clock event initializes countdown without reset or flush");
    check(s::musicalService(music,{0,1,0},apply)&&!music.countdown()&&calls==1,
        "admitted primary reset flushes pending target");
    check(!s::musicalService(music,{0x800000,0,0},apply)&&!music.countdown()&&calls==1,
        "invalid raw clock words cannot mutate musical history");
    std::cout<<"PASS:81 graph layouts, global/secondary ownership, span exhaustion, original gates and zero allocations\n";
}

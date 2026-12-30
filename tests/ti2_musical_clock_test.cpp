#include "virion/ti2_musical_clock.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
namespace s=virion::ti2_control_smooth;
namespace {
void check(bool condition,const char* text){if(!condition){std::cerr<<"FAIL: "<<text<<'\n';std::exit(1);}}
bool equal(const s::MusicalProducerState& a,const s::MusicalProducerState& b){return a.pulseHistory==b.pulseHistory&&a.secondaryPhase==b.secondaryPhase&&a.secondaryReset==b.secondaryReset&&a.subdivision==b.subdivision&&a.primaryReset==b.primaryReset;}
}
int main(){
 s::MusicalPhaseState phase;phase.nominalRate=100;
 check(s::advanceMusicalPhase(phase)&&phase.tracked==100&&phase.target==100&&phase.rateWord==100,"unlocked phase follows nominal raw words");
 check(s::advanceMusicalPhase(phase)&&phase.tracked==200&&phase.target==200,"phase retained across services");
 phase.tracked=phase.target=(std::int64_t{1}<<47)-1;
 check(s::advanceMusicalPhase(phase)&&phase.tracked==0&&phase.target==0,"original signed48 extension reset");
 phase.tracked=std::int64_t{1}<<47;const auto frozen=phase;
 check(!s::advanceMusicalPhase(phase)&&phase.tracked==frozen.tracked&&phase.target==frozen.target,"invalid phase is atomic");
 s::MusicalProducerState producer{45,99,-1,23,7};
 s::resetMusicalSecondary(producer);
 check(producer.secondaryPhase==0&&producer.secondaryReset==-65536&&producer.subdivision==23&&producer.pulseHistory==45&&producer.primaryReset==7,"secondary reset preserves unrelated history");
 check(s::latchMusicalPrimary(producer,-1)&&producer.primaryReset==1,"primary counter magnitude");
 check(s::latchMusicalPrimary(producer,-0x800000)&&producer.primaryReset==0x7fffff,"negative fullscale primary latch saturates");
 check(s::latchMusicalPrimary(producer,1)&&producer.primaryReset==0,"positive counter does not latch");
 producer.primaryReset=7;s::clearMusicalPrimary(producer);
 check(producer.primaryReset==0&&producer.pulseHistory==45&&producer.subdivision==23,"service clear touches only primary reset");
 check(s::nextMusicalScale(0,1536,64)==16&&s::nextMusicalScale(1023,1536,64)==1023&&s::nextMusicalScale(1023,1536,1024)==1007,"scale slews16 toward capped graph difference");
 check(s::nextMusicalScale(0,192,1024)==-16,"negative scale target is retained");
 check(s::singleTempoCoordinate(64<<16,100,300)==200&&s::singleTempoCoordinate(127<<16,100,356)==354,"Q16 tempo interpolation preserves authored raw range");
 check(!s::singleTempoCoordinate(128<<16,100,300)&&!s::internalMusicalRate(0x800000,1,1),"invalid tempo/resource coordinates rejected");
 check(s::internalMusicalRate(100,65536,0x400000)==100,"original rate scaling and unity ratio");
 const auto copy=producer;s::MusicalProducerInput bad;bad.phaseLow=0x1000000;
 check(!s::produceMusicalClock(producer,bad)&&equal(producer,copy),"invalid producer input leaves history unchanged");
 phase={0,0,100,0};const auto savedPhase=phase;
 check(!s::advanceAndProduceMusicalClock(phase,producer,0x800000,1,0)&&phase.tracked==savedPhase.tracked&&equal(producer,copy),"composed invalid call is atomic");
 s::MusicalPhaseState p1,p2;p1.nominalRate=p2.nominalRate=100000;
 s::MusicalProducerState c1,c2;unsigned pulses=0;
 allocation_probe::trackAllocations=true;const auto before=allocation_probe::allocations;
 for(unsigned tick=0;tick<100000;++tick){
  const auto a=s::advanceAndProduceMusicalClock(p1,c1,1023,1,0);
  const auto b=s::advanceAndProduceMusicalClock(p2,c2,1023,1,0);
  check(a&&b&&a->pulse==b->pulse&&equal(c1,c2)&&p1.tracked==p2.tracked,"independent copied state sequence");
  pulses+=a->pulse!=0;
 }
 check(allocation_probe::allocations==before,"clock services allocate nothing");
 check(pulses>0,"raw internal sequence produces pulses");
 std::cout<<"PASS: phase, tempo, resets, scale, atomicity and100000 allocation-free composed services\n";
}

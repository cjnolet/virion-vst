#include "virion/ti2_graph_clock.hpp"
#include <cassert>
#include <iostream>
#include <utility>
namespace s=virion::ti2_control_smooth;
int main(){
 for(const auto load:{1,0x120000,0x120001,0x1d0000,0x1d0001,0x280000,0x280001,0x400000}){
  s::GraphClockState g;
  assert(s::graphClockLoad(g,load,1,0));
  const auto exponent=load<=0x120000?6:load<=0x1d0000?7:load<=0x280000?8:9;
  assert(g.exponent==exponent && g.span==(1<<exponent));
 }
 // P54B1E MACR rounds exact halves to even, in either direction.
 for(const auto sample:{std::pair<int,int>{0x104000,202},{0x10c000,224}}){
  s::GraphClockState tie;assert(s::graphClockLoad(tie,sample.first,1,0));
  assert(tie.target==sample.second);
 }
 s::GraphClockState zero;zero.cooldown=3;zero.requested=2;
 assert(s::graphClockLoad(zero,0,1,0));
 assert(zero.span==64 && zero.previousOwners==0 && zero.target==1536);
 s::GraphMusicalClock clock;clock.graph.previousOwners=1;
 assert(s::graphClockLoad(clock.graph,0x300000,1,0));
 assert(clock.graph.span==64 && clock.graph.cooldown==-65536);
 clock.graph.target=192;clock.scale=128;
 const auto words=s::serviceGraphMusicalClock(clock,1,0,0,
    [](auto& next,auto){assert(next.scale==128);assert(next.graph.span==64);return true;});
 assert(words && clock.graph.span==128 && clock.graph.cooldown==1);
 assert(s::finishGraphClockService(clock.graph,1));
 assert(clock.graph.cooldown==0 && clock.graph.span==128);
 // A completed positive cooldown blocked by busy does not reschedule itself.
 assert(s::finishGraphClockService(clock.graph,0));assert(clock.graph.span==128);
 const auto before=clock.phase.tracked;
 assert(!s::serviceGraphMusicalClock(clock,1,0,0,[](auto&,auto){return false;}));
 assert(clock.phase.tracked==before);
 assert(!s::graphClockLoad(clock.graph,-1,1,0));
 std::cout<<"graph clock native checks passed\n";
}

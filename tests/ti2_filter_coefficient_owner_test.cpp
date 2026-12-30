#include "virion/ti2_filter_coefficient_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::filter_owner;
namespace r=virion::ti2::filter_routing;
int main() {
 f::InitialState initial;initial.expandedX11.fill(123);
 f::Initialization note;note.triggerX49238=0x10000;
 assert(f::initialize(initial,note));
 assert(initial.expandedX11[0]==0x7f0000&&initial.expandedX11[2]==0x7f0000);
 for(unsigned i=4;i<14;++i)assert(initial.expandedX11[i]==0);
 initial.expandedX11.fill(123);note.triggerX49238=-1;
 assert(f::initialize(initial,note));for(unsigned i=4;i<14;++i)assert(initial.expandedX11[i]==123);
 const auto saved=initial.expandedX11;note.ownerY19=8388608;
 assert(!f::initialize(initial,note)&&initial.expandedX11==saved);
 virion::ti2::FilterTables tables;for(auto& row:tables.gain)row.fill(0x7fffff);
 for(unsigned i=0;i<32;++i)tables.frequency[i]=int(i)*65536;
 f::Profiles profiles;
 for(auto& p:profiles.rows){p.x={4194304,4194304,0};p.y={4194304,2097152,-2097152};}
 f::Inputs in;in.partX14=in.partX15=0x400000;in.partX26=0x7fffff;
 in.ownerY1F=in.ownerY21=0x46af4;in.ownerY20=0xb3a;
 in.partX1F=in.partX21=0xa58;in.partX20=0xa92;in.partX22=0xaf1;
 auto a=f::produce(tables,profiles,in,false);assert(a.status==f::Status::applied&&a.output.cutoff==4096);
 in.partX20=0xac5;in.partX1F=0xa7f;in.ownerY1F=0x46b0f;
 a=f::produce(tables,profiles,in,false);assert(a.status==f::Status::applied&&a.output.gain==0x80000&&a.output.stageGain>0);
 in.partX1F=0x4ffd2;assert(f::produce(tables,profiles,in,false).status==f::Status::unsupportedGenerator);
 in.partX1F=0xa58;in.partX20=0xa92;in.ownerY1F=0x46af4;
 in.ownerY21=123;assert(f::produce(tables,profiles,in,true,&a.output).status==f::Status::unsupportedGainTable);in.ownerY21=0x46af4;
 in.ownerY20=123;assert(f::produce(tables,profiles,in,true,&a.output).status==f::Status::unsupportedProfile);in.ownerY20=0xb3a;
 assert(f::produce(tables,profiles,in,true).status==f::Status::invalidInput);
 // Production composition consumes exact generated words and preserves each
 // original callback's independent persistent physical histories. These are
 // authored native controls, not an original full-voice/audio fixture.
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 unsigned changed=0;
 for(unsigned route=0;route<4;++route) {
  in.partX20=std::array<unsigned,4>{{0xa92,0xac5,0xa91,0x50201}}[route];
  in.partX22=std::array<unsigned,4>{{0xaf1,0xaf1,0xb2b,0x5021d}}[route];
  in.ownerY20=0xb3a+3*(route<2?0:route-1);
  r::FirstState firstHistory;r::State secondHistory;
  for(unsigned visit=0;visit<16;++visit) {
   in.partX1E=(visit&1)?-0x400000:0x400000;
   const auto first=f::produce(tables,profiles,in,false);assert(first.status==f::Status::applied);
   const auto second=f::produce(tables,profiles,in,true,&first.output);assert(second.status==f::Status::applied);
   std::array<int,4> x{{30000,-10000,50000,-70000}},y{{-40000,20000,80000,-90000}};const auto before=x;
   assert(r::processFirst(r::Route(route),first.output.coefficients,first.output.stageGain,firstHistory,x.data(),y.data(),4));
   assert(r::processSecond(r::Route(route),second.output.source,second.output.coefficients,secondHistory,x.data(),y.data(),4));
   changed+=x!=before;
  }
 }
 allocation_probe::trackAllocations=false;
 assert(changed==64&&allocation_probe::allocations==0);
 std::cout<<"PASS original filter-owner initialization/gates and generated F1/F2 callback composition; zero allocation\n";
}

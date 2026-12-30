#include "virion/ti2_canonical_source_init.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace a=virion::ti2::canonical_source_init;
int main(){
 bool clock=false;
 const auto read=[&](a::Space space,unsigned at)->std::optional<a::Word>{
  if(space==a::Space::x&&at==0x7803e)return 0xc40;
  if(space==a::Space::x&&at==0xd66)return 0;
  if(space==a::Space::y&&(at==0xc1c||at==0xc24||at==0xc2c))return clock?3:0;
  return {};
 };
 a::Journal journal;assert(journal.stage(0x71000,7));a::ClockResult output;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=a::alignClock(0x78000,13,17,read,journal,output);
 allocation_probe::trackAllocations=false;
 assert(status==a::Status::applied&&!allocation_probe::allocations&&journal.size()==4);
 assert(output.r1==0&&output.r4==0xc50&&output.r2==0x56148&&output.y1==13&&output.y0==17&&!output.r0);
 assert(journal.latest(0)==0xc40&&journal.latest(0x1000000)==0xc40);
 struct Call {unsigned entry=0x56119,program=0x78000;int pitch=13,velocity=17;};
 a::ClockOwner owner;Call invocation;a::Journal adapted;
 assert(owner(invocation,read,adapted)&&invocation.program==0&&invocation.pitch==13&&invocation.velocity==17);
 invocation.entry=0x564cb;const auto adaptedSize=adapted.size();assert(!owner(invocation,read,adapted)&&adapted.size()==adaptedSize);
 const auto size=journal.size();clock=true;
 assert(a::alignClock(0x78000,13,17,read,journal,output)==a::Status::missingWord&&journal.size()==size);
 assert(a::alignClock(0xc0000,13,17,read,journal,output)==a::Status::invalidAddress&&journal.size()==size);
 clock=false;while(journal.size()<journal.capacity())assert(journal.stage(0x71000,7));
 assert(a::alignClock(0x78000,13,17,read,journal,output)==a::Status::capacity&&journal.size()==journal.capacity());
 auto copy=journal;assert(copy.size()==journal.size());
 std::cout<<"PASS canonical clock sparse reads, no unclocked ratio access, missing-data/capacity rollback, value journal and zero allocations\n";
}

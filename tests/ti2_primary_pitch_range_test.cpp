#include "virion/ti2_primary_control_frontend.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::primary_control;
namespace p=virion::ti2::primary_word;
using I=std::int64_t;
static void frontend(int pitch,bool dirty,int secondaryCoarse,int retained) {
 virion::ti2::part_control::PartSnapshot part;part.originalR1=0x70040;
 part.x[0x40+9]=0x685;part.y[0x40-1]=-8388608;
 part.x[0x40]=part.y[0x40]=0x200000;part.x[0x40-3]=secondaryCoarse;
 virion::ti2::part_control::PhysicalWorkingCopy physical;
 physical.x[0x26]=pitch|(dirty?0x400000:0);physical.x[0x27]=pitch;physical.x[0x2e]=0x3c0000;
 p::Globals global;global.y46A45[0x46a5d-0x46a45]=1;global.y46A45[0x46a4f-0x46a45]=123456;
 virion::ti2::source_owner::Sources source;p::Cache cache;f::Scratch scratch;f::Inputs input;f::Result result;
 assert(f::prepare(part,source,physical,cache,global,scratch,input,result)==f::Status::applied);
 assert(global.y46A45[0x46a4f-0x46a45]==retained);
 assert(global.y46A45[0]>=0xc000&&global.y46A45[1]>=0xc000);
 assert(result.dirtyPitch==dirty);
}
static void ringShape() {
 virion::ti2::part_control::PartSnapshot actual;actual.originalR1=0x70040;
 actual.x[0x40+9]=0x685;actual.y[0x40-1]=-8388608;actual.x[0x40+0xd]=1;
 actual.x[0x40]=0x100000;actual.y[0x40]=0x300000;
 auto normalized=actual;normalized.x[0x40]=normalized.y[0x40]=0x200000;normalized.x[0x40+0xd]=0;
 for(int shape:{0,0x3fffff,0x400000,0x600000,0x7fffff}) {
  actual.x[0x41]=actual.y[0x41]=shape;normalized.x[0x41]=normalized.y[0x41]=shape;
  virion::ti2::part_control::PhysicalWorkingCopy physical;physical.x[0x26]=physical.x[0x27]=0x30000;physical.x[0x2e]=0x3c0000;
  auto other=physical;p::Globals g,h;g.y46A45[0x46a5d-0x46a45]=h.y46A45[0x46a5d-0x46a45]=1;
  p::Cache cache,reference;f::Scratch scratch,referenceScratch;f::Inputs input;f::Result result;
  virion::ti2::source_owner::Sources sources;
  assert(f::prepare(actual,sources,physical,cache,g,scratch,input,result)==f::Status::applied);
  assert(f::prepare(normalized,sources,other,reference,h,referenceScratch,input,result)==f::Status::applied);
  assert(cache.x[0xb1f-0xb1c]==reference.x[0xb1f-0xb1c]&&cache.x[0xb22-0xb1c]==reference.x[0xb22-0xb1c]);
  assert(g.y46A45[0x46a53-0x46a45]==h.y46A45[0x46a53-0x46a45]&&g.y46A45[0x46a54-0x46a45]==h.y46A45[0x46a54-0x46a45]);
  assert(scratch.xB1B==0x100000&&scratch.yB1A==0x300000&&referenceScratch.xB1B==0x200000&&referenceScratch.yB1A==0x200000);
 }
}
int main() {
 int retained=19;I pitch=I(0x4e2d0)*f::Q;
 auto amplitude=f::detail::boundPitch(pitch,retained);
 assert(retained==0x4e2d0&&pitch==I(0x4e2d0)*f::Q&&amplitude>0);
 retained=27;pitch+=1;f::detail::boundPitch(pitch,retained);
 assert(retained==27&&pitch==I(0x4e2d0)*f::Q+1);
 retained=-31;pitch=I(0xc000)*f::Q-1;f::detail::boundPitch(pitch,retained);
 assert(pitch==I(0xc000)*f::Q&&retained==0x4e2d0);
 pitch=I(0xc000)*f::Q+1;f::detail::boundPitch(pitch,retained);assert(pitch==I(0xc000)*f::Q+1);
 retained=99;pitch=(I{1}<<55)-1;assert(f::detail::boundPitch(pitch,retained)==0&&retained==99);
 // Original ASL6 overflow affects TLT independently of the wrapped sign.
 retained=11;pitch=I(0xb8000)*f::Q+3*(I{1}<<49);
 assert(f::detail::boundPitch(pitch,retained)==-(I{1}<<55)&&retained==11);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<1024;++i) {
  frontend(0x60000,false,0,123456);
  frontend(0x30000,false,0,0x4e2d0);
  frontend(0x60000,true,0,0x60000);
  frontend(0x60000,false,-0x400000,0x4e2d0);
  frontend(0x30000,false,0x7fffff,0x4e2d0);
  ringShape();
 }
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS original high/low pitch, fractional bounds, retained dirty/shared context, ASL6 overflow, retained/raw ring mix separation and zero allocations\n";
}

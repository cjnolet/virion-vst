#include "virion/ti2_canonical_midi_output.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace m=virion::ti2::midi_output;namespace n=virion::ti2::note_owner;
int main(){
 const auto read=[](m::Space s,unsigned at)->std::optional<m::Word>{if(s==m::Space::x&&at==0x29)return 0x4ca7e;if(s==m::Space::x&&at==0x480c9)return 0x10000;return {};};
 m::Context context;context.m1=-1;context.transmitControl=0x40;context.m2=0x3f;
 m::Journal writes;assert(writes.stage(0x70000,7));m::Result result;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=m::send(-0x500000,0x3c0000,0x640000,context,read,writes,result);
 allocation_probe::trackAllocations=false;
 assert(status==n::Status::applied&&!allocation_probe::allocations&&result.r0==0x4c802&&result.context.m0==-1&&result.context.m2==0x3f&&result.context.transmitControl==0x42);
 assert(writes.latest(0x4ca7e)==0x1b0000&&writes.latest(0x4ca7f)==-0x500000&&writes.latest(0x4c800)==0x3c0000&&writes.latest(0x4c801)==0x640000&&writes.latest(0x1000034)==0x640000);
 auto copy=writes;assert(copy.stage(0x4c800,5)&&writes.latest(0x4c800)==0x3c0000);
 m::Result untouched;untouched.r0=17;m::Journal failed;assert(failed.stage(0x70000,7));
 auto absent=context;absent.m1.reset();assert(m::send(0,0,0,absent,read,failed,untouched)==n::Status::missingWord&&failed.size()==1&&untouched.r0==17);
 const auto missing=[](m::Space,unsigned)->std::optional<m::Word>{return {};};assert(m::send(0,0,0,context,missing,failed,untouched)==n::Status::missingWord&&failed.size()==1&&untouched.r0==17);
 while(failed.size()<failed.capacity()-4)assert(failed.stage(0x70000,7));const auto count=failed.size();assert(m::send(0,0,0,context,read,failed,untouched)==n::Status::capacity&&failed.size()==count&&untouched.r0==17);
 std::cout<<"PASS canonical52430 ring wrap and exact4words, actual peripheral/context, sparse required data, copy/capacity rollback and zero allocations\n";
}

#include "virion/ti2_note_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace n=virion::ti2::note_owner;
struct ReplacePart {
 bool invalid=false;
 template<class Read>bool operator()(n::Call& call,const Read&,n::Journal& writes)const noexcept {
  assert(call.entry==0x51aa9);call.part=0x74040;call.partY=invalid?0x741aa:0x741a9;
  call.pitch=0x350000;call.velocity=0x250000;call.context.r5=0x499d6;call.context.n5=2;
  return writes.stage(0,0x74040)&&writes.stage(3,call.pitch)&&writes.stage(0x1000003,call.velocity);
 }
};
int main(){
 const auto read=[](n::Space,unsigned)->std::optional<n::Word>{return {};};
 n::Request request{n::Endpoint::noteOn,0x72040,0x721a9,0,0x3c0000,0x640000,0,{}};request.context.m2=0x3f;request.context.m4=-1;
 n::Journal writes;ReplacePart nested;
 n::Machine<decltype(read),ReplacePart> machine(read,nested,writes,request,request.context);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto accepted=machine.call(0x51aa9);allocation_probe::trackAllocations=false;
 const auto returned=machine.registers();
 assert(accepted&&!allocation_probe::allocations&&returned.part==0x74040&&returned.partY==0x741a9&&returned.pitch==0x350000&&returned.velocity==0x250000&&returned.context.r5==0x499d6&&returned.context.n5==2&&returned.context.m2==0x3f);
 assert(writes.latest(0)==0x74040&&writes.latest(3)==0x350000);
 n::Journal failed;ReplacePart bad{true};n::Machine<decltype(read),ReplacePart> invalid(read,bad,failed,request,request.context);
 assert(!invalid.call(0x51aa9)&&invalid.status==n::Status::invalidInput&&invalid.registers().part==request.part);
 // Machine is a provisional inner context; outer processOwned owns rollback.
 std::cout<<"PASS note-call actual51AA9 returned part/Y identity and Y/context propagation, unknownM2 preservation, invalid return rejection and zero allocations\n";
}

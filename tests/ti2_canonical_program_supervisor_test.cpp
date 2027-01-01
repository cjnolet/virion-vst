#include "virion/ti2_canonical_program_supervisor.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace p=virion::ti2::canonical_program_supervisor;
struct GraphReject:p::Reject {unsigned visits=0;template<class Read,class Writes>p::Status graph(unsigned,unsigned,p::Registers&,const Read&,Writes&)noexcept{++visits;return p::Status::unsupportedGraph;}};
struct GraphMissing:p::Reject {template<class Read,class Writes>p::Status graph(unsigned,unsigned,p::Registers&,const Read& read,Writes&)noexcept{assert(!read(p::Space::x,0x75555));return p::Status::unsupportedGraph;}};
int main(){
 std::map<unsigned,p::Word> memory{{0x1f6f,1},{0x1f47,3},{0x54131,0},{0x54133,0},{1,0}};const auto read=[&](p::Space area,unsigned at)->std::optional<p::Word>{const auto found=memory.find(virion::ti2::wave_cache::key(area,at));return found==memory.end()?std::optional<p::Word>{}:found->second;};p::Registers registers;registers.m.fill(0xffffff);p::Journal writes;p::Reject dependencies;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto idle=p::process(0xe8e,registers,read,writes,dependencies);allocation_probe::trackAllocations=false;assert(idle&&!allocation_probe::allocations&&registers.a==p::I(3)*0x1000000&&registers.b==p::I(1)*0x1000000&&!writes.size());
 const auto input=registers;const auto tail=p::process(0xde0,registers,read,writes,dependencies);assert(tail.status==p::Status::unsupportedCall&&tail.endpoint==0x5fbab&&!writes.size()&&registers.a==input.a&&registers.r==input.r);

 // A successful staged boundary publishes the actual CPU result; it never
 // fabricates a cache callback. The complete legacy entry still rejects above.
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto beforeCache=p::process(0xde0,registers,read,writes,dependencies,nullptr,std::nullopt,p::Boundary::beforeCache53859);
 allocation_probe::trackAllocations=false;
 assert(beforeCache&&beforeCache.nextEntry==0x53859&&!writes.size()&&!allocation_probe::allocations&&registers.r[1]==0&&registers.a==0);
 const auto staged=registers;
 assert(p::process(0xe8e,registers,read,writes,dependencies,nullptr,std::nullopt,p::Boundary::beforeCache53859).status==p::Status::invalidInput&&registers.r==staged.r);
 assert(p::process(0xde0,registers,read,writes,dependencies,nullptr,std::nullopt,p::Boundary(99)).status==p::Status::invalidInput&&registers.r==staged.r);
 memory.erase(0x54133);
 assert(p::process(0xde0,registers,read,writes,dependencies,nullptr,std::nullopt,p::Boundary::beforeCache53859).status==p::Status::missingWord&&registers.r==staged.r&&registers.a==staged.a&&!writes.size());
 memory[0x54133]=0;registers=input;
 memory[0x1f6f]=0;const auto queued=p::process(0xe8e,registers,read,writes,dependencies);assert(queued.status==p::Status::missingWord&&!writes.size()&&registers.b==input.b);
 memory.erase(0x1f47);assert(p::process(0xe8e,registers,read,writes,dependencies).status==p::Status::missingWord&&!writes.size());assert(p::process(0xdead,registers,read,writes,dependencies).status==p::Status::unsupportedEntry);
 memory[0x54147]=1;memory[0x1f72]=0;memory[0x1f73]=0;memory[0x1f74]=0;memory[0x1f6d]=0;memory[0x1000029]=0;for(unsigned i=0;i<7;++i)memory[0x4f000+i]=0;memory[0x1000048]=0;memory[0x1f64]=0x71000;memory[0x71000]=0x12345;memory[0x1f4f]=0;memory[0x1000016]=1;memory[0x548de]=0;memory[0x1f55]=0;GraphReject graphPolicy;assert(writes.stage(7,9));const auto graphInput=registers;
 const auto rejected=p::process(0xe04,registers,read,writes,graphPolicy);assert(rejected.status==p::Status::unsupportedGraph&&rejected.endpoint==0x12345&&graphPolicy.visits==0&&writes.size()==1&&registers.a==graphInput.a&&registers.r==graphInput.r);
 GraphMissing graphMissing;assert(p::process(0xe04,registers,read,writes,graphMissing).status==p::Status::missingWord&&writes.size()==1&&registers.r==graphInput.r);
 memory[0x71000]=0xe1e;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto empty=p::process(0xe04,registers,read,writes,graphPolicy);allocation_probe::trackAllocations=false;assert(empty&&!allocation_probe::allocations&&registers.r[3]==0x71001&&registers.r[5]==0xe1e&&writes.latest(0x1f55)==0&&writes.latest(7)==9&&graphPolicy.visits==0);
 const auto returned=registers;writes.clear();memory.erase(0x1000016);assert(p::process(0xe04,registers,read,writes,graphPolicy).status==p::Status::missingWord&&!writes.size()&&registers.r==returned.r);memory[0x1000016]=1;while(writes.size()<writes.capacity())assert(writes.stage(7,9));assert(p::process(0xe04,registers,read,writes,graphPolicy).status==p::Status::capacity&&registers.r==returned.r);
 std::cout<<"PASS supervisor idle and actual graph-end paths, explicit frame/queued/node dependency rejection, private policy rollback, late missing/capacity/register/journal rollback and no allocation\n";
}

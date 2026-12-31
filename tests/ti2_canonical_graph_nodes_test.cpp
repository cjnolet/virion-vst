#include "virion/ti2_canonical_graph_nodes.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <vector>
namespace p=virion::ti2::canonical_graph_nodes;
int main(){std::vector<int>x(0xc0000),y(0x20000);const auto read=[&](p::Space s,unsigned a)->std::optional<int>{if(a>=x.size())return {};return s==p::Space::x||a>=0x20000?x[a]:y[a];};constexpr unsigned record=0x70000;for(unsigned i=0;i<6;++i)x[record+i]=std::array<int,6>{{0x71000,0x72000,0x73000,0x74000,0,0xe85}}[i];x[0x71000]=0x200000;for(unsigned i=0;i<66;++i){x[0x72000+i]=100000;x[0x73000+i]=200000;}y[0x24]=63;y[0x20]=6;p::Registers r;r.m.fill(0xffffff);r.r[3]=record;r.r[7]=0x4a800;const auto input=r;p::Journal writes;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=p::process(0x5aff2,0xe85,r,read,writes);allocation_probe::trackAllocations=false;assert(result&&!allocation_probe::allocations&&writes.latest(0x74000)&&*writes.latest(0x74000)!=0&&r.r[5]==0xe85&&r.r[7]==input.r[7]);r=input;writes.clear();x[record+5]=0x12345;const auto bad=p::process(0x5aff2,0xe85,r,read,writes);assert(bad.status==p::Status::unsupportedGraph&&bad.endpoint==0x12345&&!writes.size()&&r.r==input.r&&r.a==input.a);r=input;x[record+5]=0xe85;dsp_lab::runtime::FixedWriteJournal<int,unsigned,8> limited;assert(p::process(0x5aff2,0xe85,r,read,limited).status==p::Status::capacity&&!limited.size()&&r.r==input.r);const auto absent=[](p::Space,unsigned)->std::optional<int>{return {};};assert(p::process(0x5aff2,0xe85,r,absent,writes).status==p::Status::missingWord&&!writes.size());// The supervisor prefix, node and ring-meter return form one transaction.
x[record-1]=0x5aff2;x[record+5]=0xf60;x[0x1f8a]=731;x[0x55247]=0x4a000;
p::Services dependencies;dependencies.maximumNodes=1;r=input;r.r[3]=record-1;const auto workInput=r;
assert(writes.stage(0x7a000,17));allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
const auto work=virion::ti2::canonical_program_supervisor::process(0xf59,r,read,writes,dependencies);allocation_probe::trackAllocations=false;
assert(work&&!allocation_probe::allocations&&r.r[3]==record+6&&r.r[7]==workInput.r[7]&&writes.latest(0x74000)&&writes.latest(0x1f8a)==731&&writes.latest(0x55249)&&writes.latest(0x7a000)==17);
writes.clear();assert(writes.stage(0x7a000,17));r=workInput;x[record+5]=0x12345;dependencies.maximumNodes=2;
assert(virion::ti2::canonical_program_supervisor::process(0xf59,r,read,writes,dependencies).status==p::Status::unsupportedGraph&&writes.size()==1&&writes.latest(0x7a000)==17&&r.r==workInput.r&&r.a==workInput.a);
x[record+5]=0xf60;r=workInput;dependencies.maximumNodes=0;
assert(virion::ti2::canonical_program_supervisor::process(0xf59,r,read,writes,dependencies).status==p::Status::invalidInput&&writes.size()==1&&r.r==workInput.r);
std::cout<<"PASS nonzero64samplemix and real supervisor prefix/node/ring-meter return; unknownnext/missingword/capacity/budget rollback and zeroallocation\n";}

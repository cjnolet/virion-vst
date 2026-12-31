#include "virion/ti2_canonical_postmix.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <vector>
namespace p=virion::ti2::canonical_postmix;
int main(){std::vector<int>x(0xc0000),y(0x20000);const auto read=[&](p::Space s,unsigned a)->std::optional<int>{if(a>=x.size())return {};return s==p::Space::x||a>=0x20000?x[a]:y[a];};constexpr unsigned part=0x70000,partY=0x70169,descriptor=0x72000,route=0x73000,sourceA=0x74000,sourceB=0x74100,record=0x75000,output=0x76000;x[0]=part;y[0]=partY;x[0x1f00]=sourceA;x[0x1f01]=sourceB;x[part+0x2e]=0x400000|descriptor;x[partY+0x29]=0x400000;x[partY+0x2e]=x[partY+0x2f]=-8388608;x[0x55247]=output;y[0x16]=1;x[record]=0xe85;for(unsigned i=0;i<2;++i){x[descriptor+5*i]=0x55440;x[descriptor+5*i+1]=int(i);x[descriptor+5*i+2]=route+i;x[route+i]=0x400000;}for(unsigned i=0;i<66;++i){x[sourceA+i]=1000;x[sourceB+i]=2000;}p::Registers r;r.m.fill(0xffffff);r.r[3]=record;r.r[7]=0x4a800;const auto initial=r;p::Journal writes;p::Reject calls;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=p::processGraph(0x563c6,0xe85,r,read,writes,calls);allocation_probe::trackAllocations=false;assert(result&&!allocation_probe::allocations&&r.r[5]==0xe85&&r.r[3]==record+1&&writes.latest(output)==2000&&writes.latest(output+1)==4000);x[0x55251]=descriptor;x[0x55252]=2;assert(p::process(0x55293,r,read,writes,calls)&&writes.latest(descriptor+3)==0&&writes.latest(descriptor+4)==4);
 r=initial;writes.clear();x[descriptor]=0x12345;const auto unknown=p::processGraph(0x563c6,0xe85,r,read,writes,calls);assert(unknown.status==p::Status::unsupportedCall&&unknown.endpoint==0x12345&&!writes.size()&&r.r==initial.r&&r.a==initial.a);x[descriptor]=0x55440;dsp_lab::runtime::FixedWriteJournal<int,unsigned,8> limited;assert(p::processGraph(0x563c6,0xe85,r,read,limited,calls).status==p::Status::capacity&&!limited.size()&&r.r==initial.r);const auto missing=[&](p::Space s,unsigned a)->std::optional<int>{if(a==route)return {};return read(s,a);};assert(p::processGraph(0x563c6,0xe85,r,missing,writes,calls).status==p::Status::missingWord&&!writes.size()&&r.r==initial.r);// Exact one-node admission also applies through the supervisor work call.
r=initial;x[record-1]=0x563c6;x[record]=0xf60;x[0x1f8a]=731;x[0x55249]=0;
r.r[3]=record-1;const auto workInput=r;p::Services dependencies;dependencies.maximumNodes=1;
allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
const auto work=virion::ti2::canonical_program_supervisor::process(0xf59,r,read,writes,dependencies);allocation_probe::trackAllocations=false;
assert(work&&!allocation_probe::allocations&&writes.latest(output)&&writes.latest(0x55249)&&writes.latest(0x1f8a)==731);
r=workInput;writes.clear();x[descriptor]=0x12345;
assert(virion::ti2::canonical_program_supervisor::process(0xf59,r,read,writes,dependencies).status==p::Status::unsupportedCall&&!writes.size()&&r.r==workInput.r);
std::cout<<"PASS actual563C6stereopostmix/nonzero64wordlanes/retirement, unknowncallback/missingroute/capacity rollback and noallocations\n";}

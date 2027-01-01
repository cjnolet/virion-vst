#include <virion/ti2_canonical_global_reset.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_global_reset;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
struct Probe {unsigned calls=0;bool reject=false,bad=false;
 template<class Read,class Writes>c::Status operator()(unsigned,c::Registers&r,const Read&,Writes&)noexcept{++calls;if(bad)r.r[0]=0x1000000;return reject?c::Status::unsupportedCall:c::Status::applied;}
};
int main(){
 std::map<unsigned,c::Word> memory{{0x484a0,749},{0x484b3,0},{0x483d7,0}};
 const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key)return {};const auto found=memory.find(*key);return found==memory.end()?std::nullopt:std::optional<c::Word>{found->second};};
 c::Registers initial;initial.m.fill(0xffffff);initial.a=123;initial.b=-456;auto regs=initial;
 auto writes=std::make_unique<c::Journal>();Probe calls;c::Result result;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::service52F9D,regs,read,*writes,calls,result);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&!calls.calls&&writes->latest(0x484a0)==750&&writes->latest(0x484b3)==0&&regs.a==0);
 writes->clear();regs=initial;memory[0x484a0]=0x7fffff;memory[0x484b3]=-1;
 assert(c::process(c::Entry::service52F9D,regs,read,*writes,calls,result)==c::Status::applied&&writes->latest(0x484a0)==750&&!writes->latest(0x484b3));
 writes->clear();regs=initial;assert(writes->stage(0x484a0,748));
 assert(c::process(c::Entry::service52F9D,regs,read,*writes,calls,result)==c::Status::applied&&writes->latest(0x484a0)==749);
 writes->clear();regs=initial;memory.erase(0x484b3);result.resetMessages=321;
 assert(c::process(c::Entry::service52F9D,regs,read,*writes,calls,result)==c::Status::missingWord&&same(regs,initial)&&!writes->size()&&!calls.calls&&result.resetMessages==321);
 writes->clear();regs=initial;for(unsigned i=0;i<18;++i)memory[0x484a1+i]=0;
 calls.reject=true;assert(c::process(c::Entry::replay52FCE,regs,read,*writes,calls,result)==c::Status::unsupportedCall&&same(regs,initial)&&!writes->size()&&!calls.calls);
 calls.reject=false;calls.bad=true;assert(c::process(c::Entry::replay52FCE,regs,read,*writes,calls,result)==c::Status::invalidInput&&same(regs,initial)&&!writes->size()&&!calls.calls);
 calls.bad=false;assert(c::process(c::Entry::replay52FCE,regs,read,*writes,calls,result,95)==c::Status::budgetExceeded&&same(regs,initial)&&!writes->size()&&!calls.calls);
 assert(c::process(c::Entry::replay52FCE,regs,read,*writes,calls,result)==c::Status::applied&&calls.calls==96&&result.resetMessages==96&&writes->latest(0x4847b)==0x100000);
 writes->clear();regs=initial;calls={};for(unsigned i=0;i<48;++i)memory[0x49a31+i]=17;
 assert(c::process(c::Entry::frontpanel52E95,regs,read,*writes,calls,result)==c::Status::applied&&writes->latest(0x483d8)==0x48384&&writes->latest(0x483da)==-0x80000&&writes->latest(0x483dc)==0x600000&&writes->latest(0x483e4)==0x400000&&writes->latest(0x483f3)==0x52a89&&writes->latest(0x49a60)==0&&regs.r[2]==0x49a61);
 writes->clear();regs=initial;while(writes->size()<writes->capacity()-3)assert(writes->stage(9,7));const auto size=writes->size();
 assert(c::process(c::Entry::frontpanel52E95,regs,read,*writes,calls,result)==c::Status::capacity&&same(regs,initial)&&writes->size()==size);
 writes->clear();assert(c::process(c::Entry(0),regs,read,*writes,calls,result)==c::Status::invalidInput&&same(regs,initial)&&!writes->size());
 std::cout<<"PASS native global reset literal counter/frontpanel laws, pending forwarding, downstream/missing/capacity/budget/invalid-state rollback and zero allocations; dependencies are explicit contract probes\n";
}

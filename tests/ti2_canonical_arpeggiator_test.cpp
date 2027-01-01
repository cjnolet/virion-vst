#include <virion/ti2_canonical_arpeggiator.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_arpeggiator;namespace bus=virion::ti2::canonical_bus;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
struct Probe {unsigned count=0,entry=0;bool accept=false;template<class Read,class Writes>c::Status operator()(unsigned target,c::Registers&r,const Read&,Writes&writes)noexcept{++count;entry=target;if(!accept)return c::Status::unsupportedCall;if(!writes.stage(0x48000,123))return c::Status::capacity;r.x1=0x12345;return c::Status::applied;}};
int main(){
 constexpr unsigned part=0x74040,partY=part+0x169,base=part+0xa1,pattern=0x78000;
 std::map<unsigned,c::Word>memory;const auto set=[&](c::Space s,unsigned at,c::Word value){memory[*bus::key(s,at)]=value;};
 const auto read=[&](c::Space s,unsigned at)->std::optional<c::Word>{const auto key=bus::key(s,at);if(!key)return {};const auto found=memory.find(*key);return found==memory.end()?std::nullopt:std::optional<c::Word>{found->second};};
 const auto sx=[&](unsigned offset,c::Word value){set(c::Space::x,part+offset,value);};const auto sy=[&](unsigned offset,c::Word value){set(c::Space::y,partY+offset,value);};
 for(unsigned i=0;i<0x300;++i)set(c::Space::x,part+i,0);
 set(c::Space::x,0,part);set(c::Space::y,0,partY);set(c::Space::x,0x46eae,base);set(c::Space::x,0x46eb0,0x400001);set(c::Space::x,0x49236,1);set(c::Space::x,0x7c,part);set(c::Space::y,0x7c,0);
 set(c::Space::y,0x35,0);set(c::Space::y,0x36,0);set(c::Space::y,0x37,0);set(c::Space::y,0x16,1);set(c::Space::y,0x5586b,16);
 sx(0x95,0x51607);sx(0x96,2);sy(0x96,2);sx(0x97,base);sy(0x97,base);sx(0x9d,pattern);sy(0x9e,pattern);
 c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.r[4]=partY;initial.n[1]=0xa1;initial.y0=0x640000;initial.y1=0x3c0000;initial.a=123;initial.b=-456;
 auto registers=initial;auto writes=std::make_unique<c::Journal>();Probe calls;c::Result result;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::service5148C,registers,read,*writes,calls,result);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&!calls.count&&!result.pulses&&writes->latest(partY+0x9b)==16&&writes->latest(*bus::key(c::Space::y,0x7c))==-0x10000&&memory[*bus::key(c::Space::y,0x7c)]==0);
 writes->clear();registers=initial;memory.erase(*bus::key(c::Space::y,0x7c));result.pulses=321;
 assert(c::process(c::Entry::service5148C,registers,read,*writes,calls,result)==c::Status::missingWord&&same(registers,initial)&&!writes->size()&&!calls.count&&result.pulses==321);set(c::Space::y,0x7c,0);
 writes->clear();registers=initial;assert(writes->stage(part+0x9c,3));
 assert(c::process(c::Entry::pulse514FD,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(part+0x9c)==2&&writes->latest(partY+0x9d)==1&&!calls.count);
 writes->clear();registers=initial;
 assert(c::process(c::Entry::retrigger51585,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(part+0x9d)==int(pattern)&&writes->latest(part+0x9c)==0&&writes->latest(partY+0x96)==0&&writes->latest(partY+0x98)==0x51608);
 writes->clear();registers=initial;set(c::Space::x,base,0x3c0000);set(c::Space::y,base+0x169,0x640000);
 assert(c::process(c::Entry::noteWords51569,registers,read,*writes,calls,result)==c::Status::applied&&registers.y1==0x540000&&registers.y0==0x400001);
 writes->clear();registers=initial;sy(0x97,base+3);sx(0x98,0);set(c::Space::x,base+1,0x3c0000);set(c::Space::x,base+2,0x480000);
 assert(c::process(c::Entry::up51608,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(part+0x97)==int(base)&&writes->latest(part+0x98)==0x3c0000);
 writes->clear();registers=initial;sx(0x98,0x7f0000);
 assert(c::process(c::Entry::up51608,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(partY+0x96)==0&&writes->latest(part+0x97)==int(base));
 writes->clear();registers=initial;sx(0x97,base+2);set(c::Space::x,base+1,0x400000);set(c::Space::y,base+1+0x169,-0x10000);set(c::Space::y,base+2+0x169,0x640000);set(c::Space::x,base+3,0);set(c::Space::y,base+3+0x169,0);
 assert(c::process(c::Entry::compact517DD,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(base+1)==0x480000&&writes->latest(partY+0x97)==int(base+2)&&writes->latest(part+0x97)==int(base+1));
 writes->clear();registers=initial;sx(0x95,0x51608);set(c::Space::x,0x48113,0);
 assert(c::process(c::Entry::on515A3,registers,read,*writes,calls,result)==c::Status::missingWord&&same(registers,initial)&&!writes->size()&&!calls.count);
 // An accepting legacy callback cannot replace missing native onset inputs.
 calls.accept=true;assert(c::process(c::Entry::on515A3,registers,read,*writes,calls,result)==c::Status::missingWord&&same(registers,initial)&&!writes->size()&&!calls.count&&calls.accept);calls={};sx(0x95,0x51607);
 writes->clear();registers=initial;registers.y1=0;sy(0x9c,1536);sy(0x9f,0x400000);sx(0xa0,0x400000);sy(0xa0,0x400000);sx(0x9e,12);sy(0x9d,0);
 set(c::Space::x,pattern+0x81,0x10000);set(c::Space::x,pattern+0x82,0x10000);set(c::Space::x,pattern+0x83,0x640000);set(c::Space::x,pattern+0x84,-0x10000);
 assert(c::process(c::Entry::compile5186A,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(pattern)==0x64000c&&writes->latest(pattern+1)==0&&writes->latest(pattern+2)==-0x10000&&writes->latest(part+0x9c)==12&&writes->latest(part+0x9e)==12);
 writes->clear();registers=initial;registers.y1=0;assert(writes->stage(pattern+0x81,0));
 assert(c::process(c::Entry::compile5186A,registers,read,*writes,calls,result)==c::Status::applied&&writes->latest(pattern)==0x640001&&writes->latest(pattern+1)==-11&&writes->latest(part+0x9c)==1);
 writes->clear();registers=initial;registers.y1=0;set(c::Space::x,0x47e4f,0);set(c::Space::x,0x47e51,0x400000);set(c::Space::x,0x47e53,0x640000);set(c::Space::x,0x47e55,0x10000);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto user=c::process(c::Entry::user5191F,registers,read,*writes,calls,result);
 allocation_probe::trackAllocations=false;
 assert(user==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x51913)==0x47e57&&writes->latest(pattern+0x81)==0x8000&&writes->latest(pattern)==0x640006&&writes->latest(pattern+1)==-6&&writes->latest(part+0x9c)==6);
 writes->clear();registers=initial;while(writes->size()<writes->capacity()-2)assert(writes->stage(9,7));const auto size=writes->size();
 assert(c::process(c::Entry::retrigger51585,registers,read,*writes,calls,result)==c::Status::capacity&&same(registers,initial)&&writes->size()==size);
 writes->clear();registers=initial;assert(c::process(c::Entry::compact517DD,registers,read,*writes,calls,result,0)==c::Status::budgetExceeded&&same(registers,initial)&&!writes->size());
 set(c::Space::x,0x54131,0x79000);set(c::Space::x,0x54133,0);set(c::Space::x,1,0);set(c::Space::x,0x79001,0x79000);set(c::Space::x,0x79003,0x60000);
 assert(c::process(c::Entry::programs560A6,registers,read,*writes,calls,result,8)==c::Status::budgetExceeded&&same(registers,initial)&&!writes->size());
 assert(c::process(c::Entry(0),registers,read,*writes,calls,result)==c::Status::invalidInput&&same(registers,initial)&&!writes->size());
 std::cout<<"PASS native arp exact clock/release, pending pulse/compiler data, note words, stable duplicate selection/octaves/compaction, literal pattern/user streams, downstream/capacity/missing/budget/input rollback and zero allocation; onset is built in and the legacy policy is never invoked\n";
}

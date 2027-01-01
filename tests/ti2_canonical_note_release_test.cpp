#include <virion/ti2_canonical_note_release.hpp>
#include <virion/ti2_canonical_arpeggiator.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <iostream>
#include <cassert>
namespace c=virion::ti2::canonical_note_release;namespace v=virion::ti2;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
struct Reject {unsigned count=0;template<class Read,class Writes>v::canonical_arpeggiator::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return v::canonical_arpeggiator::Status::unsupportedCall;}};
int main(){
 constexpr unsigned part=0x74040,partY=part+0x169,program=0x79000,cursor=0x4c800;
 std::map<unsigned,int>memory;unsigned missing=0;
 const auto set=[&](c::Space s,unsigned at,int value){memory[*v::canonical_bus::key(s,at)]=value;};
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=v::canonical_bus::key(s,at);if(!key)return {};const auto found=memory.find(*key);if(found==memory.end())missing=*key;return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 const auto keyY=[](unsigned at){return *v::canonical_bus::key(c::Space::y,at);};
 const auto pool=[&](unsigned index,int state){const unsigned at=0x50+0x32*index;set(c::Space::x,at+0x2c,part);set(c::Space::x,at+0x2e,0x3c0000);set(c::Space::y,at+0x2c,state);};
 set(c::Space::x,0x485a4,0);set(c::Space::x,part+0x117,0);set(c::Space::x,0x49236,2);set(c::Space::x,0x4923b,0x200000);pool(0,0x30000);pool(1,0x10000);
 c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.r[4]=partY;initial.y1=0x3c0000;initial.y0=0x640000;initial.a=1234;initial.b=-5678;auto r=initial;auto writes=std::make_unique<c::Journal>();c::Result result;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=c::process(c::Entry::physical5356B,r,read,*writes,result);allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&result.releases==1&&result.transients==1&&result.physical&&!result.queued&&writes->latest(keyY(0x7c))==0x20000&&writes->latest(keyY(0xae))==-0x10000&&writes->latest(keyY(0xb1))==0x200000&&writes->latest(0x4923b)==0&&r.y0==0x20000&&r.r[0]==0xb4&&r.a==c::I(0x200000)*0x1000000&&r.b==c::I(0x10000)*0x1000000);
 writes->clear();r=initial;memory.erase(0x4923b);result.releases=987;
 assert(c::process(c::Entry::physical5356B,r,read,*writes,result)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&result.releases==987);set(c::Space::x,0x4923b,0x200000);
 // Real key-scaling release runs before pool processing, including its saved
 // event words and duplicate-count law. No external release policy is needed.
 set(c::Space::x,0x485a4,1);set(c::Space::x,0x485a6,1);set(c::Space::x,0x49b3e,2);
 assert(c::process(c::Entry::physical5356B,r,read,*writes,result)==c::Status::applied&&writes->latest(0x49b3e)==1&&writes->latest(3)==initial.y1&&writes->latest(keyY(3))==initial.y0);writes->clear();r=initial;set(c::Space::x,0x485a4,0);
 set(c::Space::x,0x53c55,cursor);set(c::Space::x,0x53c57,0x4ca00);
 assert(c::process(c::Entry::enqueue53D44,r,read,*writes,result)==c::Status::applied&&result.queued&&!result.physical&&writes->latest(cursor)==0x123457&&writes->latest(cursor+32)==initial.y1&&writes->latest(cursor+64)==initial.y0&&writes->latest(cursor+96)==0&&writes->latest(0x53c55)==int(cursor+96)&&writes->latest(0x53c60)==0);writes->clear();r=initial;
 set(c::Space::x,part+0x126,program);set(c::Space::x,program+2,0x100000);set(c::Space::x,program+0x3e,part);set(c::Space::x,0x54133,0);set(c::Space::x,0x53c60,0);set(c::Space::x,0x53c5c,program);set(c::Space::x,0x53c5d,program);
 const auto queued=c::process(c::Entry::queued53569,r,read,*writes,result);
 if(queued!=c::Status::applied)std::cerr<<"queued status="<<unsigned(queued)<<" missing="<<std::hex<<missing<<'\n';
 assert(queued==c::Status::applied&&result.queued&&result.physical&&result.releases==1&&writes->latest(cursor)==0x123457&&writes->latest(keyY(0xae))==-0x10000&&r.r[1]==part&&r.r[4]==partY&&r.r[5]==0x53df5);writes->clear();r=initial;
 // Without the append, the selected work descriptor consumes the note-off.
 set(c::Space::x,0x53c5c,0);
 assert(c::process(c::Entry::queued53569,r,read,*writes,result)==c::Status::applied&&!result.queued&&!result.physical&&!writes->latest(0x4923b)&&r.r[1]==program);writes->clear();r=initial;
 // Backpressure follows the actual physical continuation without consulting
 // either selector. It does not drop the release or invent a queue slot.
 set(c::Space::x,0x53c60,1);memory.erase(0x53c5c);memory.erase(0x53c5d);
 assert(c::process(c::Entry::queued53569,r,read,*writes,result)==c::Status::applied&&!result.queued&&result.physical&&result.releases==1);writes->clear();r=initial;
 set(c::Space::x,0x53c60,0);set(c::Space::x,0x53c5c,program);set(c::Space::x,0x53c5d,program);memory.erase(0x49236);result.releases=987;
 assert(c::process(c::Entry::queued53569,r,read,*writes,result)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&result.releases==987);set(c::Space::x,0x49236,2);
 while(writes->size()<writes->capacity()-1)assert(writes->stage(9,7));const auto retained=writes->size();
 assert(c::process(c::Entry::physical5356B,r,read,*writes,result)==c::Status::capacity&&same(r,initial)&&writes->size()==retained&&writes->latest(9)==7);writes->clear();
 set(c::Space::x,0x49236,56);assert(c::process(c::Entry::physical5356B,r,read,*writes,result)==c::Status::invalidInput&&same(r,initial)&&!writes->size());set(c::Space::x,0x49236,2);
 set(c::Space::x,0x485a4,1);set(c::Space::x,0x485a6,3);set(c::Space::x,0x49b3e,1);
 assert(c::process(c::Entry::physical5356B,r,read,*writes,result,0)==c::Status::budgetExceeded&&same(r,initial)&&!writes->size());set(c::Space::x,0x485a4,0);
 // The maintained arp now invokes the native release owner internally.
 set(c::Space::x,part+0x95,0x51608);set(c::Space::x,0x48113,0);set(c::Space::x,0x53c60,1);Reject reject;v::canonical_arpeggiator::Result arp;
 assert(v::canonical_arpeggiator::process(v::canonical_arpeggiator::Entry::off515BF,r,read,*writes,reject,arp)==v::canonical_arpeggiator::Status::applied&&!reject.count&&arp.noteOffs==1&&!arp.callbacks&&arp.released.releases==1&&arp.released.physical);
 writes->clear();r=initial;set(c::Space::x,0x48113,1);set(c::Space::x,0x482be,0);set(c::Space::y,0x48467,0);set(c::Space::y,0x48466,0);set(c::Space::x,part+0x116,0x30000);set(c::Space::x,0x480c9,0x20000);set(c::Space::x,0x29,0x4cd00);set(c::Space::x,0xffffc2,0x40);
 assert(v::canonical_arpeggiator::process(v::canonical_arpeggiator::Entry::off515BF,r,read,*writes,reject,arp)==v::canonical_arpeggiator::Status::applied&&!reject.count&&arp.noteOffs==1&&arp.echoes==1&&!arp.callbacks&&arp.released.releases==1&&writes->latest(0x4cd00)==0x280000&&writes->latest(0x4cd01)==-0x7d0000&&writes->latest(0xffffc2)==0x42);
 writes->clear();r=initial;memory.erase(0x49236);arp.noteOffs=789;
 assert(v::canonical_arpeggiator::process(v::canonical_arpeggiator::Entry::off515BF,r,read,*writes,reject,arp)==v::canonical_arpeggiator::Status::missingWord&&same(r,initial)&&!writes->size()&&!reject.count&&arp.noteOffs==789);set(c::Space::x,0x49236,2);
 writes->clear();r=initial;assert(c::process(c::Entry(0),r,read,*writes,result)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 std::cout<<"PASS native note-release literal physical/transient/velocity/key-count and queue words, selector/backpressure continuations, native arp binding, early/late/capacity/missing/budget/input rollback and zero allocations\n";
}

#include <virion/ti2_canonical_midi_echo.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <map>
#include <memory>
#include <iostream>
namespace c=virion::ti2::canonical_midi_echo;namespace bus=virion::ti2::canonical_bus;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 constexpr unsigned part=0x74040,cursor=0x4c800;std::map<unsigned,int>memory;
 const auto set=[&](c::Space s,unsigned at,int value){memory[*bus::key(s,at)]=value;};const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=bus::key(s,at);if(!key)return {};const auto found=memory.find(*key);return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 set(c::Space::x,0x482be,0);set(c::Space::y,0x48467,0);set(c::Space::y,0x48466,0);set(c::Space::x,part+0x116,0x30000);set(c::Space::x,0x480c9,0x20000);set(c::Space::x,0x29,cursor);set(c::Space::x,0xffffc2,0x40);
 c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.y1=0x3c0000;initial.y0=0x640000;auto r=initial;auto writes=std::make_unique<c::Journal>();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto off=c::process(c::Entry::off523ED,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(off==c::Status::applied&&!allocation_probe::allocations&&writes->latest(cursor)==0x280000&&writes->latest(cursor+1)==-0x7d0000&&writes->latest(cursor+2)==0x3c0000&&writes->latest(cursor+3)==0&&writes->latest(0x29)==int(cursor+4)&&writes->latest(0xffffc2)==0x42&&r.r[0]==cursor+4&&r.m[0]==initial.m[1]);
 writes->clear();r=initial;assert(writes->stage(0x29,0x4ca7f));assert(c::process(c::Entry::off523ED,r,read,*writes)==c::Status::applied&&writes->latest(0x4ca7f)==0x280000&&writes->latest(cursor)==-0x7d0000&&writes->latest(0x29)==int(cursor+3));
 writes->clear();r=initial;set(c::Space::x,0x482be,-1);memory.erase(*bus::key(c::Space::y,0x48466));assert(c::process(c::Entry::off523ED,r,read,*writes)==c::Status::applied&&!writes->size()&&r.b==-c::I(0x800000)*0x1000000&&r.y0==0);
 r=initial;memory.erase(*bus::key(c::Space::y,0x48467));assert(c::process(c::Entry::off523ED,r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());
 set(c::Space::x,0x482be,0);set(c::Space::y,0x48467,0);set(c::Space::y,0x48466,0);set(c::Space::x,0x48137,0x70000);set(c::Space::y,0x481a8,0);r=initial;
 assert(c::process(c::Entry::first523F0,r,read,*writes)==c::Status::applied&&!writes->size()&&r.y1==0x70000&&r.a==0);
 set(c::Space::y,0x481a8,1);set(c::Space::y,0x482ea,0x400000);set(c::Space::x,0x480cb,0x10000);r=initial;
 assert(c::process(c::Entry::first523F0,r,read,*writes)==c::Status::applied&&writes->latest(cursor)==0x1b0000&&writes->latest(cursor+1)==-0x4d0000&&writes->latest(cursor+2)==0x70000&&writes->latest(cursor+3)==0x400000);
 writes->clear();r=initial;memory.erase(0xffffc2);assert(c::process(c::Entry::on523EB,r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());set(c::Space::x,0xffffc2,0x40);
 while(writes->size()<writes->capacity()-2)assert(writes->stage(9,7));const auto retained=writes->size();assert(c::process(c::Entry::off523ED,r,read,*writes)==c::Status::capacity&&same(r,initial)&&writes->size()==retained&&writes->latest(9)==7);writes->clear();
 assert(c::process(c::Entry(0),r,read,*writes)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 std::cout<<"PASS native MIDI echo literal channel/controller output, real modulo wrap, provisional cursor, guarded parallel reads, early/late/capacity/input rollback and zero allocation\n";
}

#include "virion/ti2_canonical_program_supervisor.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace p=virion::ti2::canonical_program_supervisor;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory;
 const auto seed=[&](p::Space area,unsigned at,int value){memory[*virion::ti2::canonical_bus::key(area,at)]=value;};
 for(unsigned geometry=0;geometry<8;++geometry)for(unsigned field=0;field<7;++field)seed(p::Space::y,0x4f000+geometry*8+field,int(field+1));
 seed(p::Space::y,0x2b,7);seed(p::Space::y,0x48,8);seed(p::Space::x,0x73000,0xf60);seed(p::Space::x,0x1f88,0x73000);seed(p::Space::x,0x1f8a,0x78000);
 seed(p::Space::x,0x1f7e,0x20000);seed(p::Space::x,0x1f7f,0x30000);seed(p::Space::x,0x1f84,19);seed(p::Space::x,0x1f86,0x700000);
 seed(p::Space::x,0x5524a,0);seed(p::Space::y,0x55247,0x4a000);seed(p::Space::x,0x55249,0);
 seed(p::Space::x,0x53b03,0x76000);seed(p::Space::x,0x53b04,0x76002);seed(p::Space::x,0x53b06,0x100);seed(p::Space::x,0x76000,0x77000);seed(p::Space::x,0x76001,0x100);
 seed(p::Space::x,0x1f67,0x73000);seed(p::Space::x,0x1f68,1);
 unsigned missing=0xffffffffu;const auto read=[&](p::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<int>{}:found->second;};
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,128>;Journal writes;p::Reject calls;p::Registers initial;initial.m.fill(0xffffff);initial.r[3]=0x73000;initial.r[7]=0x4a010;initial.a=p::I(0x20000)*0x1000000;initial.b=p::I(0x30000)*0x1000000;auto r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=p::process(0x543d0,r,read,writes,calls);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes.latest(0x1f7f)==0x20000&&writes.latest(0x1f84)==20);
 writes.clear();r=initial;r.a=p::I(0x30000)*0x1000000;assert(p::process(0x543d0,r,read,writes,calls)&&writes.latest(0x1f7f)==0x30000&&!writes.latest(0x1f84));
 writes.clear();r=initial;r.a=p::I(0x10000)*0x1000000;assert(p::process(0x543d0,r,read,writes,calls)&&writes.latest(0x1f86)==0&&writes.latest(0x100002b)==7&&writes.latest(0x100002a)==3);
 // The signed LT following SUB uses N xor V, including a wide shift that
 // crosses bit55. This is a declared arithmetic fixture, not a host geometry.
 for(unsigned i=0;i<7;++i)seed(p::Space::y,0x4ee70+i,int(i+1));seed(p::Space::y,0x2b,-50);writes.clear();r=initial;r.a=p::I(0x10000)*0x1000000;
 assert(p::process(0x543d0,r,read,writes,calls)&&writes.latest(0x1f86)==-0x800000);seed(p::Space::y,0x2b,7);
 writes.clear();r=initial;r.b=p::I(0x50000)*0x1000000;assert(p::process(0x543d0,r,read,writes,calls)&&writes.latest(0x1f7f)==0x40000&&writes.latest(0x1f88)==0x77002&&writes.latest(0x77002)==0xf60&&writes.latest(0x1f8a)==0x77000&&writes.latest(0x53b06)==0xfd);
 // Zero copies no graph words; the actual existing destination terminator
 // still determines the subsequent work return in this declared entry fixture.
 writes.clear();r=initial;r.b=p::I(0x50000)*0x1000000;seed(p::Space::x,0x1f68,0);seed(p::Space::x,0x77002,0xf60);
 assert(p::process(0x543d0,r,read,writes,calls)&&!writes.latest(0x77002)&&writes.latest(0x53b06)==0xfe);seed(p::Space::x,0x1f68,1);
 writes.clear();r=initial;r.b=p::I(0x50000)*0x1000000;const auto allocationInput=r;missing=0x73000;assert(p::process(0x543d0,r,read,writes,calls).status==p::Status::missingWord&&same(r,allocationInput)&&!writes.size());missing=0xffffffffu;
 // Fail after the graph return, while restoring the original geometry.
 writes.clear();r=initial;r.a=p::I(0x10000)*0x1000000;const auto first=r;missing=0x4f038;assert(p::process(0x543d0,r,read,writes,calls).status==p::Status::missingWord&&same(r,first)&&!writes.size());missing=0xffffffffu;
 writes.clear();r=initial;seed(p::Space::x,0x1f7f,0x50000);assert(p::process(0xf51,r,read,writes,calls)&&writes.latest(0x1f88)==0x77002);
 writes.clear();r=initial;for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x80000+i,int(i)));assert(p::process(0x543d0,r,read,writes,calls).status==p::Status::capacity&&same(r,initial)&&writes.size()==writes.capacity());
 std::cout<<"PASS native work transitions, linked graph allocation, real work dispatch, geometry restoration, atomic rollback and zero allocation\n";
}

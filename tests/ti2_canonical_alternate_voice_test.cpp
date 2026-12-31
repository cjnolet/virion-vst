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
 const auto x=p::Space::x,y=p::Space::y;
 for(unsigned i=0;i<0x15;++i)seed(x,0x75000+i,0);
 seed(x,0x75000,0x70000);seed(x,0x75004,0x75000);seed(x,0x75007,0x20000);seed(x,0x75008,0x20000);seed(x,0x7500f,0x400000);seed(x,0x75010,-1);seed(x,0x75011,0x73000);seed(x,0x75013,0x78000);
 for(unsigned i=0;i<7;++i)seed(y,0x4f000+i,0);seed(y,0x4f002,4);
 seed(x,0x1f6f,0);seed(x,0x1f47,0);seed(x,0x1f70,1);seed(x,0x1f3e,1);seed(x,0x1f44,0x75000);seed(x,0x1f52,0);
 seed(x,0x73000,0xf60);seed(y,0x29,0);seed(y,0x48,0);seed(x,0x543ce,0);seed(x,0x5413a,0x100000);seed(x,0x54140,2);seed(x,0x54b6f,3);
 seed(x,0x5524a,0);seed(y,0x55247,0x4a000);seed(x,0x55249,0);seed(y,0x16,1);seed(y,0x28,4);seed(x,0x548de,0);seed(x,0x1f59,0);
 unsigned missing=0xffffffffu;const auto read=[&](p::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<int>{}:found->second;};
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,256>;Journal writes;p::Reject calls;p::Registers initial;initial.m.fill(0xffffff);initial.r[7]=0x4a810;auto r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=p::process(0xe8e,r,read,writes,calls);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes.latest(0x75012)==4&&writes.latest(0x1f52)==4&&writes.latest(0x54b6f)==5&&writes.latest(0x1f44)==0x75000);
 writes.clear();r=initial;missing=0x548de;assert(p::process(0xe8e,r,read,writes,calls).status==p::Status::missingWord&&same(r,initial)&&!writes.size());missing=0xffffffffu;
 writes.clear();r=initial;seed(x,0x1f3e,0);assert(p::process(0xe8e,r,read,writes,calls)&&writes.latest(0x1f52)==4&&!writes.latest(0x1f58));seed(x,0x1f3e,1);
 writes.clear();r=initial;for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x80000+i,int(i)));assert(p::process(0xe8e,r,read,writes,calls).status==p::Status::capacity&&same(r,initial)&&writes.size()==writes.capacity());
 std::cout<<"PASS native alternate voice work/load/save/tail composition, zero-work path, atomic late failure and zero allocations\n";
}

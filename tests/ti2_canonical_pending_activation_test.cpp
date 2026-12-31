#include "virion/ti2_canonical_pending_activation.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace p=virion::ti2::canonical_pending_activation;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory;
 const auto seed=[&](p::Space area,unsigned at,int value){memory[*virion::ti2::canonical_bus::key(area,at)]=value;};const auto x=p::Space::x,y=p::Space::y;
 for(unsigned i=0;i<0x15;++i)seed(x,0x75000+i,0);
 seed(x,0x75000,0x70000);seed(x,0x75007,0x40000);seed(x,0x75008,0x70000);seed(x,0x75012,0);
 seed(x,0x548d8,0);seed(x,0x1f5b,0x10000);seed(x,0x548d4,0x300000);seed(x,0x54144,0);seed(x,0x54142,0);seed(x,0x548db,0);seed(x,0x55248,0);seed(x,0x545fc,0);seed(x,0x548cf,0);seed(x,0x548d5,0);
 seed(x,0x1f47,0x75000);seed(x,0x1f46,0x75000);seed(x,0x54141,1);seed(x,0x55865,1024);seed(x,0x1f52,1500);seed(x,0x1f44,0);seed(x,0x1f3e,0);seed(x,0x1f40,0);seed(y,0x4a,0x400000);seed(y,0x4b,0x200000);
 unsigned missing=0xffffffffu;const auto read=[&](p::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<int>{}:found->second;};
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,128>;Journal writes;p::Registers initial;initial.m.fill(0xffffff);auto r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto immediate=p::process(r,read,writes);allocation_probe::trackAllocations=false;
 assert(immediate==p::Status::applied&&!allocation_probe::allocations&&writes.latest(0x1f47)==0&&writes.latest(0x54141)==0&&writes.latest(0x1f3e)==1&&writes.latest(0x1f40)==0x10000&&writes.latest(0x75008)==0x50000&&writes.latest(0x75012)==1524&&writes.latest(0x1f44)==0x75000);
 writes.clear();r=initial;seed(x,0x1f44,0x76000);seed(x,0x76003,0x76000);seed(x,0x76004,0x76000);
 assert(p::process(r,read,writes)==p::Status::applied&&writes.latest(0x1f44)==0x75000&&writes.latest(0x76003)==0x75000&&writes.latest(0x76004)==0x75000&&writes.latest(0x75003)==0x76000&&writes.latest(0x75004)==0x76000);seed(x,0x1f44,0);
 writes.clear();r=initial;missing=0x100004b;assert(p::process(r,read,writes)==p::Status::missingWord&&same(r,initial)&&!writes.size());missing=0xffffffffu;
 writes.clear();r=initial;seed(x,0x75012,1024+64*1024);assert(p::process(r,read,writes)==p::Status::applied&&writes.latest(0x75008)==0x50000&&writes.latest(0x75012)==28&&writes.latest(0x1f40)==0x10000&&writes.latest(0x548d8)==0x2000&&!writes.latest(0x548db));
 assert(!writes.latest(0x100004a)&&!writes.latest(0x100004b));
 writes.clear();r=initial;seed(x,0x75012,1024+2048*1024);assert(p::process(r,read,writes)==p::Status::applied&&writes.latest(0x75012)==1500&&!writes.latest(0x100004a));
 writes.clear();r=initial;seed(x,0x55248,0x7f0000);assert(p::process(r,read,writes)==p::Status::applied&&!writes.size());seed(x,0x55248,0);
 writes.clear();r=initial;for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x80000+i,int(i)));assert(p::process(r,read,writes)==p::Status::capacity&&same(r,initial)&&writes.size()==writes.capacity());
 std::cout<<"PASS native pending admission, original jitter and timestamp placement, active-list links, budget deferral, atomic rollback and zero allocation\n";
}

#include "virion/ti2_canonical_program_supervisor.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace c=virion::ti2::canonical_special_audio;
namespace p=virion::ti2::canonical_program_supervisor;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory;
 const auto seed=[&](c::Space s,unsigned at,int value){memory[*virion::ti2::canonical_bus::key(s,at)]=value;};
 const auto x=c::Space::x,y=c::Space::y;
 seed(x,0x55247,0x70000);seed(x,0x54139,0);seed(y,0x26,1);seed(y,0x22,4);
 seed(x,0x1f50,0x71000);seed(x,0x1f51,0x71010);seed(x,0x1f3c,3);seed(x,0x1f49,5);seed(x,0x1f48,-7);seed(x,0x1f3e,1);seed(y,0x28,4);
 for(unsigned at=0x71000;at<0x71020;++at)seed(y,at,int(at&31)+1);
 unsigned missing=0xffffffffu;
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(s,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<int>{}:found->second;};
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,128>;Journal writes;
 c::Registers initial;initial.m.fill(0xffffff);auto r=initial;
 missing=0x1f49;assert(c::process(0x53e14,r,read,writes)==c::Status::missingWord&&same(r,initial)&&!writes.size());missing=0xffffffffu;
 for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x80000+i,int(i)));
 assert(c::process(0x53e14,r,read,writes)==c::Status::capacity&&same(r,initial)&&writes.size()==writes.capacity());writes.clear();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=c::process(0x53e14,r,read,writes);allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&writes.latest(0x1f49)==-7&&writes.latest(0x1f57)==0x18000);
 assert(writes.latest(0x70004)==1&&writes.latest(0x70024)==2&&writes.latest(0x70044)==3&&writes.latest(0x70064)==4);
 assert(writes.latest(0x71000)==0&&writes.latest(0x71013)==0);
 const auto returned=r;const auto count=writes.size();assert(c::process(0,r,read,writes)==c::Status::unsupportedEntry&&same(r,returned)&&writes.size()==count);
 writes.clear();seed(x,0x1f3e,0);assert(c::process(0x53e14,r,read,writes)==c::Status::applied&&writes.latest(0x1f49)==1);
 writes.clear();seed(x,0x1f49,4);assert(c::process(0x53e14,r,read,writes)==c::Status::applied&&writes.latest(0x1f49)==0);
 // Ordinary-mode DO zero skips only its loop: prefetched stereo outputs
 // remain, and the independently supplied clear count still runs.
 writes.clear();seed(y,0x26,0);r=initial;assert(c::process(0x53e14,r,read,writes)==c::Status::applied&&writes.latest(0x70004)==1&&writes.latest(0x70024)==2&&!writes.latest(0x70044)&&writes.latest(0x71000)==0);
 writes.clear();seed(y,0x22,0);assert(c::process(0x53e14,r,read,writes)==c::Status::applied&&!writes.latest(0x71000));seed(y,0x22,4);seed(y,0x26,1);
 // Upper count bits survive, even when the low16 bits are zero. A pure-RAM
 // latest-write journal keeps the deliberately long circular fixture bounded.
 dsp_lab::runtime::LatestWriteJournal<int,unsigned,128> wide;r=initial;r.m[0]=0x7f;r.m[6]=0x1f;seed(y,0x26,0x10000);seed(y,0x22,0);
 assert(c::process(0x53e14,r,read,wide)==c::Status::applied&&wide.latest(0x70044)==31&&wide.latest(0x70064)==32&&wide.latest(0x70054)==15);
 seed(y,0x22,4);seed(y,0x26,1);
 // The supervisor dispatches the real special owner without a Calls stub.
 seed(x,0x55c5e,17);seed(y,0x29,0);seed(y,0x48,7);seed(x,0x53c5d,0x70000);seed(x,0x54132,0x70000);
 for(unsigned i=0;i<7;++i)seed(y,0x4f000+i,0);
 seed(y,0x4f002,4);seed(y,0x4f006,1);p::Reject calls;r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=p::process(0xe65,r,read,writes,calls);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes.latest(0x5ccaa)==17&&writes.latest(0x1f57)==0x18000);
 writes.clear();r=initial;missing=0x1f49;const auto rejected=p::process(0xe65,r,read,writes,calls);assert(rejected.status==p::Status::missingWord&&same(r,initial)&&!writes.size());
 std::cout<<"PASS native special audio owner, counter branches, stereo transfer, source clearing, ordinary-mode zero-count behavior, supervisor dispatch, atomic rollback and zero allocation\n";
}

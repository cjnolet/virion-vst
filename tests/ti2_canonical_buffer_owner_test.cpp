#include "virion/ti2_canonical_buffer_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_buffer_owner;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory;
 const auto seed=[&](c::Space area,unsigned at,int value){memory[virion::ti2::wave_cache::key(area,at)]=value;};const auto x=c::Space::x,y=c::Space::y;
 seed(x,0x55248,0);seed(x,0x5cc3e,0x70000);seed(x,0x5cc40,0x77000);seed(x,0x5cc41,0x77600);
 seed(x,1,0);seed(x,0x54131,0x70000);seed(x,0x54133,0x70100);seed(x,0x70001,0x70100);seed(x,0x70006,2);seed(x,0x1f39,0);seed(x,0x1f3e,10);seed(x,0x1f50,0x78000);seed(x,0x1f51,0x78600);
 for(unsigned i=0;i<0xc02;++i){seed(y,0x1000+i,int(1000+i));seed(x,0x78000+i,int(0x200000+i));}
 unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::wave_cache::key(area,at);if(key==missing)return {};const auto found=memory.find(key);return found==memory.end()?std::optional<int>{}:found->second;};
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,8192>;auto writes=std::make_unique<Journal>();c::Registers initial;initial.m.fill(0xffffff);auto r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=c::process(c::Entry::service5CC42,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(result==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x5cc3e)==0x70100&&writes->latest(0x1f50)==0x1000&&writes->latest(0x1f51)==0x1600);
 assert(writes->latest(0x70019)==0x77000&&writes->latest(0x70018)==0x77600&&writes->latest(0x77000)==1000&&writes->latest(0x77bff)==1000+0xbff);
 assert(writes->latest(0x1001000)==0x200000&&writes->latest(0x1001bff)==0x200bff&&r.r[6]==0x1c00&&r.r[0]==0x78c02);
 writes->clear();r=initial;missing=0x78c01;assert(c::process(c::Entry::service5CC42,r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());missing=0xffffffffu;
 writes->clear();r=initial;seed(x,0x55248,0x400000);assert(c::process(c::Entry::service5CC42,r,read,*writes)==c::Status::applied&&!writes->size());seed(x,0x55248,0);
 writes->clear();r=initial;dsp_lab::runtime::FixedWriteJournal<int,unsigned,16> small;assert(c::process(c::Entry::service5CC42,r,read,small)==c::Status::capacity&&same(r,initial)&&!small.size());
 writes->clear();r=initial;seed(x,0x54132,0x70000);assert(c::process(c::Entry::clear5CC9F,r,read,*writes)==c::Status::applied&&writes->latest(0x5cc3e)==0&&writes->latest(0x5cc3f)==0);
 std::cout<<"PASS native buffer owner selection and swap, exact source spans/prefetch, load gate, atomic late missing/capacity rollback and zero allocations\n";
}

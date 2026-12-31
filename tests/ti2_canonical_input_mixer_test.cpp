#include "virion/ti2_canonical_input_mixer.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_input_mixer;namespace cm=virion::ti2::canonical_memory;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto seed=[&](cm::Area a,unsigned at,int v){assert(memory.write(a,at,v)==cm::Status::applied);};
 for(unsigned at=0x75000;at<0x75500;++at)seed(cm::Area::x,at,int((at&31)*0x1000));
 for(auto pair:std::array<std::array<unsigned,2>,10>{{{{0x75000,0x75100}},{{0x75001,0x75200}},{{0x75002,0}},{{0x75003,0x75300}},{{0x75004,0}},{{0x75005,0x101}},{{0x75100,0x55435}},{{0x75101,0x75400}},{{0x75102,0x75201}},{{0x75103,0}}}})seed(cm::Area::x,pair[0],int(pair[1]));
 seed(cm::Area::x,0x75200,0x400000);seed(cm::Area::x,0x75201,0x400000);
 for(auto pair:std::array<std::array<unsigned,2>,5>{{{{0x16,1}},{{0x20,3}},{{0x24,7}},{{0x26,3}},{{0x27,0}}}})seed(cm::Area::y,pair[0],int(pair[1]));
 unsigned missing=0xffffffffu;const auto read=[&](c::Space s,unsigned at)->std::optional<int>{return at==missing?std::nullopt:memory.read(s,at);};
 c::Registers initial;initial.m.fill(0xffffff);initial.r[3]=0x75000;auto q=initial;
 using Journal=dsp_lab::runtime::IndexedWriteJournal<c::Word,unsigned,128>;Journal writes;
 missing=0x75200;assert(c::process(0x55395,q,read,writes)==c::Status::missingWord&&same(q,initial)&&!writes.size());missing=0xffffffffu;
 for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x80000+i,int(i)));
 assert(c::process(0x55395,q,read,writes)==c::Status::capacity&&same(q,initial)&&writes.size()==writes.capacity());writes.clear();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=c::process(0x55395,q,read,writes);allocation_probe::trackAllocations=false;
 assert(result==c::Status::applied&&!allocation_probe::allocations&&writes.size()>8&&writes.latest(0x75004)==0x200000);
 const auto before=q;const auto count=writes.size();assert(c::process(0,q,read,writes)==c::Status::unsupportedEntry&&same(q,before)&&writes.size()==count);
 std::cout<<"PASS native input mixer retained RAM, active gain ramp, atomic missing/capacity/entry rollback and zero allocations\n";
}

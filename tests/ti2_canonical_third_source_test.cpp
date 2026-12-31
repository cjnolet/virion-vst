#include "virion/ti2_canonical_third_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace t=virion::ti2::canonical_third;
int main(){
 for(unsigned mode:{0u,1u,2u,3u,4u}){
  std::map<unsigned,int> bank;const auto seed=[&](t::Space space,unsigned at,int value){bank[virion::ti2::wave_cache::key(space,at)]=value;};
  seed(t::Space::x,0,0x72040);seed(t::Space::y,0,0x721a9);seed(t::Space::x,2,0x50);seed(t::Space::y,2,0x45c80);
  seed(t::Space::x,0x72031,int(mode*65536));seed(t::Space::y,0x7219a,0x200000);seed(t::Space::x,0x7203f,0x200000);seed(t::Space::y,0x721a9,0x200000);
  seed(t::Space::x,0x72033,0x40082);seed(t::Space::y,0x7219c,0x10000);seed(t::Space::y,0x721ad,0x40082);seed(t::Space::y,0x721ae,0x10000);
  seed(t::Space::y,0x55fd9,64);seed(t::Space::y,0x55fda,6);seed(t::Space::y,0x46a70,1);seed(t::Space::y,0x46a6e,0x30000);
  const auto read=[&](t::Space space,unsigned at)->std::optional<int>{if(at>0xbffff)return {};const auto p=bank.find(virion::ti2::wave_cache::key(space,at));return p==bank.end()?0:p->second;}; // explicit synthetic fixture
  const auto code=[](unsigned)->std::optional<int>{return 0;};
  virion::ti2::canonical_primary::WordContext context;context.modifiers.fill(0xffffff);context.modifiers[6]=63;context.alternateN6=2;
  t::Journal writes;t::Result result;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto status=t::process(context,read,code,writes,result);allocation_probe::trackAllocations=false;
  assert(status==t::Status::applied&&!allocation_probe::allocations&&result.executed==bool(mode));
  if(!mode){assert(!writes.size());continue;}assert(result.frames==64);
  const auto absent=[](t::Space,unsigned)->std::optional<int>{return {};};writes.clear();result.frames=999;
  assert(t::process(context,absent,code,writes,result)==t::Status::missingWord&&!writes.size()&&result.frames==999);
  const auto noCode=[](unsigned)->std::optional<int>{return {};};assert(t::process(context,read,noCode,writes,result)==t::Status::missingWord&&!writes.size()&&result.frames==999);
  for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));assert(t::process(context,read,code,writes,result)==t::Status::capacity&&writes.size()==8192&&result.frames==999);
 }
 std::cout<<"PASS third-source skip/slave/saw/spectral, allocation-free processing and atomic missing/code/capacity failures\n";
}

#include "virion/ti2_canonical_voice_noise.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace v=virion::ti2::canonical_voice_noise;
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto same=[](const v::Registers&a,const v::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(auto entry:{v::Entry::excitation,v::Entry::mix,v::Entry::generate,v::Entry::configure,v::Entry::begin,v::Entry::next,v::Entry::external})for(unsigned route=0;route<5;++route){
  // Explicit synthetic zero-filled memory; this fixture policy is never used
  // by production canonical readers. External X/Y aliases use physical keys.
  std::map<unsigned,v::Word> bank;const auto seed=[&](v::Space s,unsigned at,int value){bank[virion::ti2::wave_cache::key(s,at)]=value;};
  seed(v::Space::x,0,0x72040);seed(v::Space::y,0,0x721a9);seed(v::Space::x,2,0x50);seed(v::Space::y,2,0x45c80);
  seed(v::Space::x,0x72053,route?0x200000:0);seed(v::Space::y,0x721bc,route==1?0x400000:route%2?0x600000:0x200000);
  seed(v::Space::x,0x72060,route==3?0x50201:0xa92);seed(v::Space::x,0x72049,route==4?0x6bc:0x700);
  seed(v::Space::x,0x45c8c,0x200000);seed(v::Space::y,0x45c8d,route?route%2?-0x10000:0x10000:0);
  seed(v::Space::y,0x16,1);seed(v::Space::y,0x55fda,6);seed(v::Space::y,0x56267,9);seed(v::Space::y,0x28,64);seed(v::Space::y,0x29,6);seed(v::Space::y,0x4856c,64);seed(v::Space::y,0x4856d,63);
  seed(v::Space::y,0x55fd9,64);seed(v::Space::y,0x4856e,32);
  for(unsigned i=0;i<64;++i){seed(v::Space::x,0x4c000+i,(int(i)-32)*12345);seed(v::Space::y,0xc00+i,(int(i)-32)*54321);}
  v::Registers initial;initial.r={{0x45c80,0x72040,0x4c000,0,0x721a9,0,0xc00,0}};initial.m.fill(0xffffff);initial.m[6]=63;
  unsigned reads=0,failAt=0;const auto read=[&](v::Space s,unsigned at)->std::optional<int>{if(++reads==failAt||at>0xbffff)return {};const auto p=bank.find(virion::ti2::wave_cache::key(s,at));return p==bank.end()?0:p->second;};
  auto q=initial;v::Journal writes;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(v::process(entry,q,read,writes,advance)==v::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  const auto total=reads;auto expected=q;auto stored=writes;
  for(unsigned at:{1u,(total+1)/2,total}){q=initial;writes.clear();reads=0;failAt=at;assert(v::process(entry,q,read,writes,advance)==v::Status::missingWord&&same(q,initial)&&!writes.size());}
  failAt=0;reads=0;q=initial;writes.clear();assert(v::process(entry,q,read,writes,advance)==v::Status::applied&&same(q,expected)&&writes.size()==stored.size());
  for(std::size_t i=0;i<writes.size();++i)assert(writes.at(i)->address==stored.at(i)->address&&writes.at(i)->value==stored.at(i)->value);
  if(stored.size()){q=initial;writes.clear();for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));assert(v::process(entry,q,read,writes,advance)==v::Status::capacity&&same(q,initial)&&writes.size()==8192);}
 }
 v::Registers q;v::Journal writes;const auto absent=[](v::Space,unsigned)->std::optional<int>{return {};};
 assert(v::process(v::Entry(0),q,absent,writes,advance)==v::Status::unsupportedEntry&&!writes.size());
 const auto invalidQuality=[](v::Space s,unsigned at)->std::optional<int>{if(s==v::Space::y&&at==0x55fda)return -1;if(s==v::Space::y&&at==0x56267)return 9;return 1;};
 const auto original=q;assert(v::process(v::Entry::configure,q,invalidQuality,writes,advance)==v::Status::invalidCount&&same(q,original)&&!writes.size());
 std::cout<<"PASS canonical excitation, white/colored/shared noise routes, actual histories, zero allocations and missing-word/capacity rollback/retry\n";
}

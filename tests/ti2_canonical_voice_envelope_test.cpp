#include "virion/ti2_canonical_voice_envelope.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace v=virion::ti2::canonical_voice_envelope;
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto same=[](const v::Registers&a,const v::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(auto entry:{v::Entry::envelope,v::Entry::filter,v::Entry::controls})for(unsigned route=0;route<8;++route){
  std::map<unsigned,int> bank;const auto seed=[&](v::Space s,unsigned at,int value){bank[virion::ti2::wave_cache::key(s,at)]=value;};
  seed(v::Space::x,0,0x72040);seed(v::Space::y,0,0x721a9);seed(v::Space::x,2,0x50);seed(v::Space::y,0x4856b,2);
  seed(v::Space::y,0x721db,route?int(0x80000|(route<<20)):0);
  for(unsigned i=0;i<4;++i){seed(v::Space::x,0x50+i*3,0x200000);seed(v::Space::x,0x51+i*3,0x72000+i*2);seed(v::Space::x,0x72000+i*2,0x10000);seed(v::Space::y,0x72169+i*2,0x7fffff);}
  v::Registers initial;initial.r={{0x50,0x72040,0,0,0x721a9,0,0,0}};initial.m.fill(0xffffff);
  unsigned reads=0,failAt=0;
  // Explicit synthetic zero-filled fixture; production reads never inherit it.
  const auto read=[&](v::Space s,unsigned at)->std::optional<int>{if(++reads==failAt||at>0xbffff)return {};auto p=bank.find(virion::ti2::wave_cache::key(s,at));return p==bank.end()?0:p->second;};
  auto q=initial;v::Journal writes;v::Result result;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(v::process(entry,q,read,writes,result,advance)==v::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  assert(result.nextEntry==(entry==v::Entry::controls?0x564a1u:0u));const auto total=reads;auto expected=q;auto stored=writes;
  for(unsigned at:{1u,(total+1)/2,total}){q=initial;writes.clear();reads=0;failAt=at;v::Result untouched{17};assert(v::process(entry,q,read,writes,untouched,advance)==v::Status::missingWord&&same(q,initial)&&!writes.size()&&untouched.nextEntry==17);}
  failAt=0;reads=0;q=initial;writes.clear();assert(v::process(entry,q,read,writes,result,advance)==v::Status::applied&&same(q,expected)&&writes.size()==stored.size());
  for(std::size_t i=0;i<writes.size();++i)assert(writes.at(i)->address==stored.at(i)->address&&writes.at(i)->value==stored.at(i)->value);
  if(stored.size()){q=initial;writes.clear();for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));v::Result untouched{19};assert(v::process(entry,q,read,writes,untouched,advance)==v::Status::capacity&&same(q,initial)&&writes.size()==8192&&untouched.nextEntry==19);}
 }
 v::Registers q;v::Journal writes;v::Result result{23};const auto absent=[](v::Space,unsigned)->std::optional<int>{return {};};
 assert(v::process(v::Entry(0),q,absent,writes,result,advance)==v::Status::unsupportedEntry&&result.nextEntry==23);
 q.r[0]=0x50;q.m.fill(0xffffff);const auto original=q;
 const auto invalidShift=[](v::Space s,unsigned at)->std::optional<int>{if(s==v::Space::y&&at==0x4856b)return 8;if(s==v::Space::x&&at==0x51)return 0x2000;return 0;};
 assert(v::process(v::Entry::envelope,q,invalidShift,writes,result,advance)==v::Status::invalidCount&&same(q,original)&&!writes.size()&&result.nextEntry==23);
 const auto blocked=[](unsigned,int,unsigned)->std::optional<unsigned>{return {};};
 assert(v::process(v::Entry::envelope,q,absent,writes,result,blocked)==v::Status::invalidAddress&&same(q,original)&&!writes.size()&&result.nextEntry==23);
 std::cout<<"PASS canonical envelope/follower/control-prefix, zero allocations, failure/rollback/retry and capacity\n";
}

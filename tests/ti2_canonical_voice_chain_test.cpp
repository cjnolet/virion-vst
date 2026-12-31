#include "virion/ti2_canonical_voice_chain.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace v=virion::ti2::canonical_voice_chain;
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto same=[](const v::Registers&a,const v::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(auto entry:{v::Entry::preparedSource,v::Entry::firstPass,v::Entry::additionalPass}){
  v::Registers initial;initial.m.fill(0xffffff);initial.m[6]=63;initial.r[6]=0xc00;initial.n[6]=2;
  unsigned reads=0,failAt=0;
  // An explicitly authored zero-filled synthetic bank. Production reads are
  // supplied by the canonical owner and never inherit this fixture policy.
  const auto read=[&](v::Space s,unsigned at)->std::optional<v::Word>{
   if(++reads==failAt)return {};if(at>0xbffff)return {};
   if(s==v::Space::x){switch(at){case 0:return 0x72040;case 2:return 0x50;case 6:return 1;
    case 0x7205f:case 0x72061:return 0xa58;case 0x72060:return 0xa92;case 0x72062:return 0xaf1;case 0x72064:return 0x101;
    case 0x1f50:return 0x80000;case 0x1f51:return 0x82000;case 0x46d02:return 0xbe8;case 0x46d04:return 0xbf7;case 0x545fd:return 1;}}
   else{if(at>=0xc00&&at<0xc40)return int(at-0xc20)*12345;switch(at){case 0:return 0x721a9;case 2:return 0x45c80;case 0x721c8:case 0x721ca:return 0x46af4;
    case 0x4856c:return 64;case 0x4856d:return 63;case 0x4856e:return 32;case 0x4856f:return 6;case 0x55fda:return 6;case 0x55fd9:return 64;}}
   return 0;
  };
  auto q=initial;v::Journal writes;v::Result result;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(v::process(entry,q,read,writes,result,advance)==v::Status::applied);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&result.filtersExecuted&&result.nextEntry==0x56482&&writes.size());
  const auto total=reads;assert(total>100);auto expected=q;auto stored=writes;
  for(unsigned at:{1u,total/2,total}){
   q=initial;writes.clear();reads=0;failAt=at;v::Result untouched{17,true};
   assert(v::process(entry,q,read,writes,untouched,advance)==v::Status::missingWord&&same(q,initial)&&!writes.size()&&untouched.nextEntry==17&&untouched.filtersExecuted);
  }
  failAt=0;reads=0;q=initial;writes.clear();assert(v::process(entry,q,read,writes,result,advance)==v::Status::applied&&same(q,expected)&&writes.size()==stored.size());
  for(std::size_t i=0;i<writes.size();++i){assert(writes.at(i)->address==stored.at(i)->address&&writes.at(i)->value==stored.at(i)->value);}
  q=initial;writes.clear();assert(writes.stage(0x720d3,1)); // actual PART+93
  reads=0;assert(v::process(entry,q,read,writes,result,advance)==v::Status::applied&&!result.filtersExecuted&&result.nextEntry==0x56482);
  for(unsigned i=0;i<64;++i)assert(writes.latest(0xc00+i)==(int(i)-32)*12345);
  const auto bypassReads=reads;
  for(unsigned at:{1u,bypassReads/2,bypassReads}){
   q=initial;writes.clear();assert(writes.stage(0x720d3,1));reads=0;failAt=at;v::Result untouched{17,true};
   assert(v::process(entry,q,read,writes,untouched,advance)==v::Status::missingWord&&same(q,initial)&&writes.size()==1&&untouched.nextEntry==17&&untouched.filtersExecuted);
  }
  failAt=0;
  q=initial;writes.clear();assert(writes.stage(0x48570,1));assert(writes.stage(6,2));
  assert(v::process(entry,q,read,writes,result,advance)==v::Status::applied&&result.filtersExecuted&&result.nextEntry==(entry!=v::Entry::additionalPass?0x5645cu:0x5645du));
  q=initial;writes.clear();for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));const auto size=writes.size();v::Result untouched{19,false};
  assert(v::process(entry,q,read,writes,untouched,advance)==v::Status::capacity&&same(q,initial)&&writes.size()==size&&untouched.nextEntry==19);
 }
 v::Registers q;v::Journal j;v::Result out{23,false};const auto absent=[](v::Space,unsigned)->std::optional<int>{return {};};
 assert(v::process(v::Entry(0),q,absent,j,out,advance)==v::Status::unsupportedEntry&&out.nextEntry==23);
 std::cout<<"PASS native joined voice drive/filter/saturation/filter/output transaction, actual continuations, pending aliases, late failure/retry/capacity rollback and zero allocations; synthetic bank is explicit\n";
}

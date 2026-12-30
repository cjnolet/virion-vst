#include "virion/ti2_canonical_voice_saturation.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::canonical_filter;
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto same=[](const f::Registers&a,const f::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(unsigned callback:{0xb62u,0x50297u,0x502cdu,0x502e6u,0x50305u,0x50328u,0x50339u,0x5036du,0x50376u,0x5037fu,0x50388u}){
  f::Registers q;q.m.fill(0xffffff);q.n[6]=2;q.r[0]=0x100;q.r[1]=0x72040;q.r[4]=0x721a9;q.r[6]=0xc00;const auto initial=q;
  unsigned reads=0;const auto read=[&](f::Space space,unsigned at)->std::optional<f::Word>{++reads;
   if(space==f::Space::y){if(at==0x4856c)return 4;if(at==0x4856e)return 2;if(at==0x721a9+0x25)return 0x45b61;}
   else{if(at==2)return 0x100;if(at==0x72040+0x25)return 256;}
   return at<=0xbffff?std::optional<f::Word>(0):std::nullopt;
  };
  f::Journal journal;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=f::processVoiceSaturation(callback,q,read,journal,advance);allocation_probe::trackAllocations=false;
  assert(result==f::Status::applied&&!allocation_probe::allocations&&journal.size()&&reads);const auto total=reads;
  q=initial;journal.clear();reads=0;const auto late=[&](f::Space s,unsigned at)->std::optional<f::Word>{const auto v=read(s,at);return reads==total?std::nullopt:v;};
  assert(f::processVoiceSaturation(callback,q,late,journal,advance)==f::Status::missingWord&&same(q,initial)&&journal.size()==0);
  for(unsigned at=0;at<8192;++at)assert(journal.stage(0x90000+at,0));const auto size=journal.size();
  assert(f::processVoiceSaturation(callback,q,read,journal,advance)==f::Status::capacity&&same(q,initial)&&journal.size()==size);
 }
 f::Registers q;f::Journal journal;const auto missing=[](f::Space,unsigned)->std::optional<f::Word>{return {};};
 assert(f::dispatchVoiceSaturation(q,missing,journal,advance)==f::Status::missingWord&&journal.size()==0);
 assert(f::processVoiceSaturation(0x12345,q,missing,journal,advance)==f::Status::unsupportedEntry&&journal.size()==0);
 std::cout<<"PASS all canonical saturation pipelines noalloc, missing/late/capacity rollback, unknown dispatch\n";
}

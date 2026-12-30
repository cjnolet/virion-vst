#include "virion/ti2_canonical_classic_filter.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::canonical_filter;
int main(){
 f::Registers q;q.m.fill(0xffffff);q.r[0]=0x100;q.r[6]=0xc00;
 const auto address=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto read=[](f::Space s,unsigned at)->std::optional<f::Word>{
  if(s==f::Space::y){if(at==0x4856c)return 4;if(at==0x4856e)return 2;if(at==0xe)return 0x400000;}
  if((at>=0x100&&at<0x140)||(at>=0xb30&&at<0xb40)||(at>=0xbff&&at<=0xc10))return 0;
  return {};
 };
 f::Journal writes;const auto before=q;
 const auto missing=[](f::Space,unsigned)->std::optional<f::Word>{return {};};
 assert(f::processClassicFirstSource(0xa92,q,missing,writes,address)==f::Status::missingWord&&writes.size()==0&&q.r==before.r);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=f::processClassicFirstSource(0xac5,q,read,writes,address);allocation_probe::trackAllocations=false;
 assert(result==f::Status::applied&&!allocation_probe::allocations);
 auto copy=writes;assert(copy.stage(0x70000,17)&&!writes.latest(0x70000));
 writes.clear();q=before;const auto late=[&](f::Space s,unsigned at)->std::optional<f::Word>{if(at==0xc03)return {};return read(s,at);};
 assert(f::processClassicFirstSource(0x50201,q,late,writes,address)==f::Status::missingWord&&writes.size()==0&&q.r==before.r);
 assert(f::processClassicFirstSource(0x12345,q,read,writes,address)==f::Status::unsupportedEntry&&writes.size()==0);
 const auto same=[](const f::Registers&a,const f::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(unsigned which=0;which<2;++which){
  q=before;q.r[1]=0x72040;q.r[4]=0x721a9;writes.clear();const auto initial=q;
  unsigned reads=0;const auto complete=[&](f::Space space,unsigned at)->std::optional<f::Word>{++reads;
   if(space==f::Space::y){if(at==0x4856c)return 4;if(at==0x4856e)return 2;if(at==2)return 0x45c80;if(at==0x46acf)return 0x45c95;if(at==0x721a9+0x1f||at==0x721a9+0x21)return 0x46af4;if(at==0x721a9+0x20)return 0xb3a;}
   else{if(at==0x72040+0x1f||at==0x72040+0x21)return 0xa58;if(at==0x72040+0x20)return 0xa92;if(at==0x72040+0x22)return 0xaf1;}
   return at<=0xbffff?std::optional<f::Word>(0):std::nullopt;
  };
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto ok=which?f::processSecondFilter(q,complete,writes,address):f::processFirstFilter(q,complete,writes,address);allocation_probe::trackAllocations=false;
  assert(ok==f::Status::applied&&!allocation_probe::allocations&&reads&&writes.size());const auto total=reads;
  q=initial;writes.clear();reads=0;const auto lateRead=[&](f::Space space,unsigned at)->std::optional<f::Word>{const auto value=complete(space,at);return reads==total?std::nullopt:value;};
  const auto lateResult=which?f::processSecondFilter(q,lateRead,writes,address):f::processFirstFilter(q,lateRead,writes,address);assert(lateResult==f::Status::missingWord&&writes.size()==0&&same(q,initial));
  q=initial;writes.clear();for(unsigned at=0;at<8192;++at)assert(writes.stage(0x90000+at,0));const auto size=writes.size();
  const auto full=which?f::processSecondFilter(q,complete,writes,address):f::processFirstFilter(q,complete,writes,address);assert(full==f::Status::capacity&&writes.size()==size&&same(q,initial));
 }
 std::cout<<"PASS canonical classic filter staged state, noalloc, journal copy, complete service noalloc and missing/late/capacity/unknown rollback\n";
}

#include "virion/ti2_canonical_filter_voice.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::canonical_filter;
int main(){
 f::Registers q;q.m.fill(0xffffff);q.r[1]=q.r[4]=0x4000;q.r[6]=0xc00;q.y0=q.y1=0x200000;
 const auto address=[](unsigned at,int n,unsigned modifier)->std::optional<unsigned>{if(modifier!=0xffffff)return {};return(at+unsigned(n))&0xffffffu;};
 const auto read=[](f::Space s,unsigned at)->std::optional<f::Word>{
  if(s==f::Space::x){if(at==0x4020)return 0xa92;if(at==0x50177)return 0x565a00;if(at==0x50178)return 0x5e5a00;
   if(at==0x500b4)return 0x565a00;if(at==0x500b0||at==0x500b8||at==0x500bd)return 0;
  }else{if(at==0x401d)return 0x50000;if(at==0x4856c)return 4;if(at==0x4856e)return 2;
   if(at>=0x10&&at<=0x14)return 0;if(at>=0x3a&&at<=0x3e)return 0x100000;
   if(at==0x4a||at==0x4b)return 1;if(at>=0xc00&&at<=0xc08)return f::Word(at-0xc00);
  }return {};
 };
 f::Journal journal;assert(journal.stage(0x70000,17));
 auto before=q;const auto missing=[](f::Space,unsigned)->std::optional<f::Word>{return {};};
 assert(f::processMoogCore(q,missing,journal,address)==f::Status::missingWord&&journal.size()==1&&q.r==before.r&&q.a==before.a);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto result=f::processMoogCore(q,read,journal,address);
 allocation_probe::trackAllocations=false;assert(result==f::Status::applied&&!allocation_probe::allocations);
 assert(q.r[6]==0xc04&&q.r[2]==0xc04&&journal.latest(0xc00));
 auto copy=journal;assert(copy.stage(0xc00,44)&&journal.latest(0xc00)!=44);
 journal.clear();q=before;
 // A non-Split selector never reads source geometry or sample buffers.
 const auto selector=[&](f::Space s,unsigned at)->std::optional<f::Word>{if(at==0x4856c)return {};return read(s,at);};
 assert(f::selectMoogTap(q,selector,journal,address)==f::Status::applied&&journal.size()==4);
 assert(journal.latest(0x500b4)==0x565a00&&journal.latest(0x500b0)==0);
 journal.clear();q=before;q.r[0]=0x100;
 const auto full=[&](f::Space space,unsigned at)->std::optional<f::Word>{
  if(auto value=read(space,at))return value;
  if(space==f::Space::y){if(at==2)return 0x45c80;if(at==0x17)return 0x7fffff;
   if(at<0x40)return 0;if(at>=0x5a7c0&&at<=0x5baca)return 0x400000;
   if(at>=0x46ac9&&at<=0x46acf)return 0;if(at==0x4847a)return 0;
  }
  if(space==f::Space::x&&(at==0x484b7||(at>=0x100&&at<0x140)))return 0;
  if(at>=0x45c80&&at<0x45cc0)return 0;
  if(at>=0x3fc0&&at<0x4130)return 0;
  return {};
 };
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto fullResult=f::processMoog(q,full,journal,address);
 allocation_probe::trackAllocations=false;assert(fullResult==f::Status::applied&&!allocation_probe::allocations);
 journal.clear();q=before;q.r[0]=0x100;
 const auto missingCurve=[&](f::Space space,unsigned at)->std::optional<f::Word>{if(space==f::Space::y&&at>=0x5ba8a&&at<=0x5baca)return {};return full(space,at);};
 assert(f::processMoog(q,missingCurve,journal,address)==f::Status::missingWord&&journal.size()==0&&q.r[6]==before.r[6]);
 journal.clear();q=before;
 const auto late=[&](f::Space s,unsigned at)->std::optional<f::Word>{if(s==f::Space::y&&at==0xc03)return {};return read(s,at);};
 assert(f::processMoogCore(q,late,journal,address)==f::Status::missingWord&&journal.size()==0&&q.r==before.r&&q.a==before.a);
 while(journal.size()<journal.capacity()-1)assert(journal.stage(0x70000,17));q=before;
 assert(f::selectMoogTap(q,read,journal,address)==f::Status::capacity&&journal.size()==journal.capacity()-1&&q.r==before.r);
 std::cout<<"PASS canonical Moog sparse reads, actual tap stores, noalloc, journal copy and late/capacity rollback\n";
}

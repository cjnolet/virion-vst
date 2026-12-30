#include "virion/ti2_canonical_voice_output.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::canonical_filter;
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto same=[](const f::Registers&a,const f::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(unsigned kind=0;kind<3;++kind){
  f::Registers q;q.m.fill(0xffffff);q.n[6]=2;q.n[2]=0x24;q.r[0]=0x100;q.r[1]=0x72040;q.r[2]=0x45c80;q.r[4]=0x721a9;q.r[6]=0xc00;const auto initial=q;
  unsigned reads=0;const auto read=[&](f::Space s,unsigned at)->std::optional<f::Word>{++reads;
   if(s==f::Space::y){if(at==0x4856c)return 4;if(at==0x4856d)return 3;if(at==0x4856f)return 2;if(at==0x55fda)return 2;if(at==0)return 0x721a9;if(at==2)return 0x45c80;}
   else{if(at==0)return 0x72040;if(at==2)return 0x100;if(at==0x72040+0x23)return 1;if(at==0x72040+0x20)return 0x50201;if(at==0x1f50)return 0x80000;if(at==0x1f51)return 0x82000;if(at==0x46d02)return 0xbe8;if(at==0x46d04)return 0xbf7;if(at==0x545fd)return 1;}
   return at<=0xbffff?std::optional<f::Word>(0):std::nullopt;
  };
  const auto call=[&](f::Registers&regs,const auto& input,f::Journal&journal){return kind==0?f::processVoiceDrive(regs,input,journal,advance):kind==1?f::processVoiceOutput(regs,input,journal,advance):f::processVoiceOutputVector(regs,input,journal,advance);};
  f::Journal journal;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=call(q,read,journal);allocation_probe::trackAllocations=false;
  assert(result==f::Status::applied&&!allocation_probe::allocations&&journal.size()&&reads);const auto total=reads;
  q=initial;journal.clear();reads=0;const auto late=[&](f::Space s,unsigned at)->std::optional<f::Word>{const auto v=read(s,at);return reads==total?std::nullopt:v;};
  assert(call(q,late,journal)==f::Status::missingWord&&same(q,initial)&&journal.size()==0);
  for(unsigned at=0;at<8192;++at)assert(journal.stage(0x90000+at,0));const auto size=journal.size();
  assert(call(q,read,journal)==f::Status::capacity&&same(q,initial)&&journal.size()==size);
  if(kind){journal.clear();const auto bad=[&](f::Space s,unsigned at)->std::optional<f::Word>{if(s==f::Space::x&&at==0x46d02)return 0x12345;return read(s,at);};assert(call(q,bad,journal)==f::Status::unsupportedEntry&&same(q,initial)&&journal.size()==0);}
 }
 std::cout<<"PASS complete canonical drive/output/Split noalloc, missing/late/capacity/continuation rollback\n";
}

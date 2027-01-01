#include "virion/ti2_canonical_builder_workspace.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace p=virion::ti2::canonical_builder_workspace;
namespace s=virion::ti2::canonical_startup;namespace cm=virion::ti2::canonical_memory;namespace wc=virion::ti2::wave_cache;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 // Explicit synthetic startup allocation, distinct from production defaults.
 s::Owner owner;assert(owner.freshOsTirusAllocation()==s::Status::applied);
 const cm::Seed seeds[]={{cm::Area::p,0xd0c,0x84},{cm::Area::p,0x53c3b,0x60f400},
  {cm::Area::x,0x53b03,0x53983},{cm::Area::x,0x53b04,0x53983},{cm::Area::x,0x53b05,0x53b03},
  {cm::Area::p,0x53c40,0x6f8bd},{cm::Area::p,0x53c43,0x50743},{cm::Area::y,0x16,1},
  {cm::Area::y,0x4d,-7},{cm::Area::x,0x57d08,65536}};
 assert(owner.load(seeds,std::size(seeds))==s::Status::applied&&owner.initializeHeap()==s::Status::applied);
 unsigned missing=0xffffffffu;const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(wc::key(area,at)==missing)return {};return owner.read(area,at);};
 p::Registers input;input.m.fill(0xffffff);input.r[3]=0x1234;auto r=input;auto writes=std::make_unique<p::Journal>();const auto total=owner.resourceManager()->free.total;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto status=p::process(p::Entry::initialize551CC,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(status==p::Status::applied&&!allocation_probe::allocations&&writes->latest(0x550a9)==0x10000&&writes->latest(0x57da3)==0xc00&&writes->latest(0x53b06)==total-4808&&writes->latest(0x1f8e)==writes->latest(0x57e30));
 const auto pools=*writes;r=input;writes->clear();missing=0x53b06;assert(p::process(p::Entry::initialize551CC,r,read,*writes)==p::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,3> tiny;r=input;assert(p::process(p::Entry::initialize551CC,r,read,tiny)==p::Status::capacity&&same(r,input)&&!tiny.size());
 assert(owner.publish(pools)==s::Status::applied);r=input;writes->clear();assert(p::process(p::Entry::initialize551CC,r,read,*writes)==p::Status::applied&&writes->latest(0x1f8d)==owner.read(p::Space::x,0x1f8c)&&!writes->latest(0x53b06));
 missing=0x54dba;r=input;writes->clear();assert(p::process(p::Entry::reset5520D,r,read,*writes)==p::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffffu;
 auto scratch=std::make_unique<p::ReleaseScratch>();auto output=std::make_unique<p::ReleaseResult>();p::ReleaseCursor cursor;cursor.registers=input;
 output->cursor.phase=p::ReleasePhase::pool200;output->plan.writes.stage(0x101,7);missing=0x100004d;
 assert(p::releaseStep(read,*owner.resourceManager(),cursor,*scratch,*output)==wc::Status::missingWord&&output->cursor.phase==p::ReleasePhase::pool200&&output->plan.writes.latest(0x101)==7&&owner.read(p::Space::x,0x550a9)==0x10000);missing=0xffffffffu;
 unsigned steps=0;std::optional<virion::ti2::resource_completion::DmaToken> token;
 while(cursor.phase!=p::ReleasePhase::done){
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto released=p::releaseStep(read,*owner.resourceManager(),cursor,*scratch,*output);allocation_probe::trackAllocations=false;
  assert(released==wc::Status::applied&&!allocation_probe::allocations);
  if(!steps){assert(output->commands.size()==4&&output->plan.writes.latest(0x550a9)==0);token=output->plan.manager.dma.token();assert(token);}
  else assert(!output->commands.size()&&output->plan.manager.dma.token()->issue==token->issue);
  assert(owner.publish(output->plan)==s::Status::applied);cursor=output->cursor;++steps;
 }
 assert(steps==5&&owner.resourceManager()->free.total==total-4808&&owner.resourceManager()->dma.token()->issue==token->issue&&owner.read(p::Space::x,0x550a9)==0);
 assert(p::releaseStep(read,*owner.resourceManager(),cursor,*scratch,*output)==wc::Status::invalidInput);
 cursor={input,p::ReleasePhase::begin};assert(p::releaseStep(read,*owner.resourceManager(),cursor,*scratch,*output)==wc::Status::applied&&output->cursor.phase==p::ReleasePhase::done&&!output->commands.size()&&!output->plan.writes.size()&&output->plan.manager.dma.token()->issue==token->issue);
 std::cout<<"PASS native builder workspace real high allocations/reset, no allocations, late/capacity rollback and staged five-resource CPU return retaining genuine queued DMA ownership without IRQ admission\n";
}

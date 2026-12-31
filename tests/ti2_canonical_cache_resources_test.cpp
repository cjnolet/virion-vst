#include "virion/ti2_canonical_cache_resources.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>

namespace c=virion::ti2::canonical_cache_resources;
namespace s=virion::ti2::canonical_startup;
namespace cm=virion::ti2::canonical_memory;
namespace wc=virion::ti2::wave_cache;
static bool same(const c::Registers& a,const c::Registers& b) {
 return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
}
int main() {
 // Explicit synthetic startup fixture; no production register/resource defaults.
 s::Owner owner;assert(owner.freshOsTirusAllocation()==s::Status::applied);
 const cm::Seed seeds[]={{cm::Area::p,0xd0c,0x84},{cm::Area::p,0x53c3b,0x60f400},
  {cm::Area::x,0x53b03,0x53983},{cm::Area::x,0x53b04,0x53983},{cm::Area::x,0x53b05,0x53b03},
  {cm::Area::p,0x53c40,0x6f8bd},{cm::Area::p,0x53c43,0x50743},{cm::Area::y,0x16,1},
  {cm::Area::y,0x4d,-7},{cm::Area::x,0x57d08,65536}};
 assert(owner.load(seeds,std::size(seeds))==s::Status::applied&&owner.initializeHeap()==s::Status::applied);
 const auto readX=[&](unsigned at){return owner.read(cm::Area::x,at);};
 const auto writable=[&](unsigned at){return owner.writable(at);};
 virion::ti2::source_bindings::Journal prior;
 const auto payload=s::allocateRaw(64,readX,writable,prior);assert(payload);
 unsigned missing=0xffffffffu;
 const auto read=[&](wc::Space area,unsigned at)->std::optional<int>{if(wc::key(area,at)==missing)return {};return owner.read(area,at);};
 c::Registers input;input.m.fill(0xffffff);input.r[3]=0x1234;input.y0=64;input.y1=*payload;
 using Journal=virion::ti2::canonical_release::Journal;
 auto cpu=std::make_unique<Journal>();auto plan=std::make_unique<wc::Plan>();
 plan->writes.stage(0x101,7);cpu->stage(0x102,8);auto r=input;
 // The CPU prefix itself can finish before the resource owner discovers this
 // missing source word. Neither output nor the caller's registers may commit.
 missing=0x100004d;
 assert(c::release(r,read,*owner.resourceManager(),prior,*plan,*cpu)==c::Status::missingWord);
 assert(same(r,input)&&plan->writes.size()==1&&plan->writes.latest(0x101)==7&&cpu->size()==1&&cpu->latest(0x102)==8);
 missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> tiny;tiny.stage(0x102,8);
 assert(c::release(r,read,*owner.resourceManager(),prior,*plan,tiny)==c::Status::capacity&&same(r,input)&&tiny.size()==1&&tiny.latest(0x102)==8&&plan->writes.latest(0x101)==7);
 auto detached=*owner.resourceManager();detached.dma.pendingBlock=unsigned(*payload);detached.dma.issue=1;
 assert(c::release(r,read,detached,prior,*plan,*cpu)==c::Status::invalidInput&&same(r,input)&&cpu->latest(0x102)==8);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto released=c::release(r,read,*owner.resourceManager(),prior,*plan,*cpu);
 allocation_probe::trackAllocations=false;
 assert(released==c::Status::applied&&!allocation_probe::allocations&&r.r[3]==input.r[3]);
 const auto first=unsigned(*payload);const auto token=plan->manager.dma.token();
 assert(token&&token->block==first&&token->issue&&plan->manager.dma.destination==first+64&&plan->manager.dma.counter==61);
 assert(cpu->latest(0xffffef)==0x4d&&cpu->latest(0xffffee)==int(first+2)&&cpu->latest(0xffffed)==61&&cpu->latest(0xffffec)==wc::Word(dsp_lab::sign_extend(0xd802c1,24)));
 assert(plan->writes.latest(0x53b0b)==int(first)&&plan->writes.latest(first+2)==-7&&!owner.resourceManager()->dma.token()&&owner.read(cm::Area::x,first)==-7);
 assert(owner.publish(*plan)==s::Status::applied&&owner.resourceManager()->dma.token()->issue==token->issue&&owner.read(cm::Area::x,first)==64);
 // Publication retains the queued owner. CPU return does not admit its IRQ.
 assert(owner.read(cm::Area::x,0x53b09)==int(first)&&owner.read(cm::Area::x,0x53b0b)==int(first));
 std::cout<<"PASS native canonical/resource release composition, full CPU command trace, real DMA issue retention, pending allocation forwarding, atomic late/capacity/owner rejection and zero allocations\n";
}

#include "virion/ti2_canonical_cache_service.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>

namespace c=virion::ti2::canonical_cache_service;
namespace s=virion::ti2::canonical_startup;
namespace cm=virion::ti2::canonical_memory;
namespace wc=virion::ti2::wave_cache;
int main() {
 // Explicit synthetic startup/budget fixture, independent of firmware tables.
 s::Owner owner;assert(owner.freshOsTirusAllocation()==s::Status::applied);
 const cm::Seed seeds[]={{cm::Area::p,0xd0c,0x84},{cm::Area::p,0x53c3b,0x60f400},
  {cm::Area::x,0x53b03,0x53983},{cm::Area::x,0x53b04,0x53983},{cm::Area::x,0x53b05,0x53b03},
  {cm::Area::p,0x53c40,0x6f8bd},{cm::Area::p,0x53c43,0x50743},{cm::Area::y,0x16,1},
  {cm::Area::y,0x4d,-7},{cm::Area::x,0x57d08,65536},{cm::Area::y,0x5fbd1,2},
  {cm::Area::y,0x5fba9,0},{cm::Area::y,0x5fba8,0},{cm::Area::x,0x55249,0},
  {cm::Area::x,0x5524a,0},{cm::Area::y,0x55247,0}};
 assert(owner.load(seeds,std::size(seeds))==s::Status::applied&&owner.initializeHeap()==s::Status::applied);
 unsigned missing=0xffffffffu;
 const auto read=[&](wc::Space area,unsigned at)->std::optional<int>{if(wc::key(area,at)==missing)return {};return owner.read(area,at);};
 c::Registers actual;actual.m.fill(0xffffff);actual.r[3]=0x1234;actual.r[7]=0x800;
 const auto initial=c::begin(actual,0x300);assert(initial);
 auto bad=actual;bad.m[0]=0;assert(!c::begin(bad,0x300)&&!c::begin(actual,0x202c00));
 auto scratch=std::make_unique<c::Scratch>();auto result=std::make_unique<c::Result>();
 result->cursor.phase=c::Phase::done;result->plan.writes.stage(0x101,7);result->commands.stage(0xffffec,8);
 missing=0x53b05;
 assert(c::step(read,*owner.resourceManager(),*initial,0x800,*scratch,*result)==c::Status::missingWord);
 assert(result->cursor.phase==c::Phase::done&&result->plan.writes.latest(0x101)==7&&result->commands.latest(0xffffec)==8&&owner.read(cm::Area::y,0x5fbd1)==2);
 missing=0xffffffffu;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto aged=c::step(read,*owner.resourceManager(),*initial,0x800,*scratch,*result);
 allocation_probe::trackAllocations=false;
 assert(aged==c::Status::applied&&!allocation_probe::allocations&&result->cursor.phase==c::Phase::entryBudget&&!result->commands.size()&&!result->frame);
 assert(owner.publish(result->plan)==s::Status::applied&&owner.read(cm::Area::y,0x5fbd1)==1);
 const auto budget=result->cursor;
 assert(c::step(read,*owner.resourceManager(),budget,0x800,*scratch,*result)==c::Status::applied&&result->cursor.phase==c::Phase::done&&result->cursor.completion==c::Completion::idle);
 assert(owner.publish(result->plan)==s::Status::applied);
 assert(c::step(read,*owner.resourceManager(),result->cursor,0x800,*scratch,*result)==c::Status::invalidInput);
 const auto readX=[&](unsigned at){return owner.read(cm::Area::x,at);};
 const auto writable=[&](unsigned at){return owner.writable(at);};
 virion::ti2::source_bindings::Journal prior;
 const auto payload=s::allocateRaw(64,readX,writable,prior);assert(payload);
 prior.stage(0x5ff2c,*payload);prior.stage(unsigned(*payload),0);prior.stage(unsigned(*payload)+1,64);
 assert(owner.publish(prior)==s::Status::applied);
 auto row=*initial;row.phase=c::Phase::ageRow;row.registers.a=wc::I(0x5ff2c)*0x1000000;
 result->cursor.phase=c::Phase::done;result->plan.writes.clear();result->plan.writes.stage(0x101,7);
 missing=0x100004d;
 assert(c::step(read,*owner.resourceManager(),row,0x800,*scratch,*result)==c::Status::missingWord&&result->cursor.phase==c::Phase::done&&result->plan.writes.latest(0x101)==7&&owner.read(cm::Area::x,0x5ff2c)==*payload);
 missing=0xffffffffu;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto expired=c::step(read,*owner.resourceManager(),row,0x800,*scratch,*result);
 allocation_probe::trackAllocations=false;
 assert(expired==c::Status::applied&&!allocation_probe::allocations&&result->cursor.phase==c::Phase::ageRow&&result->cursor.registers.a==wc::I(0x5ff2e)*0x1000000&&result->commands.size()==4);
 const auto token=result->plan.manager.dma.token();assert(token&&token->block==unsigned(*payload)&&token->issue);
 assert(owner.read(cm::Area::x,0x5ff2c)==*payload&&owner.publish(result->plan)==s::Status::applied&&owner.read(cm::Area::x,0x5ff2c)==0);
 assert(owner.resourceManager()->dma.token()->issue==token->issue&&owner.read(cm::Area::x,0x53b0b)==*payload);
 std::cout<<"PASS staged native cache service, actual budget/aging context, composed resource issue/commands, late prefix rollback, owner-preserving publication, mode/done rejection and zero allocations\n";
}

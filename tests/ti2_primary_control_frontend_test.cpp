#include "virion/ti2_primary_control_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::primary_control;namespace p=virion::ti2::primary_word;
namespace q=virion::ti2::quality_owner;namespace pc=virion::ti2::part_control;
static pc::PartSnapshot part(){
 pc::PartSnapshot p;p.originalR1=0x70040;
 p.x[0x40+9]=0x685;p.y[0x40-1]=-0x800000;
 p.x[0x40]=p.y[0x40]=0x200000;
 p.x[0x40+4]=p.y[0x40+4]=int((0x40082+512)*16);
 p.x[0x40+5]=p.y[0x40+5]=1024;
 p.x[0x40-0xc]=0x10000;return p;
}
static p::Globals globals(){p::Globals g;g.y46A45[0x46a5c - 0x46a45]=64;g.y46A45[0x46a5d - 0x46a45]=1;return g;}
static virion::ti2::OscillatorTables tables(){
 virion::ti2::OscillatorTables t;t.hasClassic=t.hasClassicPitch=true;t.classicPitchPowers.fill(0x400000);t.classicPitchShape.fill(0x200000);
 for(unsigned i=0;i<1024;++i)t.classicSamples.push_back(int(i*8192)-0x400000);return t;
}
static q::Resources qualityResource(){q::Resources r;for(auto& p:r.profiles){p.count=1;p.rows[0]={0,0x101,0x7fffff};}r.instructions={{{{1,2,3}},{{4,5,6}}}};return r;}
int main(){
 auto t=tables();const auto resource=p::Resources::bind(t,{{0x555555,0x469e0,0xffff,0x600000,0x46a04,18}});assert(resource);
 for(unsigned exponent=6;exponent<=9;++exponent){
  auto authored=part();virion::ti2::source_owner::Sources sources;sources.words={{100,200,300,400,500,600,700}};
  pc::PhysicalWorkingCopy physical;physical.x[0x26]=0x430000;physical.y[0x26]=0x12345;physical.x[0x27]=0x32000;physical.y[0x27]=0x100;
  physical.x[0x28]=0xf0000;physical.y[0x28]=0x100000;physical.x[0x2e]=0x3c0000;
  physical.x[0x17]=0x700000;physical.y[0x17]=0x200000;physical.x[0x18]=0x400000;physical.y[0x18]=0x200000;physical.x[0x1a]=0x300000;physical.y[0x1a]=0x100000;
  physical.y[0x23]=0x100000;
  const auto initial=physical;
  p::Cache cache;auto g=globals();f::Scratch scratch;f::Inputs in;in.exponent55FDA=exponent;in.frames55FD9=1u<<exponent;
  f::Result result;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(f::prepare(authored,sources,physical,cache,g,scratch,in,result)==f::Status::applied);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  assert(result.dirtyPitch&&physical.x[0x26]!=initial.x[0x26]&&physical.y[0x26]!=0);
  assert(g.y46A45[0x46a50 - 0x46a45]==0x559&&g.y46A45[0x46a51 - 0x46a45]==0x584);
  assert(cache.x[4]==authored.readX(4)&&cache.y[3]==authored.readX(5));
  assert(scratch.x566B2[0x11]==0x10000&&scratch.y34==2);
  std::array<int,512> expected;expected.fill(123);p::Result vr;
  assert(p::process(*resource,p::Physical::row(physical.x,physical.y),cache,g,result.visit,expected,vr)==p::Status::applied);
  q::Physical core;virion::ti2::oscillator_init::Physical other;pc::Expanded expanded;expanded.at(0x12)=789;
  core.x26=initial.x[0x26];core.x18=initial.x[0x18];other.y18=initial.y[0x18];other.x17=initial.x[0x17];other.x1A=initial.x[0x1a];other.y23=initial.y[0x23];
  other.y26=initial.y[0x26];other.x27=initial.x[0x27];other.y27=initial.y[0x27];other.x28=initial.x[0x28];other.y28=initial.y[0x28];
  virion::ti2::oscillator_init::Voice voice{&core,&other,&expanded};auto more=p::additionalFromRows(initial.x,initial.y);assert(more);
  f::Additional controls{0,0,initial.x[0x2e],0,0};p::Cache cc;auto gg=globals();f::Scratch ss;
  auto qr=qualityResource();q::State quality;quality.unitY16=1;quality.exponentY2B=int(exponent);quality.spanY2A=1<<exponent;quality.code=qr.instructions[0];
  for(unsigned i=0;i<5;++i)quality.y46A5A[i]=gg.y46A45[0x46a5a - 0x46a45+i];
  std::array<int,512> actual;actual.fill(123);f::SourceResult sr;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(f::process(*resource,authored,sources,voice,*more,controls,cc,gg,ss,qr,quality,in,actual,sr)==f::SourceStatus::applied);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  assert(actual==expected&&cc.x==cache.x&&cc.y==cache.y&&gg.y46A45==g.y46A45);
  assert(core.x26==physical.x[0x26]&&other.y26==physical.y[0x26]&&other.x29==physical.x[0x29]);
  assert(expanded.at(0x12)==789&&quality.y46A5A[2]==int(in.frames55FD9));
  // Failure after the frontend has run must roll back all canonical owners.
  const auto oldCore=core;const auto oldOther=other;const auto oldMore=more->cells;const auto oldControl=controls;
  const auto oldCanonicalCache=cc;const auto oldCanonicalGlobals=gg;const auto oldCanonicalScratch=ss;const auto oldOutput=actual;
  p::Resources missingResource;
  assert(f::process(missingResource,authored,sources,voice,*more,controls,cc,gg,ss,qr,quality,in,actual,sr)==f::SourceStatus::vectorUnavailable);
  assert(core.x26==oldCore.x26&&core.x18==oldCore.x18&&other.y26==oldOther.y26&&other.x29==oldOther.x29);
  assert(more->cells==oldMore&&controls.x2A==oldControl.x2A&&controls.y2A==oldControl.y2A&&cc.x==oldCanonicalCache.x&&cc.y==oldCanonicalCache.y);
  assert(gg.y46A45==oldCanonicalGlobals.y46A45&&ss.x566B2==oldCanonicalScratch.x566B2&&actual==oldOutput);
  // Exercise actual ordinary→alternate and retained alternate control epochs and a late
  // missing rate after the complete prefix, preserving every typed owner.
  auto transitionedPhysical=initial;auto transitionedCache=p::Cache{};auto transitionedGlobals=globals();auto transitionedScratch=f::Scratch{};
  auto preference=in;preference.qualityX4816D=1;transitionedGlobals.rateX48167=0x600000;
  f::Result transitioned;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto alternatePrefix=f::prepare(authored,sources,transitionedPhysical,transitionedCache,transitionedGlobals,transitionedScratch,preference,transitioned);
  const auto alternateVector=p::process(*resource,p::Physical::row(transitionedPhysical.x,transitionedPhysical.y),transitionedCache,transitionedGlobals,transitioned.visit,actual,vr);
  allocation_probe::trackAllocations=false;
  assert(alternatePrefix==f::Status::applied&&alternateVector==p::Status::applied&&!allocation_probe::allocations);
  assert(transitioned.visit.qualityCode==q::OscillatorCode::alternate);
  const auto rateState=transitionedPhysical;const auto rateCache=transitionedCache;const auto rateOutput=actual;
  transitionedGlobals.rateX48167.reset();
  assert(p::process(*resource,p::Physical::row(transitionedPhysical.x,transitionedPhysical.y),transitionedCache,transitionedGlobals,transitioned.visit,actual,vr)==p::Status::missingResource);
  assert(transitionedPhysical.x==rateState.x&&transitionedPhysical.y==rateState.y&&transitionedCache.x==rateCache.x&&transitionedCache.y==rateCache.y&&actual==rateOutput);
  transitionedGlobals.rateX48167=0x600000;preference.qualityX4816D=0;
  assert(f::prepare(authored,sources,transitionedPhysical,transitionedCache,transitionedGlobals,transitionedScratch,preference,transitioned,nullptr,q::OscillatorCode::alternate)==f::Status::applied);
  assert(transitioned.visit.qualityCode==q::OscillatorCode::alternate);
  const auto oldPhysical=physical;const auto oldCache=cache;const auto oldG=g;const auto oldScratch=scratch;
  auto bad=authored;bad.x[0x40+0x111]=1;
  assert(f::prepare(bad,sources,physical,cache,g,scratch,in,result)==f::Status::unsupportedModel);
  assert(physical.x==oldPhysical.x&&physical.y==oldPhysical.y&&cache.x==oldCache.x&&cache.y==oldCache.y&&g.y46A45==oldG.y46A45&&scratch.x566B2==oldScratch.x566B2);
  in.tuningX485A3=1;assert(f::prepare(authored,sources,physical,cache,g,scratch,in,result)==f::Status::unsupportedTuning);in.tuningX485A3=0;
  bad=authored;bad.x[0x40+0x127]=1;assert(f::prepare(bad,sources,physical,cache,g,scratch,in,result)==f::Status::unsupportedAdvanced);
  bad=authored;bad.x[0x40+9]=0x6bc;assert(f::prepare(bad,sources,physical,cache,g,scratch,in,result)==f::Status::noiseUnavailable);
  in.frames55FD9=65;assert(f::prepare(authored,sources,physical,cache,g,scratch,in,result)==f::Status::invalidInput);
 }
 std::cout<<"PASS primary control frontend: fractional live pitch, typed source production, canonical owner composition, rejection atomicity, spans64..512 and zero allocations\n";
}

#include "virion/ti2_primary_word_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace p=virion::ti2::primary_word;
namespace q=virion::ti2::quality_owner;
static virion::ti2::OscillatorTables tables(){
 virion::ti2::OscillatorTables t;t.hasClassic=t.hasClassicPitch=true;
 t.classicPitchPowers.fill(0x400000);t.classicPitchShape.fill(0x200000);
 for(unsigned i=0;i<1024;++i)t.classicSamples.push_back(int(i*8192)-0x400000);
 return t;
}
static q::Resources qualityResource(){
 q::Resources qr;for(unsigned i=0;i<3;++i){qr.profiles[i].count=1;qr.profiles[i].rows[0]={0,0x101,0x7fffff};}
 qr.instructions={{{{1,2,3}},{{4,5,6}}}};return qr;
}
static p::Globals globals(){
 p::Globals g;g.y46A45[0]=0x40000;g.y46A45[0x46a50 - 0x46a45]=0x54a;
 g.y46A45[0x46a51 - 0x46a45]=0x584;g.y46A45[0x46a53 - 0x46a45]=0x400000;
 g.y46A45[0x46a5c - 0x46a45]=64;g.y46A45[0x46a5d - 0x46a45]=1;
 return g;
}
int main(){
 const auto t=tables();constexpr std::array<int,6> descriptor{{0x555555,0x469e0,0xffff,0x600000,0x46a04,18}};
 const auto resource=p::Resources::bind(t,descriptor);assert(resource);
 auto wrong=descriptor;wrong[0]=0;assert(!p::Resources::bind(t,wrong));
 for(unsigned exponent=6;exponent<=9;++exponent)for(int mode:{-1,0,1})for(int initialize:{0,1})for(int coupling:{0x685,0x6a0,0x6aa})for(int sync:{0,1})for(int ring:{0,1}){
  std::array<int,50> x{},y{};p::Cache cache;p::Globals g=globals();g.y46A45[0x46a4f - 0x46a45]=initialize;g.y46A45[0x46a52 - 0x46a45]=1;g.y46A45[0x46a4d - 0x46a45]=sync;g.y46A45[0x46a4b - 0x46a45]=0x10000;g.xB1A=ring?0x10000:0;g.xB1B=0x200000;g.yB1A=0x200000;
  x[0x17]=0x700000;y[0x17]=0x200000;x[0x18]=0x400000;y[0x18]=0x200000;
  x[0x1a]=0x300000;y[0x1a]=0x100000;y[0x23]=0x100000;
  cache.x[4]=int((0x40082+512)*16);cache.y[3]=1024;cache.y[0]=0x7fffff;cache.y[4]=0x400000;cache.x[7]=int((0x40082+512)*16);cache.y[6]=1024;
  const auto oldX=x,oldY=y;const auto oldCache=cache;const auto oldGlobals=g;
  p::Visit visit{1u<<exponent,exponent,0xc00,1,q::OscillatorCode::ordinary};visit.partTargetYD=mode;visit.couplingMode=coupling;visit.ringModulation=ring!=0;
  std::array<int,512> output;output.fill(123);p::Result result;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(p::process(*resource,p::Physical::row(x,y),cache,g,visit,output,result)==p::Status::applied);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  assert(result.frames==(1u<<exponent)&&!result.silentGate);
  assert(g.y46A45[0x46a5c - 0x46a45]==int(1u<<exponent));
  for(unsigned i=1u<<exponent;i<512;++i)assert(output[i]==123);
  auto xx=oldX,yy=oldY;auto cc=oldCache;auto gg=oldGlobals;
  std::array<int,512> repeated;repeated.fill(123);p::Result rr;
  assert(p::process(*resource,p::Physical::row(xx,yy),cc,gg,visit,repeated,rr)==p::Status::applied);
  assert(xx==x&&yy==y&&cc.x==cache.x&&cc.y==cache.y&&repeated==output);
  q::Physical core;virion::ti2::oscillator_init::Physical other;
  core.x15=oldX[0x15];core.y15=oldY[0x15];core.x16=oldX[0x16];core.y16=oldY[0x16];core.x18=oldX[0x18];core.x23=oldX[0x23];
  other.x17=oldX[0x17];other.y18=oldY[0x18];other.x19=oldX[0x19];other.y19=oldY[0x19];other.x1A=oldX[0x1a];
  other.x1D=oldX[0x1d];other.x1E=oldX[0x1e];other.y1E=oldY[0x1e];other.y20=oldY[0x20];other.y23=oldY[0x23];
  core.x26=123;other.x27=456;virion::ti2::part_control::Expanded external;external.at(0x12)=789;
  virion::ti2::oscillator_init::Voice canonical{&core,&other,&external};
  auto additional=p::additionalFromRows(oldX,oldY);assert(additional);
  auto canonicalCache=oldCache;auto canonicalGlobals=oldGlobals;auto qr=qualityResource();
  q::State quality;quality.unitY16=1;quality.exponentY2B=int(exponent);quality.spanY2A=1<<exponent;quality.code=qr.instructions[0];
  for(unsigned i=0;i<5;++i)quality.y46A5A[i]=canonicalGlobals.y46A45[0x46a5a - 0x46a45+i];
  std::array<int,512> canonicalOutput;canonicalOutput.fill(123);p::Result canonicalResult;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(p::processSource(*resource,canonical,*additional,canonicalCache,canonicalGlobals,qr,quality,visit,canonicalOutput,canonicalResult)==p::Status::applied);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  assert(canonicalOutput==output&&canonicalCache.x==cache.x&&canonicalCache.y==cache.y&&canonicalGlobals.y46A45==g.y46A45);
  assert(core.x15==x[0x15]&&core.y15==y[0x15]&&core.x16==x[0x16]&&core.y16==y[0x16]&&core.x18==x[0x18]&&core.x23==x[0x23]);
  assert(other.x17==x[0x17]&&other.y18==y[0x18]&&other.x19==x[0x19]&&other.y19==y[0x19]&&other.x1A==x[0x1a]);
  assert(other.x1D==x[0x1d]&&other.x1E==x[0x1e]&&other.y1E==y[0x1e]&&other.y20==y[0x20]&&other.y23==y[0x23]);
  for(unsigned i=0;i<18;++i)assert(additional->cells[i]==(p::additionalY[i]?y[p::additionalOffsets[i]]:x[p::additionalOffsets[i]]));
  assert(core.x26==123&&other.x27==456&&external.at(0x12)==789&&quality.y46A5A[2]==int(visit.frames55FD9));
  const auto unchanged=output;const auto failureX=x,failureY=y;const auto failureCache=cache;const auto failureGlobals=g;
  auto bad=visit;bad.qualityCode.reset();
  assert(p::process(*resource,p::Physical::row(x,y),cache,g,bad,output,result)==p::Status::unsupportedQuality);
  assert(x==failureX&&y==failureY&&cache.x==failureCache.x&&cache.y==failureCache.y&&g.y46A45==failureGlobals.y46A45&&output==unchanged);
  bad=visit;bad.sourceR6=0xc01;assert(p::process(*resource,p::Physical::row(x,y),cache,g,bad,output,result)==p::Status::invalidInput);
 }
 // A real P4F7FF null gate clears the complete source vector while retaining
 // every physical/cache history; callback arming and graph count still run.
 std::array<int,50> x{},y{};p::Cache cache;auto g=globals();g.y46A45[14]=0;
 cache.x[4]=int((0x40082+512)*16);cache.y[3]=1024;
 p::Visit visit{128,7,0xc00,1,q::OscillatorCode::ordinary};
 std::array<int,512> output;output.fill(99);p::Result result;
 assert(p::process(*resource,p::Physical::row(x,y),cache,g,visit,output,result)==p::Status::applied&&result.silentGate);
 for(unsigned i=0;i<128;++i)assert(output[i]==0);
 assert(output[128]==99&&g.firstDeferredArmed&&g.y46A45[0x46a5c - 0x46a45]==128);
 // Canonical reference adapter shares quality/init source cells and publishes
 // the renderer's original C-count change into the same quality globals.
 auto qr=qualityResource();assert(qr.valid());
 q::State qs;qs.unitY16=1;qs.exponentY2B=7;qs.spanY2A=128;qs.code=qr.instructions[0];
 for(unsigned i=0;i<5;++i)qs.y46A5A[i]=g.y46A45[0x46a5a - 0x46a45+i];
 q::Physical shared;virion::ti2::oscillator_init::Physical extra;virion::ti2::part_control::Expanded expanded;
 virion::ti2::oscillator_init::Voice voice{&shared,&extra,&expanded};
 auto more=p::additionalFromRows(x,y);assert(more);
 assert(p::processSource(*resource,voice,*more,cache,g,qr,qs,visit,output,result)==p::Status::applied);
 assert(qs.y46A5A[2]==128&&shared.x26==0);
 auto badGlobals=g;badGlobals.y46A45[0x46a5c - 0x46a45]=64;
 assert(p::processSource(*resource,voice,*more,cache,badGlobals,qr,qs,visit,output,result)==p::Status::invalidInput);
 std::cout<<"PASS coupled internal FM/sync/ring owner: source vectors64..512, profiles, null gate, canonical references, atomic guards and zero allocations\n";
}

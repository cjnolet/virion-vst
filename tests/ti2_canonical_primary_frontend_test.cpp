#include "virion/ti2_canonical_primary_frontend.hpp"
#include "allocation_probe.hpp"
#include "virion/engine.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace c=virion::ti2::canonical_primary_frontend;
static virion::ti2_control_receivers::Metadata metadata(){
 using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> bytes{};
 const auto put=[&](unsigned at,unsigned v){for(unsigned i=0;i<4;++i)bytes[4*at+i]=std::uint8_t(v>>(8*i));};
 for(unsigned i=0;i<M::header.size();++i)put(i,M::header[i]);for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
 const auto result=M::parse(bytes.data(),bytes.size());assert(result);return *result;
}
int main(){
 for(bool noise:{false,true}){
  std::map<unsigned,int> bank;const auto seed=[&](c::Space s,unsigned at,int v){bank[virion::ti2::wave_cache::key(s,at)]=v;};
  seed(c::Space::x,0,0x72040);seed(c::Space::y,0,0x721a9);seed(c::Space::x,2,0x50);seed(c::Space::y,2,0x45c80);
  seed(c::Space::x,0x72049,noise?0x6bc:0x685);seed(c::Space::x,0x72040,0x200000);seed(c::Space::y,0x721a9,0x200000);seed(c::Space::y,0x721a8,-0x800000);
  seed(c::Space::x,0x76,0x30000);seed(c::Space::x,0x77,0x36000);seed(c::Space::y,0x77,0x600);seed(c::Space::x,0x78,0xf0000);seed(c::Space::y,0x78,0x100000);
  seed(c::Space::y,0x46a5c,64);seed(c::Space::y,0x46a5d,1);seed(c::Space::y,0x16,1);seed(c::Space::y,0x55fd9,64);seed(c::Space::y,0x55fda,6);seed(c::Space::y,0x4856e,32);
  unsigned reads=0,failAt=0;
  // Explicit synthetic zero-filled bank; production canonical reads reject gaps.
  const auto read=[&](c::Space s,unsigned at)->std::optional<int>{if(++reads==failAt||at>0xbffff)return {};const auto p=bank.find(virion::ti2::wave_cache::key(s,at));return p==bank.end()?0:p->second;};
  c::Journal writes;virion::ti2::primary_control::Result result;const auto code=virion::ti2::quality_owner::OscillatorCode::ordinary;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(c::process(code,read,writes,result)==c::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  const auto total=reads;auto stored=writes;assert(result.visit.frames55FD9==64);
  if(noise){assert(writes.latest(virion::ti2::wave_cache::key(c::Space::x,0xf))==64);assert(writes.latest(virion::ti2::wave_cache::key(c::Space::y,0xf))==32);assert(writes.latest(virion::ti2::wave_cache::key(c::Space::x,0xe))==32);}
  for(unsigned at:{1u,(total+1)/2,total}){reads=0;failAt=at;writes.clear();result.visit.frames55FD9=999;assert(c::process(code,read,writes,result)==c::Status::missingWord&&!writes.size()&&result.visit.frames55FD9==999);}
  failAt=0;reads=0;writes.clear();assert(c::process(code,read,writes,result)==c::Status::applied&&writes.size()==stored.size());
  for(std::size_t i=0;i<writes.size();++i)assert(writes.at(i)->address==stored.at(i)->address&&writes.at(i)->value==stored.at(i)->value);
  seed(c::Space::x,0x72060,0x50201);writes.clear();
  assert(c::process(code,read,writes,result)==c::Status::applied&&result.visit.splitSources&&writes.latest(virion::ti2::wave_cache::key(c::Space::y,0x46a52))==0x10000&&writes.latest(virion::ti2::wave_cache::key(c::Space::x,0x566c4))==0x50201);
  seed(c::Space::x,0x72060,0);
  namespace cc=virion::ti2::canonical_control;namespace mw=virion::ti2::matrix_words;
  cc::Resources resources;resources.sources.envelope.envelope.hasSustainSlope=true;resources.sources.lfo.waves={0x4f51a,0x334,0x4f4eb,0x4f525,0x4f549,0x4f55c};
  mw::Resources routes;for(auto& source:routes.sources)source={0x481c0,0x51dc0,false};
  auto engine=std::make_unique<virion::Engine>();virion::VirusSingle carrier;carrier.parameters[0]=12;
  assert(engine->configureFreshTI2CanonicalControls(resources,metadata(),0x72040,0x45c80,carrier,&routes));
  c::Journal engineWrites;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(engine->serviceTI2CanonicalPrimaryFrontend(code,read,engineWrites,result)==c::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&engineWrites.size()==stored.size());
  for(std::size_t i=0;i<stored.size();++i)assert(engineWrites.at(i)->address==stored.at(i)->address&&engineWrites.at(i)->value==stored.at(i)->value);
  for(unsigned lane=0;lane<4;++lane){seed(c::Space::x,0x50+3*lane,0x200000);seed(c::Space::x,0x51+3*lane,0x72000+2*lane);seed(c::Space::x,0x72000+2*lane,0x10000);seed(c::Space::y,0x72169+2*lane,0x7fffff);}
  for(unsigned lane=0;lane<3;++lane){seed(c::Space::x,0x72019+8*lane,0x10000);seed(c::Space::x,0x7201a+8*lane,0x4f51a);seed(c::Space::y,0x72182+8*lane,0x400000);seed(c::Space::x,0x5c+3*lane,0x80000);}
  seed(c::Space::y,0x4856b,2);seed(c::Space::y,0x62,0x400000);
  virion::ti2::canonical_voice_controls::Registers input;input.m.fill(0xffffff);input.r[6]=0xc00;
  const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
  virion::Engine::TI2CanonicalPrimaryPreparation prepared;engineWrites.clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(engine->prepareTI2CanonicalPrimarySource(input,code,read,engineWrites,prepared,advance)==c::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&prepared.primary.visit.frames55FD9==64);
  const auto missingNoise=[&](c::Space s,unsigned at)->std::optional<int>{if(s==c::Space::x&&at==0x4c000)return {};return read(s,at);};engineWrites.clear();prepared.primary.visit.frames55FD9=999;
  assert(engine->prepareTI2CanonicalPrimarySource(input,code,missingNoise,engineWrites,prepared,advance)==c::Status::missingWord&&!engineWrites.size()&&prepared.primary.visit.frames55FD9==999);
  seed(c::Space::y,0x7225b,1); // actual Ypart+B2 cache-replay gate
  seed(c::Space::x,0x72040,0);seed(c::Space::y,0x721a9,0); // explicit synthetic silent source
  input.m[6]=63;input.n[6]=2;engineWrites.clear();virion::Engine::TI2CanonicalPrimaryVector vector;
  const auto readCode=[](unsigned)->std::optional<int>{return 0;};
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(engine->renderTI2CanonicalPrimarySource(input,code,read,readCode,engineWrites,vector,advance)==c::Status::applied);allocation_probe::trackAllocations=false;
  assert(!allocation_probe::allocations&&vector.preparation.cache.restored&&vector.source.silent&&vector.source.frames==64);
  for(unsigned i=0;i<64;++i)assert(engineWrites.latest(virion::ti2::wave_cache::key(c::Space::y,0xc00+i))==0);
  // A mixed or dual-advanced program publishes its real descriptors at the
  // control boundary. Only the mixed pair executes the ordinary vector.
  for(const bool dual:{false,true}){
   seed(c::Space::x,0x72167,0x10000);
   seed(c::Space::y,0x722d0,dual?0x20000:0);
   engineWrites.clear();
   assert(engine->prepareTI2CanonicalPrimarySource(input,code,read,engineWrites,prepared,advance)==c::Status::applied);
   assert(prepared.primary.ordinarySources==(dual?0:1));
   assert(engineWrites.latest(virion::ti2::wave_cache::key(c::Space::y,0x34))==(dual?0:1));
   engineWrites.clear();vector.source.frames=999;
   const auto status=engine->renderTI2CanonicalPrimarySource(input,code,read,readCode,engineWrites,vector,advance);
   if(dual)assert(status==c::Status::vectorUnavailable&&!engineWrites.size()&&vector.source.frames==999);
   else {
    assert(status==c::Status::applied&&vector.source.frames==64&&engineWrites.size());
    seed(c::Space::x,0x72060,0x50201);
    engineWrites.clear();vector.source.frames=999;
    assert(engine->renderTI2CanonicalPrimarySource(input,code,read,readCode,engineWrites,vector,advance)==c::Status::applied);
    assert(vector.preparation.primary.splitRouting&&!vector.preparation.primary.visit.splitSources&&vector.source.frames==64);
    for(unsigned i=0;i<64;++i)assert(!engineWrites.latest(0xc00+i));
    const auto missingSplitCode=[](unsigned at)->std::optional<int>{if(at==0x712)return {};return 0;};
    engineWrites.clear();vector.source.frames=999;
    assert(engine->renderTI2CanonicalPrimarySource(input,code,read,missingSplitCode,engineWrites,vector,advance)==c::Status::missingWord);
    assert(!engineWrites.size()&&vector.source.frames==999);
    seed(c::Space::x,0x72060,0);
   }
   // P72F updates its Alternate code words together with the geometry.
   // Both a mixed vector and an admitted dual-compiled pair must retain
   // those three words for the next supervisor visit.
   namespace quality=virion::ti2::canonical_quality;
   seed(c::Space::x,0x4816d,1);seed(c::Space::x,0x48167,0x400000);
   for(unsigned i=0;i<quality::oscillatorCodeCells.size();++i)
    seed(c::Space::x,quality::oscillatorCodeTemplates[1][i],int(i+1));
   engineWrites.clear();vector.source.frames=999;
   assert(engine->renderTI2CanonicalPrimarySource(input,code,read,readCode,engineWrites,vector,advance,dual)==c::Status::applied);
   assert(vector.preparation.primary.visit.qualityCode==virion::ti2::quality_owner::OscillatorCode::alternate);
   assert(vector.source.frames==(dual?0u:64u));
   for(unsigned i=0;i<quality::oscillatorCodeCells.size();++i)
    assert(engineWrites.latest((2u<<24)|quality::oscillatorCodeCells[i])==int(i+1));
   const auto missingQualityWord=[&](c::Space space,unsigned at)->std::optional<int>{
    if(space==c::Space::x&&at==quality::oscillatorCodeTemplates[1][2])return {};
    return read(space,at);
   };
   engineWrites.clear();vector.source.frames=999;
   assert(engine->renderTI2CanonicalPrimarySource(input,code,missingQualityWord,readCode,engineWrites,vector,advance,dual)==c::Status::missingWord);
   assert(!engineWrites.size()&&vector.source.frames==999);
   seed(c::Space::x,0x4816d,0);
  }
  seed(c::Space::x,0x72167,0);
  seed(c::Space::y,0x722d0,0);
  const auto missingCode=[](unsigned at)->std::optional<int>{if(at==0x5a7)return {};return 0;};
  engineWrites.clear();vector.source.frames=999;assert(engine->renderTI2CanonicalPrimarySource(input,code,read,missingCode,engineWrites,vector,advance)==c::Status::missingWord&&!engineWrites.size()&&vector.source.frames==999);
  namespace graph=virion::ti2::canonical_voice_graph;
  seed(c::Space::y,0x22,64);seed(c::Space::y,0x20,6);seed(c::Space::y,0x56267,5);seed(c::Space::x,0x1f8b,0x50);seed(c::Space::x,0x7b,0x45c80);
  seed(c::Space::x,0x76000,0x56421);seed(c::Space::x,0x76001,0x1ef2);seed(c::Space::x,0x720d3,1);
  seed(c::Space::x,0x1f50,0x80000);seed(c::Space::x,0x1f51,0x82000);seed(c::Space::x,0x46d02,0xbe8);seed(c::Space::x,0x46d04,0xbf7);
  seed(c::Space::y,0x55247,0x4a000);
  auto running=input;running.r[3]=0x76000;running.r[7]=0x4a800;running.m[6]=0xffffff;graph::Result continuation;continuation.nextEntry=0x563dd;engineWrites.clear();
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  unsigned steps=0;while(!continuation.returned&&steps++<16){assert(engine->stepTI2CanonicalVoiceGraph(graph::Entry(continuation.nextEntry),code,running,read,readCode,engineWrites,continuation,advance)==graph::Status::applied);}
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&continuation.returned&&continuation.nextEntry==0x1ef2&&steps==6);
  assert(engineWrites.latest(virion::ti2::wave_cache::key(c::Space::y,0x48571))==32);
  writes.clear();for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));result.visit.frames55FD9=999;assert(c::process(code,read,writes,result)==c::Status::capacity&&writes.size()==8192&&result.visit.frames55FD9==999);
 }
 std::cout<<"PASS canonical primary frontend, shared noise/scratch, joined Engine source vectors, zero allocations and rollback/retry\n";
}

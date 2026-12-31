#include "virion/ti2_canonical_voice_controls.hpp"
#include "allocation_probe.hpp"
#include "virion/engine.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace v=virion::ti2::canonical_voice_controls;
static virion::ti2_control_receivers::Metadata metadata(){
 using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> bytes{};
 const auto put=[&](unsigned at,unsigned value){for(unsigned i=0;i<4;++i)bytes[4*at+i]=std::uint8_t(value>>(8*i));};
 for(unsigned i=0;i<M::header.size();++i)put(i,M::header[i]);for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
 put(8+2*10,0x504ed);const auto result=M::parse(bytes.data(),bytes.size());assert(result);return *result;
}
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 v::Owner owner;v::Registers input;input.m.fill(0xffffff);input.r[6]=0xc00;v::Journal writes;v::Result result;result.sources.fill(17);
 const auto absent=[](v::Space,unsigned)->std::optional<int>{return {};};assert(owner.process(input,absent,writes,result,advance)==v::Status::unprepared&&result.sources[0]==17&&!writes.size());
 namespace cc=virion::ti2::canonical_control;namespace mw=virion::ti2::matrix_words;
 cc::Resources resources;resources.sources.envelope.envelope.hasSustainSlope=true;resources.sources.lfo.waves={0x4f51a,0x334,0x4f4eb,0x4f525,0x4f549,0x4f55c};
 mw::Resources routes;for(auto& source:routes.sources)source={0x481c0,0x51dc0,false};routes.sources[34]={0x481c2,0x51e62,true};
 cc::Receiver receiver;assert(receiver.initialize(resources,metadata()));assert(owner.initialize(receiver,routes));
 for(bool matrix:{false,true}){
  std::map<unsigned,int> bank;const auto seed=[&](v::Space s,unsigned at,int x){bank[virion::ti2::wave_cache::key(s,at)]=x;};
  seed(v::Space::x,0,0x72040);seed(v::Space::y,0,0x721a9);seed(v::Space::x,2,0x50);seed(v::Space::y,2,0x45c80);seed(v::Space::y,0x4856b,2);
  for(unsigned lane=0;lane<4;++lane){seed(v::Space::x,0x50+3*lane,0x200000);seed(v::Space::x,0x51+3*lane,0x72000+2*lane);seed(v::Space::x,0x72000+2*lane,0x10000);seed(v::Space::y,0x72169+2*lane,0x7fffff);}
  for(unsigned lane=0;lane<3;++lane){seed(v::Space::x,0x72019+8*lane,0x10000);seed(v::Space::x,0x7201a+8*lane,0x4f51a);seed(v::Space::y,0x72182+8*lane,0x400000);seed(v::Space::x,0x5c+3*lane,0x80000);}
  seed(v::Space::y,0x62,0x400000);seed(v::Space::x,0x720f2,matrix?1:0);seed(v::Space::x,0x720f4,0x51e62);
  for(unsigned i=0;i<20;++i){seed(v::Space::y,0x7226a+i,int(3*i));seed(v::Space::x,0x72115+3*i,0x481c0);}
  seed(v::Space::x,0x72101,0x400000);seed(v::Space::x,0x72115,int(metadata().binding(10)->descriptor));virion::ti2::MatrixTarget target(0x400000);seed(v::Space::x,0x72116,target.high());seed(v::Space::x,0x72117,int(target.low()));
  unsigned reads=0,failAt=0;
  // Explicit synthetic zero-filled fixture, never a production memory policy.
  const auto read=[&](v::Space s,unsigned at)->std::optional<int>{if(++reads==failAt||at>0xbffff)return {};const auto p=bank.find(virion::ti2::wave_cache::key(s,at));return p==bank.end()?0:p->second;};
  writes.clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(owner.process(input,read,writes,result,advance)==v::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  const auto total=reads;auto expected=result;auto stored=writes;
  for(unsigned at:{1u,(total+1)/2,total}){reads=0;failAt=at;writes.clear();v::Result untouched;untouched.sources.fill(19);assert(owner.process(input,read,writes,untouched,advance)==v::Status::missingWord&&!writes.size()&&untouched.sources[0]==19);}
  failAt=0;reads=0;writes.clear();assert(owner.process(input,read,writes,result,advance)==v::Status::applied&&result.sources==expected.sources&&writes.size()==stored.size());
  for(std::size_t i=0;i<writes.size();++i)assert(writes.at(i)->address==stored.at(i)->address&&writes.at(i)->value==stored.at(i)->value);
  seed(v::Space::x,0x7201a,0xdead);writes.clear();v::Result rejected;rejected.sources.fill(31);
  assert(owner.process(input,read,writes,rejected,advance)==v::Status::unsupportedSource&&!writes.size()&&rejected.sources[0]==31);
  seed(v::Space::x,0x7201a,0x4f51a);
  if(matrix){seed(v::Space::x,0x720f4,0xdead);assert(owner.process(input,read,writes,rejected,advance)==v::Status::receiverRejected&&!writes.size()&&rejected.sources[0]==31);seed(v::Space::x,0x720f4,0x51e62);}
  auto engine=std::make_unique<virion::Engine>();virion::VirusSingle carrier;carrier.parameters[0]=12;
  assert(engine->configureFreshTI2CanonicalControls(resources,metadata(),0x72040,0x45c80,carrier,&routes));
  v::Journal engineWrites;v::Result engineResult;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(engine->serviceTI2CanonicalVoiceControls(input,read,engineWrites,engineResult,advance)==v::Status::applied);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&engineResult.sources==expected.sources&&engineWrites.size()==stored.size());
  for(std::size_t i=0;i<engineWrites.size();++i)assert(engineWrites.at(i)->address==stored.at(i)->address&&engineWrites.at(i)->value==stored.at(i)->value);
  auto worker=std::make_unique<virion::Engine>(*engine);const auto size=engineWrites.size();
  assert(worker->serviceTI2CanonicalVoiceControls(input,read,engineWrites,engineResult,advance)==v::Status::unprepared&&engineWrites.size()==size);
  auto moved=std::make_unique<virion::Engine>(std::move(*engine));
  assert(engine->serviceTI2CanonicalVoiceControls(input,read,engineWrites,engineResult,advance)==v::Status::unprepared&&engineWrites.size()==size);
  engineWrites.clear();assert(moved->serviceTI2CanonicalVoiceControls(input,read,engineWrites,engineResult,advance)==v::Status::applied&&engineResult.sources==expected.sources);
  moved->prepare(44100);const auto retained=engineWrites.size();
  assert(moved->serviceTI2CanonicalVoiceControls(input,read,engineWrites,engineResult,advance)==v::Status::unprepared&&engineWrites.size()==retained);
  writes.clear();for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));v::Result untouched;untouched.sources.fill(23);assert(owner.process(input,read,writes,untouched,advance)==v::Status::capacity&&writes.size()==8192&&untouched.sources[0]==23);
 }
 auto nonlinear=input;nonlinear.m[2]=63;writes.clear();v::Result untouched;untouched.sources.fill(29);
 assert(owner.process(nonlinear,absent,writes,untouched,advance)==v::Status::invalidInput&&!writes.size()&&untouched.sources[0]==29);
 std::cout<<"PASS joined canonical envelope/LFO/matrix control producer, zero allocations, rollback/retry/capacity and explicit initialization\n";
}

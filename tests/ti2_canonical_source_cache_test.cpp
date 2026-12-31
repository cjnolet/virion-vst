#include "virion/ti2_canonical_source_cache.hpp"
#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace c=virion::ti2::canonical_source_cache;
static virion::ti2_control_receivers::Metadata metadata(){
 using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> bytes{};
 const auto put=[&](unsigned at,unsigned value){for(unsigned i=0;i<4;++i)bytes[4*at+i]=std::uint8_t(value>>(8*i));};
 for(unsigned i=0;i<M::header.size();++i)put(i,M::header[i]);for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
 put(8+2*10,0x504ed);const auto result=M::parse(bytes.data(),bytes.size());assert(result);return *result;
}
int main(){
 namespace cc=virion::ti2::canonical_control;namespace mw=virion::ti2::matrix_words;
 constexpr unsigned part=0x72040,partY=part+0x169,expanded=0x45c80;
 const auto key=[](c::Space s,unsigned at){return virion::ti2::wave_cache::key(s,at);};
 cc::Resources resources;resources.sources.envelope.envelope.hasSustainSlope=true;resources.sources.lfo.waves={0x4f51a,0x334,0x4f4eb,0x4f525,0x4f549,0x4f55c};
 mw::Resources routes;for(auto& source:routes.sources)source={0x481c0,0x51dc0,false};routes.sources[19]={0x481c2,0x51e0a,true};
 cc::Receiver receiver;c::Journal writes;c::Result result{true};
 const auto absent=[](c::Space,unsigned)->std::optional<int>{return {};};
 assert(c::process(receiver,routes,absent,writes,result)==c::Status::unprepared&&result.restored&&!writes.size());assert(receiver.initialize(resources,metadata()));
 std::map<unsigned,int> bank;const auto seed=[&](c::Space s,unsigned at,int value){bank[key(s,at)]=value;};
 seed(c::Space::x,0,part);seed(c::Space::y,0,partY);seed(c::Space::x,2,0x50);seed(c::Space::y,2,expanded);
 seed(c::Space::y,partY+0xb2,1);seed(c::Space::x,part+0xb2,0);seed(c::Space::x,part+0xb4,0x51e0a);
 for(unsigned i=0;i<7;++i){seed(c::Space::x,expanded+0x2b+i,0x200123+int(i)*4096);seed(c::Space::y,7+i,0x1000+int(i));}
 for(unsigned i=0;i<20;++i){seed(c::Space::y,partY+0xc1+i,int(3*i));seed(c::Space::x,part+0xd5+3*i,0x481c0);}
 seed(c::Space::x,part+0xc1,0x400000);seed(c::Space::x,part+0xd5,int(metadata().binding(10)->descriptor));
 virion::ti2::MatrixTarget target(0x400000);seed(c::Space::x,part+0xd6,target.high());seed(c::Space::x,part+0xd7,int(target.low()));
 seed(c::Space::x,part+0xca,1);seed(c::Space::x,part+0xcb,1);seed(c::Space::y,partY+0xb9,0x12345);seed(c::Space::y,partY+0xba,0x56789);
 unsigned reads=0,failAt=0;
 // Explicit synthetic zero-filled fixture, never a production read policy.
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{if(++reads==failAt||at>0xbffff)return {};const auto p=bank.find(key(s,at));return p==bank.end()?0:p->second;};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(c::process(receiver,routes,read,writes,result)==c::Status::applied);allocation_probe::trackAllocations=false;
 assert(result.restored&&!allocation_probe::allocations);const auto total=reads;auto expected=writes;
 assert(writes.latest(key(c::Space::y,7))==0x200123&&writes.latest(key(c::Space::y,partY+0xb3))==0x200000);
 assert(writes.latest(key(c::Space::y,partY+0xb9)).value_or(0x12345)==0x12345&&writes.latest(key(c::Space::y,partY+0xba)).value_or(0x56789)==0x56789);
 assert(bank[key(c::Space::y,7)]==0x1000&&bank[key(c::Space::y,partY+0xb3)]==0);
 for(unsigned at:{1u,(total+1)/2,total}){reads=0;failAt=at;writes.clear();result={false};assert(c::process(receiver,routes,read,writes,result)==c::Status::missingWord&&!writes.size()&&!result.restored);}
 failAt=0;reads=0;writes.clear();assert(c::process(receiver,routes,read,writes,result)==c::Status::applied&&writes.size()==expected.size());
 for(unsigned i=0;i<writes.size();++i)assert(writes.at(i)->address==expected.at(i)->address&&writes.at(i)->value==expected.at(i)->value);
 writes.clear();assert(writes.stage(key(c::Space::x,expanded+0x2b),0x345678));assert(c::process(receiver,routes,read,writes,result)==c::Status::applied);
 assert(writes.latest(key(c::Space::y,7))==0x345678&&writes.latest(key(c::Space::y,partY+0xb3))==0x345600);
 writes.clear();seed(c::Space::x,part+0xb4,0xdead);result={false};assert(c::process(receiver,routes,read,writes,result)==c::Status::receiverRejected&&!writes.size()&&!result.restored);seed(c::Space::x,part+0xb4,0x51e0a);
 for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));assert(c::process(receiver,routes,read,writes,result)==c::Status::capacity&&writes.size()==8192&&!result.restored);
 writes.clear();seed(c::Space::y,partY+0xb2,0);seed(c::Space::x,part+0xb4,0xdead);assert(c::process(receiver,routes,read,writes,result)==c::Status::applied&&!result.restored&&!writes.size());
 seed(c::Space::y,partY+0xb2,1);seed(c::Space::x,part+0xb4,0x51e0a);
 auto engine=std::make_unique<virion::Engine>();virion::VirusSingle carrier;carrier.parameters[0]=12;
 assert(engine->configureFreshTI2CanonicalControls(resources,metadata(),part,expanded,carrier,&routes));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(engine->serviceTI2CanonicalSourceCache(read,writes,result)==c::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&result.restored&&writes.size()==expected.size());
 for(unsigned i=0;i<writes.size();++i)assert(writes.at(i)->address==expected.at(i)->address&&writes.at(i)->value==expected.at(i)->value);
 auto copy=std::make_unique<virion::Engine>(*engine);const auto retained=writes.size();assert(copy->serviceTI2CanonicalSourceCache(read,writes,result)==c::Status::unprepared&&writes.size()==retained);
 engine->prepare(44100);assert(engine->serviceTI2CanonicalSourceCache(read,writes,result)==c::Status::unprepared&&writes.size()==retained);
 std::cout<<"PASS canonical cached-source replay, C7D gate, no assigned-LFO tail, forwarding, Engine binding, rollback/retry and zero allocations\n";
}

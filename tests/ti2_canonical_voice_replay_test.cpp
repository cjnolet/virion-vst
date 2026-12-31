#include "virion/ti2_canonical_voice_replay.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <map>
#include <iostream>
namespace r=virion::ti2::canonical_voice_replay;
static virion::ti2_control_receivers::Metadata metadata(){
 using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> bytes{};
 const auto put=[&](unsigned at,unsigned value){for(unsigned i=0;i<4;++i)bytes[4*at+i]=std::uint8_t(value>>(8*i));};
 for(unsigned i=0;i<M::header.size();++i)put(i,M::header[i]);for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
 put(8+2*39,0x4fe92);const auto result=M::parse(bytes.data(),bytes.size());assert(result);return *result;
}
int main(){
 namespace cc=virion::ti2::canonical_control;using r::Space;
 constexpr unsigned part=0x72040,partY=part+0x169,row=0x499c1;
 const auto key=[](Space space,unsigned at){return virion::ti2::wave_cache::key(space,at);};
 cc::Resources resources;resources.sources.envelope.envelope.hasSustainSlope=true;resources.sources.lfo.waves={0x4f51a,0x334,0x4f4eb,0x4f525,0x4f549,0x4f55c};
 cc::Receiver receiver;assert(receiver.initialize(resources,metadata()));
 std::map<unsigned,int> bank;const auto seed=[&](Space s,unsigned at,int value){bank[key(s,at)]=value;};
 unsigned missing=0xffffff;
 // Explicit synthetic zero-initialized RAM, not a production missing-word policy.
 const auto read=[&](Space s,unsigned at)->std::optional<int>{if(at>0xbffff||at==missing)return {};auto p=bank.find(key(s,at));return p==bank.end()?0:p->second;};
 r::Journal writes;r::Result result{999,false};
 assert(r::service(cc::Receiver{},read,writes,result)==r::Status::unprepared&&result.callbacks==999);
 seed(Space::y,0x48295,127);assert(r::service(receiver,read,writes,result)==r::Status::applied&&result.suppressed&&!writes.size());
 seed(Space::y,0x48295,0);assert(r::service(receiver,read,writes,result)==r::Status::applied&&result.suppressed&&!writes.size());
 seed(Space::x,0,part);seed(Space::y,0,partY);seed(Space::y,2,0x45c80);seed(Space::y,0x481a4,1);seed(Space::y,0x4856b,2);
 seed(Space::x,row,0x10000);seed(Space::x,row+2,part);seed(Space::x,row+3,int(metadata().binding(39)->descriptor));
 seed(Space::x,row+4,0x100000);seed(Space::x,row+5,0x110000);seed(Space::x,row+6,0x1000);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=r::service(receiver,read,writes,result);allocation_probe::trackAllocations=false;
 assert(status==r::Status::applied&&result.callbacks==1&&!result.suppressed&&!allocation_probe::allocations);
 assert(writes.latest(key(Space::x,row+4))==0x104000&&writes.latest(key(Space::x,row))==0x10000);
 assert(writes.latest(key(Space::y,partY+0x13))==0x104000&&writes.latest(key(Space::y,0x481a4))==int(row+1));
 assert(bank[key(Space::x,row+4)]==0x100000);
 writes.clear();seed(Space::x,row+4,0x10f000);assert(r::service(receiver,read,writes,result)==r::Status::applied);
 assert(writes.latest(key(Space::x,row+4))==0x110000&&writes.latest(key(Space::x,row))==0);
 writes.clear();seed(Space::x,row+4,0x111000);seed(Space::x,row+6,-0x1000);assert(r::service(receiver,read,writes,result)==r::Status::applied&&writes.latest(key(Space::x,row+4))==0x110000&&writes.latest(key(Space::x,row))==0);
 writes.clear();seed(Space::x,part+0xb1,0x40000);assert(r::service(receiver,read,writes,result)==r::Status::applied&&!result.callbacks);
 assert(!writes.latest(key(Space::x,row+4)));seed(Space::x,part+0xb1,0);
 writes.clear();missing=row+5;result.callbacks=999;assert(r::service(receiver,read,writes,result)==r::Status::missingWord&&!writes.size()&&result.callbacks==999);missing=0xffffff;
 for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));assert(r::service(receiver,read,writes,result)==r::Status::capacity&&writes.size()==8192&&result.callbacks==999);
 writes.clear();for(unsigned i=0;i<112;++i)seed(Space::x,0x49951+i,int(i)-50);
 assert(r::snapshot(read,writes)==r::Status::applied&&writes.size()==112);
 for(unsigned i=0;i<112;++i)assert(writes.latest(0x499c1+i)==int(i)-50);
 writes.clear();assert(writes.stage(0x49951,-123));assert(r::snapshot(read,writes)==r::Status::applied&&writes.latest(0x499c1)==-123);
 std::cout<<"PASS secondary voice replay snapshots, active signed ramps, callback stores, gates, forwarding, rollback and zero allocations\n";
}

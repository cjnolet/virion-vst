#include "virion/ti2_note_owner.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace n=virion::ti2::note_owner;namespace a=virion::ti2::arpeggiator;namespace cm=virion::ti2::canonical_memory;
// Source initialization is a deliberate observation/rejection boundary here.
// This test double does not implement or render an oscillator/filter/source.
struct EndpointProbe {
 unsigned calls=0,rejectAfter=0;
 template<class Read>bool operator()(const n::Call& call,const Read& read,a::Journal& journal)noexcept {
  if(call.entry!=0x564cb)return false;
  assert(call.physical>=0x50&&(call.physical-0x50)%0x32==0);
  assert(read(a::Space::x,call.physical+0x2c)==a::Word(call.part));
  assert(read(a::Space::x,2)==a::Word(call.physical));
  const auto expanded=read(a::Space::x,call.physical+0x2b);assert(expanded);
  assert(read(a::Space::y,2)==expanded);const auto work=read(a::Space::x,unsigned(*expanded)+0x33);assert(work&&*work>0);
  assert(read(a::Space::x,unsigned(*work)+0x14)==a::Word(call.physical));
  ++calls;if(!journal.stage(0x1e00,a::Word(calls)))return false;
  return !rejectAfter||calls<rejectAfter;
 }
};
static bool same(const a::Journal& x,const a::Journal& y){if(x.size()!=y.size())return false;for(std::size_t i=0;i<x.size();++i){const auto first=*x.at(i),second=*y.at(i);if(first.address!=second.address||first.value!=second.value)return false;}return true;}
int main(){
 constexpr unsigned part=0xc40,program=0x71000,heap=0x74000,heapCount=0x10000;
 std::vector<cm::Seed> seed;
 const auto put=[&](cm::Area area,unsigned at,a::Word word){seed.push_back({area,at,word});};
 const auto x=[&](unsigned at,a::Word word){put(cm::Area::x,at,word);};const auto y=[&](unsigned at,a::Word word){put(cm::Area::y,at,word);};
 // Explicit synthetic diagnostic RAM. No firmware BSS, missing resources or
 // boot defaults are inferred by the production owner from these test values.
 for(unsigned at=0;at<0x2000;++at){x(at,0);y(at,0);}for(unsigned at=heap;at<heap+heapCount;++at)x(at,0);
 for(unsigned at=0x45c80;at<0x45c80+55*0x3b;++at)x(at,0);
 for(unsigned at=0x49a61;at<0x49b5c;++at)x(at,0);
 for(unsigned at=0x53981;at<=0x53b0d;++at)x(at,0);
 for(unsigned at=0x5412e;at<=0x54148;++at)x(at,0);
 for(unsigned at=0x548cf;at<=0x548db;++at)x(at,0);
 for(unsigned at=program;at<program+0x3f;++at)x(at,0);
 for(unsigned at=0x70000;at<0x70200;++at)x(at,0);
 for(unsigned at:{0x485a3u,0x485a4u,0x485a5u,0x485a6u,0x485a7u,0x48113u,0x48293u,0x482c6u,0x49235u,0x49236u,0x49237u,0x49238u,0x49239u,0x4923au,0x4923bu,0x4923cu,0x4923du,0x4923eu,0x4923fu,0x49240u,0x53c55u,0x53c57u,0x53c58u,0x53c5cu,0x53c5du,0x53c5eu,0x53c5fu,0x53c60u,0x545fcu,0x547d7u,0x547d8u,0x547d9u,0x55248u,0x55865u,0x55868u,0x73000u,0x73100u,0x4c000u,0x4c001u,0x5cceau,0x53ebau,0x53ebdu,0x46eaeu,0x46eafu,0x46eb0u,0x46eb1u,0x46eb2u})x(at,0);
 for(unsigned at:{0x4848fu,0x46ac3u,0x481a6u,0x48467u,0x53eb7u,0x53eb8u,0x53ec0u,0x5586bu})y(at,0);
 for(unsigned i=0;i<16;++i){x(0x48490+i,a::Word(i));x(0x5cceb+i,a::Word(i*17));}
 for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32;x(at+0x2b,0x45c80+i*0x3b);x(at+0x2c,-0x40000);y(at+0x2c,-0x40000);}
 x(0,part);y(0,part);y(0x16,1);y(0x17,0x7fffff);y(0x2a,64);x(0x4c000,123);x(0x4c001,456);
 x(0x49236,1);x(0x49237,0x50);y(0x4848f,0x48490);x(0x5ccea,0x5cceb);x(0x54131,program);x(0x54132,program);
 x(part+0x126,program);x(program+2,0x100000);x(program+3,0x50000);x(program+0x23,0x8000);x(program+0x24,0x73100);x(program+0x25,0x73000);x(program+0x26,1);x(program+0x37,1);x(program+0x38,1);x(program+0x3e,part);
 x(0x53b03,0x53983);x(0x53b04,0x53985);x(0x53b05,0x53b03);x(0x53b06,heapCount);x(0x53983,heap);x(0x53984,heapCount);y(0x4d,-2);
 auto memory=std::make_unique<cm::Owner>();assert(memory->prepare(seed.data(),seed.size())==cm::Status::applied);
 n::Dependencies<EndpointProbe> owners{EndpointProbe{},{}};owners.resourceManager.configured=true;
 const auto bind=[&](cm::Owner& image,auto& owner){auto* span=image.initializedSpan(cm::Area::x,heap,heapCount);assert(span);owner.resourceManager.heap={span,heap,heapCount};};bind(*memory,owners);
 unsigned blocked=0xffffffffu;
 const auto read=[&](a::Space space,unsigned at)->std::optional<a::Word>{return virion::ti2::wave_cache::key(space,at)==blocked?std::nullopt:memory->read(space,at);};
 assert(virion::ti2::canonical_resources::gatherManager(read,owners.resourceManager)==virion::ti2::wave_cache::Status::applied);
 auto writes=std::make_unique<a::Journal>(),saved=std::make_unique<a::Journal>();
 a::Context context;context.m0=context.m1=context.m5=context.m6=-1;context.r3=0x45678;context.r5=0;context.n5=0;context.transmitControl=0;
 const auto request=[&](a::Endpoint entry,a::Word pitch,a::Word velocity){return a::Request{entry,part,part,0,pitch,velocity,0,context};};
 const auto publish=[&](){assert(memory->publish(*writes)==cm::Status::applied);writes->clear();};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned number=1;number<=8;++number){
  assert(memory->write(cm::Area::y,part+0x117,a::Word((number-1)*65536))==cm::Status::applied);
  const auto before=owners.sources.calls;
  const auto status=n::processOwned(request(a::Endpoint::noteOn,a::Word((48+number)*65536),0x640001),read,owners,*writes);if(status!=n::Status::applied)std::cerr<<"number "<<number<<" status "<<unsigned(status)<<'\n';assert(status==n::Status::applied);
  assert(owners.sources.calls==before+number);publish();
 }
 assert(memory->read(cm::Area::x,part+0x118)==36*65536);
 assert(memory->write(cm::Area::y,part+0x117,0)==cm::Status::applied);
 assert(n::processOwned(request(a::Endpoint::noteOn,60*65536,0x640000),read,owners,*writes)==n::Status::applied);publish();
 assert(n::processOwned(request(a::Endpoint::noteOn,60*65536,0x650000),read,owners,*writes)==n::Status::applied);publish();
 assert(n::processOwned(request(a::Endpoint::noteOff,60*65536,0),read,owners,*writes)==n::Status::applied);publish();
 assert(n::processOwnedKernel(n::Kernel::pendingRelease,{part,part,0,0,context},read,owners,*writes)==n::Status::applied);publish();
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 auto copy=std::make_unique<cm::Owner>(*memory);auto copiedOwners=owners;bind(*copy,copiedOwners);
 const auto copyRead=[&](a::Space space,unsigned at){return copy->read(space,at);};
 assert(n::processOwned(request(a::Endpoint::noteOn,72*65536,0x640000),copyRead,copiedOwners,*writes)==n::Status::applied);assert(copy->publish(*writes)==cm::Status::applied);writes->clear();
 assert(copy->read(cm::Area::x,0x49235)!=memory->read(cm::Area::x,0x49235));assert(copiedOwners.sources.calls==owners.sources.calls+1);
 // A later source rejection discards earlier physical/work allocations and
 // source-policy mutations from the same outer request.
 assert(memory->write(cm::Area::y,part+0x117,2*65536)==cm::Status::applied);owners.sources.rejectAfter=owners.sources.calls+2;
 assert(writes->stage(0x1e01,77));*saved=*writes;const auto before=owners.sources.calls;const auto freeBefore=owners.resourceManager.free.total;
 a::Context output;output.r5=123;
 assert(n::processOwned(request(a::Endpoint::noteOn,75*65536,0x640000),read,owners,*writes,&output)==n::Status::ownerRejected);
 assert(same(*writes,*saved)&&owners.sources.calls==before&&owners.resourceManager.free.total==freeBefore&&output.r5==123);
 owners.sources.rejectAfter=0;blocked=0x4c000;
 assert(n::processOwned(request(a::Endpoint::noteOn,76*65536,0x640000),read,owners,*writes)==n::Status::missingWord&&same(*writes,*saved));blocked=0xffffffffu;
 writes->clear();for(unsigned i=0;i<a::Journal::capacity();++i)assert(writes->stage(0x1e01,a::Word(i)));*saved=*writes;
 assert(n::processOwned(request(a::Endpoint::noteOn,77*65536,0x640000),read,owners,*writes)==n::Status::capacity&&same(*writes,*saved));writes->clear();
 // Reset is an explicitly supplied new original image and a rebound heap.
 assert(memory->prepare(seed.data(),seed.size())==cm::Status::applied);owners={EndpointProbe{},{}};owners.resourceManager.configured=true;bind(*memory,owners);
 assert(virion::ti2::canonical_resources::gatherManager(read,owners.resourceManager)==virion::ti2::wave_cache::Status::applied);
 assert(n::processOwned(request(a::Endpoint::noteOn,60*65536,0x640000),read,owners,*writes)==n::Status::applied);publish();
 assert(memory->read(cm::Area::x,0x49235)==1&&owners.sources.calls==1);
 // Actual arp requests synchronously enter the same physical/work journal.
 // Only source initialization remains the explicit test-probe boundary.
 const auto setX=[&](unsigned at,a::Word value){assert(memory->write(cm::Area::x,at,value)==cm::Status::applied);};
 const auto setY=[&](unsigned at,a::Word value){assert(memory->write(cm::Area::y,at,value)==cm::Status::applied);};
 setX(part+0x95,0x51608);setY(part+0x9e,0x70000);setY(part+0x9c,24*64);setY(part+0x9f,64*65536);setX(part+0xa0,0x400000);setY(part+0xa0,0x400000);
 setX(0x70081,32768);setX(0x70082,65536);setX(0x70083,100*65536);setX(0x70084,-65536);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(n::processArpeggiator(a::Operation::resetKeys,{part,part,0,0,context},read,owners,*writes)==a::Status::applied);publish();
 assert(n::processArpeggiator(a::Operation::compile,{part,part,0,0,context},read,owners,*writes)==a::Status::applied);publish();
 assert(n::processArpeggiator(a::Operation::keyOn,{part,part,71*65536,110*65536,context},read,owners,*writes)==a::Status::applied);publish();
 assert(n::processArpeggiator(a::Operation::service,{part,part,0,0,context},read,owners,*writes)==a::Status::applied);publish();
 assert(owners.sources.calls==2&&memory->read(cm::Area::x,0x1e00)==2);
 setX(part+0x95,0x51600);setX(part+0x9d,0x70001);owners.sources.rejectAfter=3;
 assert(writes->stage(0x1e01,88));*saved=*writes;
 assert(n::processArpeggiator(a::Operation::keyOn,{part,part,73*65536,110*65536,context},read,owners,*writes)==a::Status::ownerRejected);
 assert(same(*writes,*saved)&&owners.sources.calls==2);owners.sources.rejectAfter=0;
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS canonical physical notes, all8counts, duplicate release/work service, staged source ownership, atomic rollback, copy/reset heap isolation and zero process allocations\n";
}

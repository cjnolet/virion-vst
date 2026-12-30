#include "virion/ti2_canonical_startup.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <limits>
#include <memory>
#include <type_traits>
namespace cm=virion::ti2::canonical_memory;namespace s=virion::ti2::canonical_startup;namespace wc=virion::ti2::wave_cache;
int main(){
 cm::Owner strict;assert(strict.prepare(nullptr,0)==cm::Status::applied);assert(!strict.initializedSpan(cm::Area::x,0,1));
 const cm::Seed spans[]={{cm::Area::x,0,7},{cm::Area::x,1,-8},{cm::Area::p,0,9},{cm::Area::p,0x1ffff,10},{cm::Area::x,0x20000,11},{cm::Area::x,0xbffff,12}};
 assert(strict.prepare(spans,6)==cm::Status::applied);assert(strict.initializedSpan(cm::Area::x,0,2)&&!strict.initializedSpan(cm::Area::x,0,3));
 assert(!strict.initializedSpan(cm::Area::x,0,0)&&!strict.initializedSpan(cm::Area(3),0,1)&&!strict.initializedSpan(cm::Area::x,0xc0000,1));
 assert(!strict.initializedSpan(cm::Area::x,0,std::numeric_limits<std::size_t>::max())&&!strict.initializedSpan(cm::Area::p,0x1ffff,2));
 const auto& constStrict=strict;static_assert(std::is_same_v<decltype(constStrict.initializedSpan(cm::Area::x,0,2)),const cm::Word*>);
 assert(*constStrict.initializedSpan(cm::Area::p,0,1)==9);*strict.initializedSpan(cm::Area::y,0x20000,1)=-123;assert(strict.read(cm::Area::p,0x20000)==-123);
 assert(strict.initializedSpan(cm::Area::y,0xbffff,1)&&!strict.initializedSpan(cm::Area::y,0xbffff,2));
 auto strictCopy=strict;*strictCopy.initializedSpan(cm::Area::x,0,1)=99;assert(strict.read(cm::Area::x,0)==7);
 s::Owner owner;assert(owner.freshOsTirusAllocation()==s::Status::applied);assert(owner.freshOsTirusAllocation()==s::Status::invalidState);
 assert(owner.read(cm::Area::x,0x1ffff)==0x111111&&owner.read(cm::Area::y,0x1ffff)==0x222222&&owner.read(cm::Area::p,0x1ffff)==0x333333);
 assert(owner.read(cm::Area::p,0x20000)==0x444444&&owner.read(cm::Area::x,0x20001)==0x555555&&owner.read(cm::Area::y,0x20002)==0x666666);
 assert(owner.read(cm::Area::x,0x81234)==0&&!owner.read(cm::Area::x,0xc0000)&&!owner.read(cm::Area::p,0x8f0000));
 assert(owner.readDsp(cm::Area::x,0x8f0000)==0&&!owner.readDsp(cm::Area::y,0xffff80));
 std::vector<cm::Seed> seeds{{cm::Area::p,0xd0c,0x84},{cm::Area::p,0x53c3b,0x60f400},{cm::Area::x,0x53b03,0x53983},{cm::Area::x,0x53b04,0x53983},{cm::Area::x,0x53b05,0x53b03},{cm::Area::p,0x53c40,0x6f8bd},{cm::Area::p,0x53c43,0x50743},{cm::Area::y,0x16,1},{cm::Area::y,0x4d,-7},{cm::Area::x,0x57d08,65536}};
 assert(owner.load(seeds.data(),seeds.size())==s::Status::applied);assert(!owner.resourceManager());
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto heapStatus=owner.initializeHeap();allocation_probe::trackAllocations=false;
 assert(heapStatus==s::Status::applied&&!allocation_probe::allocations&&owner.initializeHeap()==s::Status::invalidState);
 assert(owner.resourceManager()->heap.data==owner.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743));assert(owner.read(cm::Area::p,0x6f8bd)==-7&&owner.read(cm::Area::y,0xbffff)==-7);
 assert(owner.read(cm::Area::x,0x482c0)==0x101&&owner.read(cm::Area::y,0x482be)==0);
 auto copied=owner;assert(copied.resourceManager()->heap.data!=owner.resourceManager()->heap.data&&copied.resourceManager()->heap.data==copied.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743));
 auto moved=std::move(copied);assert(!copied.loaded()&&moved.heapReady()&&moved.resourceManager()->heap.data==moved.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743));
 virion::ti2::source_bindings::Journal journal;assert(journal.stage(0x8f0000,123));assert(owner.publish(journal)==s::Status::applied);
 assert(owner.readDsp(cm::Area::y,0x1f0000)==123&&owner.readDsp(cm::Area::p,0xff0000)==123&&!owner.read(cm::Area::x,0x8f0000));
 journal.clear();assert(journal.stage(0x8f0000,456)&&journal.stage(0,999)&&journal.stage(0xffff80,1));assert(owner.publish(journal)==s::Status::invalidState&&owner.read(cm::Area::x,0)==0&&owner.readDsp(cm::Area::x,0x8f0000)==123);
 assert(owner.load(seeds.data(),seeds.size())==s::Status::applied&&owner.readDsp(cm::Area::x,0x8f0000)==123&&owner.read(cm::Area::x,0x81234)==-7);
 assert(owner.initializeHeap()==s::Status::applied);allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto compilerStatus=owner.bootstrapCompiler();const auto codeStatus=owner.bootstrapCode();allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&compilerStatus==s::Status::applied&&codeStatus==s::Status::applied);
 const auto allocationRead=[&](unsigned at){return owner.read(cm::Area::x,at);};const auto writable=[&](unsigned at){return owner.writable(at);};journal.clear();const auto payload=s::allocateLinked(0,0x1f4e,allocationRead,writable,journal);assert(payload&&journal.size());
 auto pending=*owner.resourceManager();const auto readBank=[&](wc::Space area,unsigned at){return owner.read(area,at);};assert(virion::ti2::canonical_resources::forwardManager(readBank,journal,pending)==wc::Status::applied);assert(pending.free.total==owner.resourceManager()->free.total-2);
 auto plan=std::make_unique<wc::Plan>();assert(owner.stageDeferChain(0x1f4e,0x1234,journal,*plan)==s::Status::applied);
 auto alien=owner;assert(alien.publish(*plan)==s::Status::invalidState&&owner.publish(*plan)==s::Status::applied&&owner.read(cm::Area::x,0x1f4e)==0);
 std::cout<<"PASS initialized spans, explicit fresh OsTIrus image, heap alias ownership, rebound copies/moves, preserved cold/warm scratch, atomic publication, zero processing allocations andstaged resource-manager forwarding\n";
}

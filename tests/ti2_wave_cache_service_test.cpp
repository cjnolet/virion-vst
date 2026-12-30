#include "virion/ti2_wave_cache_service.hpp"
#include "virion/ti2_wave_cache_resources.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
namespace c=virion::ti2::wave_cache;namespace s=c::service;namespace r=virion::ti2::resource_completion;
struct Fixture {
 std::vector<int> x=std::vector<int>(0xc0000),y=std::vector<int>(0x20000);
 r::State manager;unsigned source=0x60000,expectedFrames=5;
 Fixture(const c::Resources* resource){
  manager.configured=true;manager.heap={x.data()+0x90000,0x90000,0x20000};manager.free.base=0x53983;manager.free.end=0x53985;manager.free.limit=0x53b03;manager.free.total=0x20000;manager.free.entries[0]={0x90000,0x20000};manager.originalR3=0x71234;
  if(resource){for(unsigned at=0x5f786;at<c::Resources::packedEnd;++at)if(const auto w=resource->bootWord(c::Space::x,at))x[at]=*w;source=unsigned(x[0x5ff2d]);expectedFrames=unsigned(x[source+1]);}
  else {x[0x5ff2d]=int(source);x[source]=3;x[source+1]=int(expectedFrames);x[source+2]=0;x[source+3]=0x400000;for(unsigned i=0;i<32;++i)x[source+4+i]=0x404040;
   x[0x5fe51]=0x62000;const std::array<int,8> geometry{{9,1,49,512,0,0x7fffff,3,0}};for(unsigned i=0;i<geometry.size();++i)x[0x62000+i]=geometry[i];for(unsigned i=0;i<512;++i){x[0x5f786+i]=0x100000;x[0x5f886+i]=0x100000;}}
  y[0x16]=1;y[0x4c]=-1;x[0x55247]=0x4a000;x[0x5fbd1]=2;publish();assert(manager.valid());
 }
 std::optional<int> read(c::Space space,unsigned at)const noexcept {if(at>=x.size())return {};return (space==c::Space::y&&at<0x20000?y:x)[at];}
 void publish()noexcept {const auto& f=manager.free;x[0x53b03]=int(f.base);x[0x53b04]=int(f.end);x[0x53b05]=int(f.limit);x[0x53b06]=f.total;x[0x53b07]=int(manager.savedR3_53B07);x[0x53b0d]=int(manager.savedChain53B0D);for(unsigned i=0;i<192;++i){x[f.base+2*i]=int(f.entries[i].first);x[f.base+2*i+1]=f.entries[i].size;}}
 void commit(const c::Plan& plan)noexcept {for(unsigned i=0;i<plan.writes.size();++i){const auto* w=plan.writes.at(i);(w->address&0x1000000?y:x)[w->address&0xffffff]=w->value;}manager=plan.manager;publish();}
 c::fft::Registers registers()const noexcept {c::fft::Registers v;v.m.fill(0xffffff);v.r[3]=manager.originalR3;return v;}
 std::uint64_t heapHash()const noexcept {std::uint64_t v=0x12345678;for(unsigned i=0;i<manager.heap.count;++i)v=(v^unsigned(manager.heap.data[i]))*0x100000001b3ULL;return v;}
};
int main(int argc,char** argv){assert(argc==1||argc==2);std::optional<c::Resources> resources;if(argc==2){std::ifstream file(argv[1],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});resources=c::Resources::parse(bytes.data(),bytes.size());assert(resources);}
 auto fixture=std::make_unique<Fixture>(resources?&*resources:nullptr);auto scratch=std::make_unique<s::Scratch>();auto result=std::make_unique<s::Result>();auto action=std::make_unique<c::Plan>();const auto read=[&](c::Space sp,unsigned at){return fixture->read(sp,at);};
 auto cursor=*s::begin(fixture->registers(),0x300);result->cursor.phase=s::Phase::done;const auto oldHash=fixture->heapHash();const auto denied=[&](c::Space sp,unsigned at)->std::optional<int>{if(at==0x5fbd1)return {};return read(sp,at);};assert(s::step(denied,fixture->manager,cursor,0x4a800,*scratch,*result)==s::Status::missingWord&&result->cursor.phase==s::Phase::done&&fixture->heapHash()==oldHash);
 auto bad=cursor;bad.registers.m[2]=0;assert(s::step(read,fixture->manager,bad,0x4a800,*scratch,*result)==s::Status::invalidInput);bad=cursor;bad.status|=0x400;assert(!s::valid(bad));
 auto originalCursor=cursor;assert(s::step(read,fixture->manager,cursor,0x4a800,*scratch,*result)==s::Status::applied&&cursor.phase==originalCursor.phase);auto copied=*fixture;copied.manager.heap.data=copied.x.data()+copied.manager.heap.base;assert(copied.heapHash()==fixture->heapHash());fixture->commit(result->plan);assert(fixture->x[0x5fbd1]==1&&copied.x[0x5fbd1]==2);
 c::Lookup requested;c::Writes writes;assert(c::lookup(65536,read,writes,requested)==c::Status::applied&&requested.queued);for(unsigned i=0;i<writes.size();++i){const auto* w=writes.at(i);fixture->x[w->address&0xffffff]=w->value;}
 std::optional<s::Transfer> transfer;unsigned produced=0,paused=0,invocations=0,events=0;bool testedFailure=false,testedUnpublished=false;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(bool finished=false;!finished;){assert(++invocations<1000);cursor=*s::begin(fixture->registers(),0x300);unsigned inInvocation=0;
  while(cursor.phase!=s::Phase::done){const auto before=fixture->manager;const auto prior=cursor;unsigned r7=0x4a000+((unsigned(fixture->x[0x55247])-0x4a000+0x800)&0x1fff);
   if(cursor.phase==s::Phase::frameBudget&&inInvocation&&inInvocation%3==0)r7=0x4a000+((r7-0x4a000+3840)&0x1fff);
   if(cursor.phase==s::Phase::frame&&!testedFailure){const unsigned header=unsigned(fixture->x[0x5fba8]),tail=unsigned(fixture->x[0x5fba1]+fixture->x[header+4]-1);const auto hash=fixture->heapHash();const auto missing=[&](c::Space sp,unsigned at)->std::optional<int>{return at==tail?std::nullopt:read(sp,at);};result->cursor.phase=s::Phase::done;assert(s::step(missing,fixture->manager,cursor,r7,*scratch,*result)==s::Status::missingWord&&result->cursor.phase==s::Phase::done&&fixture->heapHash()==hash);testedFailure=true;}
   assert(s::step(read,fixture->manager,cursor,r7,*scratch,*result)==s::Status::applied&&cursor.phase==prior.phase);
   const auto newlyIssued=s::issued(before,result->plan.manager);if(newlyIssued)transfer=newlyIssued;
   fixture->commit(result->plan);
   if(newlyIssued&&!testedUnpublished){const auto& issued=*newlyIssued;auto event=s::DmaEvent{issued.token,0x18,fixture->manager.dma.source,fixture->manager.dma.destination,fixture->manager.dma.counter,fixture->manager.dma.control&0x7fffff,{1,0xffffff,0}};const auto old=fixture->manager.heap.at(issued.first);fixture->manager.heap.at(issued.first)=issued.value^1;assert(s::completeDma(read,fixture->manager,issued,event,*action)==s::Status::invalidResource);fixture->manager.heap.at(issued.first)=old;testedUnpublished=true;}
   cursor=result->cursor;if(prior.phase==s::Phase::frame){++produced;++inInvocation;}if(prior.phase==s::Phase::restorePause)++paused;
  }
  while(fixture->manager.dma.token()){assert(transfer);const auto before=fixture->manager;auto event=s::DmaEvent{transfer->token,0x18,before.dma.source,before.dma.destination,before.dma.counter,before.dma.control&0x7fffff,{0x34567,0xffffff,-123456789}};auto stale=event;--stale.token.issue;const auto hash=fixture->heapHash();assert(s::completeDma(read,before,*transfer,stale,*action)==s::Status::staleEvent&&fixture->heapHash()==hash);auto busy=event;busy.control|=0x800000;assert(s::completeDma(read,before,*transfer,busy,*action)==s::Status::invalidInput&&fixture->heapHash()==hash);int completedWords=0;for(unsigned at=unsigned(fixture->x[0x53b09]);at&&at!=unsigned(fixture->x[0x53b0b]);at=unsigned(fixture->x[at+1]))completedWords+=fixture->x[at];assert(s::serviceCompleted(read,before,*action)==s::Status::applied&&action->manager.free.total==before.free.total+completedWords&&action->manager.dma.pendingBlock==before.dma.pendingBlock&&action->manager.dma.issue==before.dma.issue);assert(s::completeDma(read,before,*transfer,event,*action)==s::Status::applied);fixture->commit(*action);transfer=s::issued(before,fixture->manager);++events;}
  assert(s::serviceCompleted(read,fixture->manager,*action)==s::Status::applied);fixture->commit(*action);
  if(cursor.completion==s::Completion::idle)finished=true;
  else {virion::ti2::graph_budget::RingMeter meter;meter.peak55249=fixture->x[0x55249];auto reader=fixture->x[0x55247];assert(meter.advance(reader));fixture->x[0x55247]=reader;fixture->x[0x55249]=meter.peak55249;}
 }
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&produced==fixture->expectedFrames&&testedFailure&&testedUnpublished&&events>=2);c::Lookup hit;assert(c::lookup(65536,read,writes,hit)==c::Status::applied&&!hit.queued&&hit.definition==unsigned(fixture->x[0x5ff2e]));assert(copied.heapHash()==oldHash);
 std::cout<<(argc==1?"Synthetic contract fixture; ":"Authenticated resource fixture; ")<<"PASS event-interleaved cache service, budget yields="<<paused<<", frames="<<produced<<", actual-payload completion guards, stale token/late tail rollback, cursor copies and zero allocations\n";
}

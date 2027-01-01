#pragma once
#include "ti2_canonical_esai_clock.hpp"
#include "ti2_canonical_serial_resource.hpp"

namespace virion::ti2::canonical_esai_serial_clock {
using namespace canonical_serial_sync;
namespace clock=canonical_esai_clock;
namespace shared=canonical_serial_resource;
namespace irq=canonical_irq_arbitration;
namespace resource=canonical_resource_execution;
enum class Status {ready,applied,yielded,invalidInput,unknownClock,unknownOwner,clock,body};
// Clock-produced X-ESAI slots, driven by exact fixed-native instruction/cycle
// annotations. Caller-supplied tick timestamps are not part of this API. Other
// enabled TX/RX interfaces require their concrete status/data owners first.
template<class Writes=wave_cache::Writes,std::size_t Capacity=64>class Binding {
 shared::Binding<Writes,Capacity> shared_{};clock::Clock clock_{};
 Registers output_{};Writes writes_{};resource::Execution execution_{};
 std::uint64_t initialInstructions_=0,initialCycles_=0,ticks_=0;
 unsigned delay_=0;Status status_=Status::invalidInput;
 std::optional<clock::Counters> counters()const noexcept {
  const auto retired=shared_.session().retiredInstructions(),cycles=shared_.session().retiredCycles();
  if(retired>std::uint64_t(-1)-initialInstructions_||cycles>std::uint64_t(-1)-initialCycles_)return {};
  return clock::Counters{initialInstructions_+retired,initialCycles_+cycles,true,false};
 }
 clock::Pending pending()const noexcept {
  clock::Pending p;p.any=shared_.arbiter().pendingCount()!=0;p.complete=true;
  for(std::size_t i=0;i<shared_.arbiter().pendingCount();++i){const auto e=shared_.arbiter().pendingAt(i);if(e&&e->vector==0x3e)p.interfaces[0]=true;}
  return p;
 }
public:
 Status begin(unsigned entry,const Registers&r,const Writes&w,
              const canonical_serial_producer::Snapshot&actualSerial,
              const resource::Execution&actualResource,const clock::Snapshot&actualClock,
              const clock::Counters&actualCounters,Mode mode,
              const irq::Pending*requests,std::size_t count,bool allSourcesKnown)noexcept {
  if(!actualCounters.prepared||actualCounters.instructions!=actualResource.instructions)return Status::invalidInput;
  if(actualClock.interfaceCount==0||actualClock.interfaceCount>2||actualClock.interfaces[0].receive||
     actualClock.interfaces[0].transmit!=bool(unsigned(actualSerial.control)&0x3fu))return Status::unknownOwner;
  for(unsigned i=1;i<actualClock.interfaceCount;++i)if(actualClock.interfaces[i].transmit||actualClock.interfaces[i].receive)return Status::unknownOwner;
  Binding next;const auto c=next.clock_.prepareActual(actualClock,actualCounters);
  if(c!=clock::Status::ready)return c==clock::Status::unknown?Status::unknownClock:Status::invalidInput;
  if(next.shared_.begin(entry,r,w,actualSerial,actualResource,mode,requests,count,allSourcesKnown)!=shared::Status::ready)return Status::body;
  next.shared_.serialBeforeDMA_=true;next.initialInstructions_=actualCounters.instructions;next.initialCycles_=actualCounters.cycles;
  next.output_=r;next.writes_=w;next.execution_=actualResource;next.status_=Status::ready;*this=next;return status_;
 }
 template<class Read>Status resume(Registers&r,Writes&w,resource::Execution&execution,const Read&read,std::uint64_t budget)noexcept {
  if(status_!=Status::ready&&status_!=Status::yielded)return status_;status_=Status::ready;
  while(budget){
   const auto before=counters();if(!before||!shared_.synchronize())return status_=Status::clock;
   const auto decision=shared_.arbiter_.before(shared_.context());clock::Result tick{clock::Status::ready};
   if(decision.executePeripherals){
    tick=clock_.exec(*before,pending());if(tick.status!=clock::Status::ready)return status_=Status::clock;
    delay_=tick.delayInstructions;if(tick.receive||(tick.transmit&~1u))return status_=Status::unknownOwner;
    if(tick.transmit&1u){if(!shared_.admitTickAt(before->instructions))return status_=Status::clock;++ticks_;}
   }
   auto through=before->instructions;const bool dma=decision.status==irq::Status::admit&&decision.vector==0x18;
   if(dma){const auto t=canonical_resource_irq_timing::trace(read,shared_.session().provisionalWrites());if(!t.known||t.instructions>std::uint64_t(-1)-through)return status_=Status::clock;through+=t.instructions;}
   if(!shared_.certifyThrough(through))return status_=Status::clock;
   const auto oldWrites=shared_.session().provisionalWrites().size();
   const auto body=shared_.resume(output_,writes_,execution_,read,dma?budget:1,true);
   if(body!=shared::Status::yielded&&body!=shared::Status::applied)return status_=Status::body;
   const auto after=counters();if(!after||after->instructions<before->instructions)return status_=Status::clock;
   const auto consumed=after->instructions-before->instructions;
   if(!consumed)return status_=Status::yielded;if(consumed>budget)return status_=Status::clock;budget-=consumed;
   if(tick.tick&&clock_.completeTick(pending())!=clock::Status::ready)return status_=Status::clock;
   const auto&staged=shared_.session().provisionalWrites();
   for(std::size_t i=oldWrites;i<staged.size();++i){const auto*e=staged.at(i);if(e&&e->address==0xfffffdu&&clock_.write(clock::Register::pctl,unsigned(e->value)&0xffffffu,*before)!=clock::Status::ready)return status_=Status::clock;}
   if(body==shared::Status::applied){r=output_;w=writes_;execution=execution_;return status_=Status::applied;}
  }
  return status_=Status::yielded;
 }
 const auto&session()const noexcept{return shared_.session();}const auto&producer()const noexcept{return shared_.producer();}
 const auto&arbiter()const noexcept{return shared_.arbiter();}
 std::uint64_t dmaAdmissions()const noexcept{return shared_.dmaAdmissions();}std::uint64_t serialAdmissions()const noexcept{return shared_.serialAdmissions();}
 std::uint64_t peripheralPreludes()const noexcept{return shared_.peripheralPreludes();}
 std::optional<std::uint64_t>lastDMAAdmission()const noexcept{return shared_.lastDMAAdmission();}std::optional<std::uint64_t>lastSerialAdmission()const noexcept{return shared_.lastSerialAdmission();}
 const auto&shared()const noexcept{return shared_;}const auto&serialClock()const noexcept{return clock_;}
 std::optional<clock::Counters>actualCounters()const noexcept{return counters();}
 unsigned lastDelayInstructions()const noexcept{return delay_;}std::uint64_t ticks()const noexcept{return ticks_;}
 Status status()const noexcept{return status_;}
};
}

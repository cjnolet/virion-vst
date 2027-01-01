#pragma once
#include "ti2_canonical_serial_producer.hpp"
#include "ti2_canonical_irq_arbitration.hpp"
#include "ti2_canonical_resource_execution.hpp"
#include "ti2_canonical_resource_irq_timing.hpp"

namespace virion::ti2::canonical_esai_serial_clock {template<class Writes,std::size_t Capacity>class Binding;}

namespace virion::ti2::canonical_serial_resource {
using namespace canonical_serial_sync;
namespace irq=canonical_irq_arbitration;
namespace resource=canonical_resource_execution;
enum class Status {ready,applied,blockedClock,yielded,invalidInput,clock,arbitration,producer,resource,body,capacity};

// A concrete join of the existing native serial cursor, ESAI producer, resource
// DMA0 and both actual handlers. Only DMA18 and last-slot3E requests are owned.
// All inputs use an authenticated retired-instruction epoch, never host time.
// The ordered pending snapshot is mandatory even when empty. No foreign IRQ,
// free-running serial clock, ESAI DMA, or unannotated caller is inferred.
template<class Writes=wave_cache::Writes,std::size_t Capacity=64>class Binding {
 template<class,std::size_t>friend class canonical_esai_serial_clock::Binding;
 bool serialBeforeDMA_=false;
 Session<Writes,Capacity> serial_{};
 canonical_serial_producer::Producer<Capacity> producer_{};
 irq::Arbiter<Capacity> arbiter_{};
 resource::Execution resource_{};
 std::uint64_t initial_=0,dmaAdmissions_=0,serialAdmissions_=0,peripheralPreludes_=0;
 std::optional<std::uint64_t> lastDMA_{},lastSerial_{};
 std::size_t observedWrites_=0;
 Status status_=Status::invalidInput;
 irq::Context context()const noexcept{return {resource_.instructions,serial_.mode(),true,true};}
 bool synchronize()noexcept {
  if(serial_.retiredInstructions()>std::uint64_t(-1)-initial_)return false;
  resource_.instructions=initial_+serial_.retiredInstructions();
  resource_.mask=serial_.mode().mask;resource_.preventInterrupt=serial_.mode().prevented;
  return true;
 }
 bool publish(unsigned vector)noexcept {
  const auto s=arbiter_.publish(vector,irq::Publication::peripheralAfterPrelude,context());
  return s==irq::Status::queued||s==irq::Status::coalesced;
 }
 template<class Read>Status dmaHandler(const Read&read,std::uint64_t budget,std::uint64_t&consumed)noexcept {
  // The Session's only scheduled event was consumed by the previous step.
  // Keeping its body phase retains the interrupted caller without replay.
  if(serial_.clock_.size()||serial_.mode_.processing!=Processing::ordinary)return Status::invalidInput;
  const auto timing=canonical_resource_irq_timing::trace(read,serial_.writes_);if(!timing.known)return Status::resource;
  auto registers=serial_.state_;auto writes=serial_.writes_;auto execution=resource_;
  const auto result=resource::interrupt0(registers,execution,read,writes,budget);
  if(result==resource::Result::budget)return Status::yielded;
  if(result!=resource::Result::applied)return Status::resource;
  if(execution.instructions<=resource_.instructions||!execution.preventInterrupt)return Status::clock;
  if(!producer_.completeThrough(execution.instructions))return Status::blockedClock;
  const auto input=producer_.clock_.next();
  if(input&&input->at<=execution.instructions)return Status::producer;
  consumed=execution.instructions-resource_.instructions;
  if(consumed!=timing.instructions||consumed>std::uint64_t(-1)-serial_.retired_||timing.cycles>std::uint64_t(-1)-serial_.retiredCycles_)return Status::clock;
  auto policy=arbiter_;const auto decision=policy.before(context());
  if(decision.status!=irq::Status::admit||decision.vector!=0x18||policy.admit(decision)!=irq::Status::handlerRequired)return Status::arbitration;
  auto mode=serial_.mode_;mode.prevented=true;
  if(policy.completeHandler(0x18,{execution.instructions,mode,true,true})!=irq::Status::ready)return Status::arbitration;
  lastDMA_=resource_.instructions;++dmaAdmissions_;
  serial_.state_=registers;serial_.writes_=writes;serial_.retired_+=consumed;serial_.retiredCycles_+=timing.cycles;
  serial_.mode_=mode;serial_.releasePrevention_=true;
  resource_=execution;arbiter_=policy;return Status::ready;
 }
public:
 Status begin(unsigned entry,const Registers&r,const Writes&w,
              const canonical_serial_producer::Snapshot&actualSerial,
              const resource::Execution&actualResource,Mode mode,
              const irq::Pending*pending,std::size_t pendingCount,bool allSourcesKnown)noexcept {
  if(!actualResource.prepared||!actualResource.channel.valid()||actualResource.mask!=mode.mask||
     actualResource.preventInterrupt!=mode.prevented||mode.processing!=Processing::ordinary||
     (!pending&&pendingCount)||pendingCount>Capacity)return Status::invalidInput;
  const auto clockNow=actualResource.clock.now();const auto clockNext=actualResource.clock.next();
  if(!clockNow||*clockNow>actualResource.instructions||
     (actualResource.channel.active?(actualResource.clock.size()!=1||!clockNext||clockNext->token!=0x18||clockNext->at!=actualResource.channel.completionAt):actualResource.clock.size()!=0))return Status::invalidInput;
  unsigned dma=0,serial=0;for(std::size_t i=0;i<pendingCount;++i){dma+=pending[i].vector==0x18;serial+=pending[i].vector==0x3e;}
  if(dma!=unsigned(actualResource.channel.interruptPending)||serial!=actualSerial.pendingLastSlot)return Status::invalidInput;
  Binding next;
  if(next.producer_.prepareActual(actualSerial,actualResource.instructions)!=canonical_serial_producer::Status::ready)return Status::producer;
  if(next.serial_.begin(entry,r,w,mode)!=canonical_serial_sync::Status::ready)return Status::body;
  if(next.arbiter_.prepareActual({actualResource.instructions,mode,true,true},pending,pendingCount,allSourcesKnown)!=irq::Status::ready)return Status::arbitration;
  next.resource_=actualResource;next.initial_=actualResource.instructions;next.observedWrites_=w.size();next.status_=Status::ready;
  *this=next;return status_;
 }
 bool admitTickAt(std::uint64_t at)noexcept{return producer_.schedule(at,{canonical_serial_producer::InputKind::serialTick,0});}
 bool admitTransmitWriteAt(std::uint64_t at,unsigned transmitter)noexcept{return producer_.schedule(at,{canonical_serial_producer::InputKind::transmitWrite,transmitter});}
 bool certifyThrough(std::uint64_t at)noexcept{return producer_.certifyThrough(at);}
 template<class Read>Status resume(Registers&r,Writes&w,resource::Execution&execution,const Read&read,std::uint64_t budget,bool stopAfterHandler=false)noexcept {
  if(status_!=Status::ready&&status_!=Status::blockedClock&&status_!=Status::yielded)return status_;
  status_=Status::ready;
  while(budget){
   if(!synchronize())return status_=Status::clock;
   const auto boundary=resource_.instructions;const auto mode=serial_.mode();
   if(!producer_.completeThrough(boundary))return status_=Status::blockedClock;
   const auto decision=arbiter_.before(context());
   if(decision.status==irq::Status::admit&&decision.vector==0x18){
    std::uint64_t consumed=0;const auto s=dmaHandler(read,budget,consumed);
    if(s!=Status::ready)return status_=s;budget-=consumed;if(stopAfterHandler)return status_=Status::yielded;continue;
   }
   const bool serialIRQ=decision.status==irq::Status::admit&&decision.vector==0x3e;
   if(!serialIRQ&&decision.status!=irq::Status::handlerRequired&&decision.status!=irq::Status::prevented&&
      decision.status!=irq::Status::masked&&decision.status!=irq::Status::runPeripherals)return status_=Status::arbitration;
   if(decision.status==irq::Status::handlerRequired&&decision.vector!=0x3e)return status_=Status::arbitration;
   if(serialIRQ){
    if(!producer_.state_.pendingLastSlot||arbiter_.admit(decision)!=irq::Status::handlerRequired)return status_=Status::arbitration;
    --producer_.state_.pendingLastSlot;++serialAdmissions_;lastSerial_=boundary;
   }
   const auto dmaPrelude=[&]()noexcept{const bool pendingBefore=resource_.channel.interruptPending;const auto visitor=[&](const auto&e,auto&)noexcept{return canonical_resource_dma::complete(e,resource_.channel,serial_.writes_)==canonical_resource_dma::TransferStatus::applied;};if(!resource_.clock.advanceTo(boundary,1,visitor))return Status::resource;if(!pendingBefore&&resource_.channel.interruptPending&&!publish(0x18))return Status::arbitration;return Status::ready;};
   if(decision.executePeripherals){++peripheralPreludes_;if(!serialBeforeDMA_){const auto s=dmaPrelude();if(s!=Status::ready)return status_=s;}}
   const auto scheduled=producer_.clock_.next();
   if(!decision.executePeripherals&&scheduled&&scheduled->at<=boundary)return status_=Status::producer;
   const auto serialBefore=producer_.snapshot().pendingLastSlot;
   if(producer_.advanceBoundary(boundary,mode,serialIRQ)!=canonical_serial_producer::Status::ready)return status_=Status::producer;
   const auto serialAfter=producer_.snapshot().pendingLastSlot;
   if(serialAfter<serialBefore)return status_=Status::arbitration;
   for(unsigned i=serialBefore;i<serialAfter;++i)if(!publish(0x3e))return status_=Status::arbitration;
   if(decision.executePeripherals&&serialBeforeDMA_){const auto s=dmaPrelude();if(s!=Status::ready)return status_=s;}
   const auto retired=serial_.retiredInstructions();
   if(!serial_.schedule(retired,{EventKind::publication,Space::x,0xffffb3,producer_.snapshot().status,{}}))return status_=Status::clock;
   if(serialIRQ&&!serial_.schedule(retired,{EventKind::admittedLastSlotIRQ,Space::x,0,0,mode}))return status_=Status::clock;
   if(!serial_.certifyThrough(retired))return status_=Status::clock;
   const auto current=[&](Space s,unsigned a)->std::optional<Word>{if(s==Space::x&&a==0xffffb5)return producer_.snapshot().control;if(s==Space::x&&a==0xffffb3)return producer_.snapshot().status;return read(s,a);};
   const auto body=serial_.resume(r,w,current,1);--budget;
   if(body!=canonical_serial_sync::Status::yielded&&body!=canonical_serial_sync::Status::applied)return status_=Status::body;
   if(!synchronize())return status_=Status::clock;
   const auto&staged=serial_.provisionalWrites();
   for(;observedWrites_<staged.size();++observedWrites_){const auto*e=staged.at(observedWrites_);if(e&&e->address==0xffffb5u&&producer_.cpuControlWrite(e->value)!=canonical_serial_producer::Status::ready)return status_=Status::producer;}
   if(mode.processing==Processing::longInterrupt&&serial_.mode().processing==Processing::ordinary){
    if(arbiter_.completeHandler(0x3e,context())!=irq::Status::ready)return status_=Status::arbitration;
   }
   if(body==canonical_serial_sync::Status::applied){execution=resource_;return status_=Status::applied;}
  }
  return status_=Status::yielded;
 }
 const Session<Writes,Capacity>&session()const noexcept{return serial_;}
 const auto&producer()const noexcept{return producer_;}const auto&arbiter()const noexcept{return arbiter_;}
 const resource::Execution&provisionalExecution()const noexcept{return resource_;}
 Status status()const noexcept{return status_;}
 std::uint64_t dmaAdmissions()const noexcept{return dmaAdmissions_;}std::uint64_t serialAdmissions()const noexcept{return serialAdmissions_;}
 std::uint64_t peripheralPreludes()const noexcept{return peripheralPreludes_;}
 std::optional<std::uint64_t>lastDMAAdmission()const noexcept{return lastDMA_;}std::optional<std::uint64_t>lastSerialAdmission()const noexcept{return lastSerial_;}
};
}

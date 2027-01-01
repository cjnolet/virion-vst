#pragma once
#include "ti2_canonical_serial_sync.hpp"

namespace virion::ti2::canonical_serial_producer {
using namespace canonical_serial_sync;
enum class Status {ready,applied,blockedClock,yielded,unsupportedArbitration,unsupportedInterrupt,unsupportedDMA,invalidInput,invalidClock,capacity,body};
// Actual transmitter state at an annotated CPU boundary. These fields cannot
// be inferred from a reset C++ object or the host's sample position. Audio words
// are owned by the output/DMA pipeline; this owner produces serial status and
// last-slot requests, not transmitted audio. Other status producers must be
// supplied separately before they can join this isolated serial boundary.
struct Snapshot {
 Word control=0,clockControl=0,status=0;
 unsigned slot=0,slotMaskA=0,slotMaskB=0,writtenTX=0,pendingLastSlot=0;
 bool prepared=false,noOtherStatusSources=false,transmitDMAInactive=false,exclusiveLastSlotInterrupts=false;
 bool valid()const noexcept{return prepared&&wave_cache::word(control)&&wave_cache::word(clockControl)&&wave_cache::word(status)&&slot<=((unsigned(clockControl)&0x3e00u)>>9)&&slotMaskA<=0xffffu&&slotMaskB<=0xffffu&&writtenTX<=0x3fu&&pendingLastSlot<=1024;}
};
enum class InputKind {serialTick,transmitWrite};
struct Input {InputKind kind=InputKind::serialTick;unsigned transmitter=0;};

// Native ESAI transmit status/request algorithm, recovered from the original
// execTX/writeTX/writeTransmitControlRegister owners. Clock inputs are explicit
// admissions on the fully annotated retired-instruction timeline. They mean
// the serial peripheral actually executes there, not merely that wall/host time
// passed. No 2133 estimate, inferred PCTL phase or instruction/cycle conversion.
template<std::size_t Capacity=64>class Producer {
 template<class,std::size_t>friend class canonical_serial_resource::Binding;
 Snapshot state_{};dsp_lab::runtime::FixedEventClock<unsigned,Capacity> clock_{};
 std::array<Input,Capacity> inputs_{};std::array<bool,Capacity> used_{};
 std::optional<std::uint64_t> completeThrough_{};Status status_=Status::invalidInput;
 static unsigned bits(Word w)noexcept{return unsigned(w)&0xffffffu;}
 static Word word(unsigned w)noexcept{return Word(dsp_lab::sign_extend(w&0xffffffu,24));}
 bool tick(unsigned actualMask)noexcept{
  const unsigned enabled=bits(state_.control)&0x3fu;if(!enabled)return true;
  unsigned status=bits(state_.status);const bool active=state_.slot<16?(state_.slotMaskA&(1u<<state_.slot)):(state_.slotMaskB&(1u<<(state_.slot-16)));
  if(active){if((state_.writtenTX&enabled)!=enabled)status|=0x4000u;status|=0x8000u;status|=(state_.slot&1u)?0x20000u:0x10000u;status&=~((state_.slot&1u)?0x10000u:0x20000u);state_.writtenTX=0;}
  status=state_.slot?status&~0x2000u:status|0x2000u;state_.status=word(status);
  if(++state_.slot>((bits(state_.clockControl)&0x3e00u)>>9)){state_.slot=0;if(bits(state_.control)&0x800000u){if(actualMask<3||!state_.pendingLastSlot){if(state_.pendingLastSlot==1024){status_=Status::capacity;return false;}++state_.pendingLastSlot;}}}
  if(active&&(((status&0x4000u)&&(bits(state_.control)&0x100000u))||((status&0x10000u)&&(bits(state_.control)&0x200000u))||(bits(state_.control)&0x400000u))){status_=Status::unsupportedInterrupt;return false;}
  return true;
 }
 void writeTX(unsigned index)noexcept{state_.writtenTX|=1u<<index;if(state_.writtenTX==(bits(state_.control)&0x3fu))state_.status=word(bits(state_.status)&~0x3c000u);}
public:
 Status prepareActual(const Snapshot& actual,std::uint64_t actualInstructions)noexcept{
  if(!actual.valid())return Status::invalidInput;if(!actual.noOtherStatusSources)return Status::blockedClock;if(!actual.transmitDMAInactive)return Status::unsupportedDMA;
  state_=actual;clock_.reset(actualInstructions);used_.fill(false);completeThrough_.reset();status_=Status::ready;return status_;
 }
 bool schedule(std::uint64_t actualBoundary,Input input)noexcept{
  if(status_!=Status::ready||(input.kind!=InputKind::serialTick&&input.kind!=InputKind::transmitWrite)||(input.kind==InputKind::transmitWrite&&input.transmitter>=6)||(completeThrough_&&actualBoundary<=*completeThrough_))return false;
  for(unsigned i=0;i<Capacity;++i)if(!used_[i]){if(!clock_.scheduleAt(actualBoundary,i))return false;used_[i]=true;inputs_[i]=input;return true;}return false;
 }
 bool certifyThrough(std::uint64_t actualBoundary)noexcept{if(status_!=Status::ready||(completeThrough_&&actualBoundary<*completeThrough_)||!clock_.now()||actualBoundary<*clock_.now())return false;completeThrough_=actualBoundary;return true;}
 bool completeThrough(std::uint64_t boundary)const noexcept{return completeThrough_&&boundary<=*completeThrough_;}
 // This path corresponds to the original CPU peripheral prelude: IRQ entry,
 // long IRQ bodies and the one instruction after RTI do not execute ESAI. A
 // producer that admits a tick at such a boundary needs a different, explicit
 // board-clock domain; it cannot silently reuse this one.
 Status advanceBoundary(std::uint64_t actualBoundary,const Mode& mode,bool cpuAdmitsIRQ)noexcept{
  if(status_!=Status::ready)return status_;if(mode.arithmetic||mode.mask>3)return status_=Status::invalidInput;if(!completeThrough(actualBoundary))return Status::blockedClock;
  const bool mayExecutePeripheral=!cpuAdmitsIRQ&&mode.processing==Processing::ordinary&&!mode.prevented;
  if(!clock_.advanceTo(actualBoundary,Capacity,[&](const auto&e,auto&){const auto input=inputs_[e.token];if(e.at!=actualBoundary){status_=Status::invalidClock;return false;}if(input.kind==InputKind::serialTick){if(!mayExecutePeripheral){status_=Status::invalidClock;return false;}if(!tick(mode.mask))return false;}else writeTX(input.transmitter);used_[e.token]=false;return true;})){if(status_==Status::ready)status_=Status::invalidClock;return status_;}return Status::ready;
 }
 bool admitsLastSlot(const Mode& mode)const noexcept{return state_.pendingLastSlot&&mode.mask<3&&mode.processing==Processing::ordinary&&!mode.prevented;}
 Status consumeAdmission()noexcept{if(!state_.exclusiveLastSlotInterrupts)return Status::unsupportedArbitration;if(!state_.pendingLastSlot)return Status::invalidInput;--state_.pendingLastSlot;return Status::ready;}
 Status cpuControlWrite(Word value)noexcept{if(!wave_cache::word(value))return Status::invalidInput;if((bits(value)&0x3fu)!=(bits(state_.control)&0x3fu))return Status::invalidClock;state_.control=value;state_.status=word(bits(state_.status)&~0x4000u);return Status::ready;}
 const Snapshot& snapshot()const noexcept{return state_;}Status status()const noexcept{return status_;}
};

// Resumable native call binding. Absolute time can share a declared retired-
// instruction epoch with resource_execution. Joining IRQ queues, DMA, clocks
// and unannotated frame owners still requires their actual outer arbitration.
// Caller regs/journal publish only after the body completes. The provisional
// producer snapshot and Session remain caller-owned across blocked/yielded.
template<class Writes=wave_cache::Writes,std::size_t Capacity=64>class Binding {
 Session<Writes,Capacity> session_{};Producer<Capacity> producer_{};
 std::uint64_t initialInstructions_=0,admissions_=0;std::optional<std::uint64_t> lastAdmission_{};std::size_t observedWrites_=0;Status status_=Status::invalidInput;canonical_serial_sync::Status bodyStatus_=canonical_serial_sync::Status::invalidInput;
public:
 Status begin(unsigned entry,const Registers&r,const Writes&w,const Snapshot&actual,std::uint64_t actualInstructions,Mode mode)noexcept{
  status_=Status::invalidInput;if(mode.processing!=Processing::ordinary||!actual.exclusiveLastSlotInterrupts)return status_=Status::unsupportedArbitration;auto admitted=producer_.prepareActual(actual,actualInstructions);if(admitted!=Status::ready)return status_=admitted;
  bodyStatus_=session_.begin(entry,r,w,mode);if(bodyStatus_!=canonical_serial_sync::Status::ready)return status_=Status::body;initialInstructions_=actualInstructions;admissions_=0;lastAdmission_.reset();observedWrites_=w.size();status_=Status::ready;return status_;
 }
 bool admitTickAt(std::uint64_t at)noexcept{return producer_.schedule(at,{InputKind::serialTick,0});}
 bool admitTransmitWriteAt(std::uint64_t at,unsigned transmitter)noexcept{return producer_.schedule(at,{InputKind::transmitWrite,transmitter});}
 bool certifyThrough(std::uint64_t at)noexcept{return producer_.certifyThrough(at);}
 template<class Read>Status resume(Registers&r,Writes&w,const Read&read,std::uint64_t maximumInstructions)noexcept{
  if(status_!=Status::ready&&status_!=Status::blockedClock&&status_!=Status::yielded)return status_;status_=Status::ready;
  while(maximumInstructions--){const auto retired=session_.retiredInstructions();if(retired>std::uint64_t(-1)-initialInstructions_){status_=Status::invalidClock;return status_;}const auto boundary=initialInstructions_+retired;
   if(!producer_.completeThrough(boundary)){status_=Status::blockedClock;return status_;}const auto mode=session_.mode();const bool irq=producer_.admitsLastSlot(mode);
   if(irq&&!producer_.snapshot().exclusiveLastSlotInterrupts){status_=Status::unsupportedArbitration;return status_;}
   status_=producer_.advanceBoundary(boundary,mode,irq);if(status_!=Status::ready)return status_;
   if(!session_.schedule(retired,{EventKind::publication,Space::x,0xffffb3,producer_.snapshot().status,{}})){status_=Status::invalidClock;return status_;}
   if(irq){status_=producer_.consumeAdmission();if(status_!=Status::ready)return status_;++admissions_;lastAdmission_=boundary;if(!session_.schedule(retired,{EventKind::admittedLastSlotIRQ,Space::x,0,0,mode})){status_=Status::invalidClock;return status_;}}
   if(!session_.certifyThrough(retired)){status_=Status::invalidClock;return status_;}
   const auto current=[&](Space s,unsigned a)->std::optional<Word>{if(s==Space::x&&a==0xffffb5)return producer_.snapshot().control;if(s==Space::x&&a==0xffffb3)return producer_.snapshot().status;return read(s,a);};
   bodyStatus_=session_.resume(r,w,current,1);if(bodyStatus_!=canonical_serial_sync::Status::yielded&&bodyStatus_!=canonical_serial_sync::Status::applied){status_=Status::body;return status_;}
   const auto& staged=session_.provisionalWrites();for(;observedWrites_<staged.size();++observedWrites_){const auto*e=staged.at(observedWrites_);if(e&&e->address==0xffffb5u){status_=producer_.cpuControlWrite(e->value);if(status_!=Status::ready)return status_;}}
   if(bodyStatus_==canonical_serial_sync::Status::applied){status_=Status::applied;return status_;}
  }
  status_=Status::yielded;return status_;
 }
 const Producer<Capacity>& producer()const noexcept{return producer_;}const Session<Writes,Capacity>& session()const noexcept{return session_;}Status status()const noexcept{return status_;}canonical_serial_sync::Status bodyStatus()const noexcept{return bodyStatus_;}
 std::uint64_t admittedInterrupts()const noexcept{return admissions_;}std::optional<std::uint64_t> lastAdmissionAt()const noexcept{return lastAdmission_;}
 std::optional<std::uint64_t> actualInstructions()const noexcept{const auto retired=session_.retiredInstructions();return retired>std::uint64_t(-1)-initialInstructions_?std::nullopt:std::optional<std::uint64_t>(initialInstructions_+retired);}
};
}

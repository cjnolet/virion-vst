#pragma once
#include "ti2_canonical_clock.hpp"
#include <dsp_lab/runtime_event_clock.hpp>
#include <limits>

namespace virion::ti2::canonical_serial_resource {template<class Writes,std::size_t Capacity>class Binding;}

namespace virion::ti2::canonical_serial_sync {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;
enum class Status {ready,applied,blocked,yielded,invalidInput,missingWord,invalidAddress,capacity,invalidEvent};
// This projection contains actual caller-owned mode context, never a fabricated
// SR. IRQ admission also requires the real processing/prevention state.
enum class Processing {ordinary,longInterrupt,other};
struct Mode {unsigned arithmetic=0,mask=3;Processing processing=Processing::ordinary;bool prevented=false;};
struct OpaqueReturn {
 std::uint64_t instructions=0,cycles=0;Mode actualReturnedMode{};
 bool prepared=false,continuationPreserved=false,statusPreserved=false,safeStack=false,eventsCompleteThroughReturn=false,fast=false;
};
struct Port {Space space;unsigned address;};
inline constexpr std::array<Port,6> ports{{{Space::x,0xffffb3},{Space::x,0xffffb5},{Space::x,0xfffffd},{Space::y,0xffff98},{Space::y,0xffff96},{Space::x,0xffffd7}}};
using PeripheralState=canonical_bus::Peripherals;
enum class EventKind {publication,context,admittedLastSlotIRQ};
struct Event {EventKind kind=EventKind::publication;Space space=Space::x;unsigned address=0;Word value=0;Mode mode{};};

// Fixed native owners for 5206D/52089/52000/5200A and the concrete vector3E
// ->52012 handler. Time units are retired instructions, including vector JSR;
// they are NOT cycles or hardware time. The producer explicitly certifies that
// every external event at/before a boundary has been supplied. Empty queues do
// not establish that fact. No TFS transition ever creates an IRQ here.
//
// Session owns provisional state, CPU writes, and peripheral readback. External
// publications supersede previous CPU writes in readback but are not themselves
// native writes. Only a completed transaction publishes registers/journal. On
// blocked/yielded the same session can be resumed after more events/horizon.
// Keep the initial RAM snapshot stable throughout a session. Do not replay its
// ordered CPU-I/O journal over later external publications: final peripheral
// readback belongs to peripheralState(). A large caller-owned journal is needed
// by the 8192-word clear. There is no allocation, firmware execution or decoder.
template<class Writes=wave_cache::Writes,std::size_t EventCapacity=64>class Session {
 template<class,std::size_t>friend class canonical_serial_resource::Binding;
 enum class Phase {sumLoad,sumOperand,sum,positiveReturn,countLoad,decrement,negativeReturn,countStore,countPositiveReturn,selectMode,pllBase,testMode,conditionalSubtract,offsetLoad,offsetAdd,pllRead,pllCompare,pllEqualReturn,pllWrite,toConfigure,configRead,configMask,configMode,configEight,configTest,configZero,configPositive,configNop,configRccr,configTccr,clearBase,clearZero,clearBegin,clearWord,toWait,enable,waitHigh,waitLow,writeZero,writeThree,waitA,waitALow,waitAHigh,returnBody,irqVector,irqR7,irqNop,irqStore,irqDisable,irqReturn,finished};
 Registers state_{};Writes writes_{};PeripheralState peripheral_{};Mode mode_{},savedMode_{};Phase phase_=Phase::finished,returnPhase_=Phase::finished;
 dsp_lab::runtime::FixedEventClock<unsigned,EventCapacity> clock_{};std::array<Event,EventCapacity> events_{};std::array<bool,EventCapacity> used_{};
 Status status_=Status::invalidInput;std::optional<std::uint64_t> completeThrough_{};std::uint64_t retired_=0,retiredCycles_=0;unsigned entry_=0,remaining_=0;bool alternate_=false,zero_=false,positive_=false,equal_=false,releasePrevention_=false,fastOrdinaryPending_=false,fastCompletionPending_=false;
 static bool validMode(const Mode&m)noexcept{return !m.arithmetic&&m.mask<=3;}
 static int portIndex(Space s,unsigned a)noexcept{for(unsigned i=0;i<ports.size();++i)if(ports[i].space==s&&ports[i].address==a)return int(i);return -1;}
 template<class Read>Word get(Space s,unsigned a,const Read&read)noexcept{
  const int i=portIndex(s,a);if(i>=0){auto value=peripheral_.read(s,a);if(!value){value=read(s,a);if(!value||!wave_cache::word(*value)){status_=Status::missingWord;return 0;}if(peripheral_.writeKey(*canonical_bus::key(s,a),*value)!=canonical_bus::Status::applied){status_=Status::invalidAddress;return 0;}}return *value;}
  const auto k=canonical_bus::key(s,a);if(!k){status_=Status::invalidAddress;return 0;}auto v=writes_.latest(*k);if(!v)v=read(s,a);if(!v||!wave_cache::word(*v)){status_=Status::missingWord;return 0;}return *v;
 }
 void put(Space s,unsigned a,Word v)noexcept{if(status_!=Status::ready)return;const auto k=canonical_bus::key(s,a);if(!k){status_=Status::invalidAddress;return;}if(!writes_.stage(*k,v)){status_=Status::capacity;return;}const int i=portIndex(s,a);if(i>=0&&peripheral_.writeKey(*k,v)!=canonical_bus::Status::applied)status_=Status::invalidAddress;}
 void b1(unsigned v)noexcept{state_.b=dsp_lab::sign_extend((std::uint64_t(state_.b)&0xff000000ffffffu)|(std::uint64_t(v&0xffffffu)<<24),56);}
 bool accept(const Event&e)noexcept{
  if(e.kind==EventKind::publication){const int i=portIndex(e.space,e.address);if(i<0||!wave_cache::word(e.value))return false;return peripheral_.writeKey(*canonical_bus::key(e.space,e.address),e.value)==canonical_bus::Status::applied;}
  if(e.kind==EventKind::context){if(!validMode(e.mode)||mode_.processing==Processing::longInterrupt)return false;mode_=e.mode;releasePrevention_=mode_.processing==Processing::ordinary&&mode_.prevented;return true;}
  if(e.kind!=EventKind::admittedLastSlotIRQ||!validMode(e.mode)||e.mode.mask!=mode_.mask||e.mode.processing!=mode_.processing||e.mode.prevented!=mode_.prevented||mode_.mask==3||mode_.processing!=Processing::ordinary||mode_.prevented)return false;
  savedMode_=mode_;mode_.processing=Processing::longInterrupt;returnPhase_=phase_;phase_=Phase::irqVector;return true;
 }
 template<class Read>void instruction(const Read&read)noexcept{
  using namespace canonical_clock::detail;if(releasePrevention_&&mode_.processing!=Processing::longInterrupt){mode_.prevented=false;releasePrevention_=false;}const auto next=[&](Phase p){phase_=p;};
  switch(phase_){
  case Phase::sumLoad:state_.a=I(get(Space::x,0x482be,read))*unit;next(Phase::sumOperand);break;
  case Phase::sumOperand:state_.x0=get(Space::x,0x482bf,read);next(Phase::sum);break;
  case Phase::sum:state_.a=wrap(state_.a+I(state_.x0)*unit);next(Phase::positiveReturn);break;
  case Phase::positiveReturn:next(state_.a>0?Phase::returnBody:Phase::countLoad);break;
  case Phase::countLoad:state_.b=I(get(Space::y,0x52059,read))*unit;next(Phase::decrement);break;
  case Phase::decrement:state_.b=wrap(state_.b-unit);next(Phase::negativeReturn);break;
  case Phase::negativeReturn:next(state_.b<0?Phase::returnBody:Phase::countStore);break;
  case Phase::countStore:put(Space::y,0x52059,transfer(state_.b));next(Phase::countPositiveReturn);break;
  case Phase::countPositiveReturn:next(state_.b>0?Phase::returnBody:Phase::selectMode);break;
  case Phase::selectMode:state_.b=I(get(Space::x,0x4806f,read))*unit;next(Phase::pllBase);break;
  case Phase::pllBase:state_.a=I(raw(alternate_?0xb40095:0xb400a2))*unit;next(Phase::testMode);break;
  case Phase::testMode:zero_=state_.b==0;state_.x0=alternate_?0x14:0x15;next(Phase::conditionalSubtract);break;
  case Phase::conditionalSubtract:if(zero_)state_.a=wrap(state_.a-I(state_.x0)*unit);next(Phase::offsetLoad);break;
  case Phase::offsetLoad:state_.x0=get(Space::x,0x5205a,read);next(Phase::offsetAdd);break;
  case Phase::offsetAdd:state_.a=wrap(state_.a+I(state_.x0)*unit);next(Phase::pllRead);break;
  case Phase::pllRead:state_.y0=get(Space::x,0xfffffd,read);next(Phase::pllCompare);break;
  case Phase::pllCompare:equal_=state_.a==I(state_.y0)*unit;next(Phase::pllEqualReturn);break;
  case Phase::pllEqualReturn:next(equal_?Phase::returnBody:Phase::pllWrite);break;
  case Phase::pllWrite:put(Space::x,0xfffffd,transfer(state_.a));next(alternate_?Phase::configRead:Phase::toConfigure);break;
  case Phase::toConfigure:next(Phase::configRead);break;
  case Phase::configRead:b1(bits(get(Space::y,0xffff98,read)));next(Phase::configMask);break;
  case Phase::configMask:b1(bits(high(state_.b))&0xfffff0u);next(Phase::configMode);break;
  case Phase::configMode:state_.a=I(get(Space::x,0x4806f,read))*unit;next(Phase::configEight);break;
  case Phase::configEight:state_.x0=8;next(Phase::configTest);break;
  case Phase::configTest:zero_=state_.a==0;positive_=state_.a>0;state_.x1=9;next(Phase::configZero);break;
  case Phase::configZero:if(zero_)b1(bits(high(state_.b))|bits(state_.x0));next(Phase::configPositive);break;
  case Phase::configPositive:if(positive_)b1(bits(high(state_.b))|bits(state_.x1));next(Phase::configNop);break;
  case Phase::configNop:next(Phase::configRccr);break;
  case Phase::configRccr:put(Space::y,0xffff98,high(state_.b));next(Phase::configTccr);break;
  case Phase::configTccr:put(Space::y,0xffff96,high(state_.b));next(Phase::clearBase);break;
  case Phase::clearBase:state_.r[0]=0x4a000;next(Phase::clearZero);break;
  case Phase::clearZero:state_.b=0;state_.x0=0x2000;next(Phase::clearBegin);break;
  case Phase::clearBegin:remaining_=0x2000;next(Phase::clearWord);break;
  case Phase::clearWord:{put(Space::y,state_.r[0],transfer(state_.b));const auto at=dsp_lab::runtime::advanceDsp56300Address24(state_.r[0],1,state_.m[0],dsp_lab::runtime::AddressDirection::add);if(!at){status_=Status::invalidAddress;break;}state_.r[0]=*at;if(!--remaining_)next(Phase::toWait);break;}
  case Phase::toWait:next(Phase::enable);break;
  case Phase::enable:{const auto v=get(Space::x,0xffffb5,read);put(Space::x,0xffffb5,raw(bits(v)|0x800000u));next(Phase::waitHigh);break;}
  case Phase::waitHigh:if(bits(get(Space::x,0xffffb3,read))&0x2000u)next(Phase::waitLow);break;
  case Phase::waitLow:if(!(bits(get(Space::x,0xffffb3,read))&0x2000u))next(Phase::writeZero);break;
  case Phase::writeZero:put(Space::x,0xffffd7,0);next(Phase::writeThree);break;
  case Phase::writeThree:put(Space::x,0xffffd7,3);next(Phase::returnBody);break;
  case Phase::waitA:next(bits(get(Space::x,0xffffb3,read))&0x2000u?Phase::waitALow:Phase::waitAHigh);break;
  case Phase::waitALow:if(!(bits(get(Space::x,0xffffb3,read))&0x2000u))next(Phase::waitAHigh);break;
  case Phase::waitAHigh:if(bits(get(Space::x,0xffffb3,read))&0x2000u)next(Phase::returnBody);break;
  case Phase::returnBody:next(Phase::finished);break;
  case Phase::irqVector:next(Phase::irqR7);break;
  case Phase::irqR7:state_.r[7]=0x4a000;next(Phase::irqNop);break;
  case Phase::irqNop:next(Phase::irqStore);break;
  case Phase::irqStore:put(Space::x,0x17,raw(state_.r[7]));next(Phase::irqDisable);break;
  case Phase::irqDisable:{const auto v=get(Space::x,0xffffb5,read);put(Space::x,0xffffb5,raw(bits(v)&0x7fffffu));next(Phase::irqReturn);break;}
  case Phase::irqReturn:mode_=savedMode_;mode_.prevented=true;releasePrevention_=true;next(returnPhase_);break;
  case Phase::finished:status_=Status::invalidInput;break;
  }
 }
public:
 Status begin(unsigned entry,const Registers&r,const Writes&w,Mode mode)noexcept{
  if((entry!=0x5206d&&entry!=0x52089&&entry!=0x52000&&entry!=0x5200a)||!validMode(mode))return Status::invalidInput;
  for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.n[i]>0xffffffu||r.m[i]>0xffffffu)return Status::invalidInput;
  if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return Status::invalidInput;
  state_=r;writes_=w;mode_=mode;peripheral_.prepareActual(nullptr,0);clock_.reset(0);used_.fill(false);completeThrough_.reset();retired_=retiredCycles_=0;entry_=entry;remaining_=0;fastOrdinaryPending_=fastCompletionPending_=false;releasePrevention_=mode_.processing==Processing::ordinary&&mode_.prevented;alternate_=entry==0x52089;phase_=entry==0x5206d?Phase::sumLoad:entry==0x52089?Phase::selectMode:entry==0x52000?Phase::enable:Phase::waitA;status_=Status::ready;return status_;
 }
 // Do not certify a boundary before all its publications/admissions are queued.
 bool certifyThrough(std::uint64_t boundary)noexcept{if(status_!=Status::ready&&status_!=Status::blocked&&status_!=Status::yielded)return false;if(completeThrough_&&boundary<*completeThrough_)return false;completeThrough_=boundary;return true;}
 bool schedule(std::uint64_t boundary,const Event&event)noexcept{if(status_!=Status::ready&&status_!=Status::blocked&&status_!=Status::yielded)return false;if(completeThrough_&&boundary<=*completeThrough_)return false;for(unsigned i=0;i<EventCapacity;++i)if(!used_[i]){if(!clock_.scheduleAt(boundary,i))return false;events_[i]=event;used_[i]=true;return true;}return false;}
 template<class Read>Status resume(Registers&r,Writes&w,const Read&read,std::uint64_t budget)noexcept{
  if(status_!=Status::ready&&status_!=Status::blocked&&status_!=Status::yielded)return status_;if(fastCompletionPending_)return Status::invalidInput;status_=Status::ready;
  while(phase_!=Phase::finished){if(!budget){status_=Status::yielded;return status_;}if(!completeThrough_||retired_>*completeThrough_){status_=Status::blocked;return status_;}
   if(!clock_.advanceTo(retired_,EventCapacity,[&](const auto&e,auto&){if(!accept(events_[e.token]))return false;used_[e.token]=false;return true;})){status_=Status::invalidEvent;return status_;}
   const auto cycles=nextInstructionCycles();if(!cycles||cycles>std::numeric_limits<std::uint64_t>::max()-retiredCycles_){status_=Status::invalidInput;return status_;}
   const bool fastOrdinary=fastOrdinaryPending_;instruction(read);if(status_!=Status::ready)return status_;retiredCycles_+=cycles;if(retired_==std::numeric_limits<std::uint64_t>::max()){status_=Status::invalidInput;return status_;}++retired_;--budget;if(fastOrdinary){fastOrdinaryPending_=false;fastCompletionPending_=true;releasePrevention_=true;if(phase_!=Phase::finished){status_=Status::yielded;return status_;}}
  }
  r=state_;w=writes_;status_=Status::applied;return status_;
 }
 // Adopt only a concrete completed native external IRQ. This operation
 // preserves this owner's private ordinary phase rather than manufacturing
 // its PC/CCR. The typed composing handler owns actual IRQ admission/return.
 Status adoptOpaqueInterrupt(const Registers&returned,const Writes&returnedWrites,const OpaqueReturn&actual,const canonical_bus::Seed*readbacks,std::size_t count)noexcept {
  if((status_!=Status::ready&&status_!=Status::blocked&&status_!=Status::yielded)||phase_==Phase::finished||mode_.processing!=Processing::ordinary||mode_.prevented||fastOrdinaryPending_||fastCompletionPending_||!actual.prepared||!actual.continuationPreserved||!actual.statusPreserved||!actual.safeStack||!actual.eventsCompleteThroughReturn||!actual.instructions||!actual.cycles||!validMode(actual.actualReturnedMode)||actual.actualReturnedMode.arithmetic!=mode_.arithmetic||actual.actualReturnedMode.mask!=mode_.mask||actual.actualReturnedMode.processing!=Processing::ordinary||!actual.actualReturnedMode.prevented||clock_.size()||(!readbacks&&count)||count>ports.size()||actual.instructions>std::numeric_limits<std::uint64_t>::max()-retired_||actual.cycles>std::numeric_limits<std::uint64_t>::max()-retiredCycles_)return Status::invalidInput;
  for(unsigned i=0;i<8;++i)if(returned.r[i]>0xffffffu||returned.n[i]>0xffffffu||returned.m[i]>0xffffffu)return Status::invalidInput;
  if(!wave_cache::word(returned.x0)||!wave_cache::word(returned.x1)||!wave_cache::word(returned.y0)||!wave_cache::word(returned.y1)||returned.a<-(I(1)<<55)||returned.a>=(I(1)<<55)||returned.b<-(I(1)<<55)||returned.b>=(I(1)<<55))return Status::invalidInput;
  auto next=*this;for(std::size_t i=0;i<count;++i){if(portIndex(readbacks[i].space,readbacks[i].address)<0||!wave_cache::word(readbacks[i].value)||next.peripheral_.writeKey(*canonical_bus::key(readbacks[i].space,readbacks[i].address),readbacks[i].value)!=canonical_bus::Status::applied)return Status::invalidInput;}
  next.state_=returned;next.writes_=returnedWrites;next.mode_=actual.actualReturnedMode;next.retired_+=actual.instructions;next.retiredCycles_+=actual.cycles;if(!next.completeThrough_||*next.completeThrough_<next.retired_)next.completeThrough_=next.retired_;next.fastOrdinaryPending_=actual.fast;next.releasePrevention_=!actual.fast;next.status_=Status::ready;*this=next;return status_;
 }
 bool fastOrdinaryRequired()const noexcept{return fastOrdinaryPending_;}bool fastOrdinaryCompletionRequired()const noexcept{return fastCompletionPending_;}
 // Called only after the actual shared arbiter accepted completeFastOrdinary.
 // These are relative native-session counters, never a guessed caller PC/SR.
 bool acknowledgeFastOrdinary(std::uint64_t actualRetired,const Mode&actualMode)noexcept {
  if(!fastCompletionPending_||actualRetired!=retired_||actualMode.arithmetic!=mode_.arithmetic||actualMode.mask!=mode_.mask||actualMode.processing!=mode_.processing||actualMode.prevented!=mode_.prevented)return false;fastCompletionPending_=false;return true;
 }
 // Recovered original-interpreter cycle annotations for these fixed native
 // owners. No decoder or instruction/cycle ratio enters the runtime.
 unsigned nextInstructionCycles()const noexcept {
  switch(phase_){
  case Phase::sumLoad:case Phase::sumOperand:case Phase::countLoad:case Phase::countStore:case Phase::selectMode:case Phase::pllBase:case Phase::testMode:case Phase::offsetLoad:case Phase::configMode:case Phase::configEight:case Phase::configTest:case Phase::clearBase:case Phase::clearZero:case Phase::writeZero:case Phase::writeThree:case Phase::returnBody:case Phase::irqR7:case Phase::irqStore:case Phase::irqReturn:return 3;
  case Phase::positiveReturn:case Phase::negativeReturn:case Phase::countPositiveReturn:case Phase::pllEqualReturn:case Phase::toConfigure:case Phase::toWait:case Phase::irqVector:return 4;
  case Phase::configMask:case Phase::enable:case Phase::irqDisable:return 2;
  case Phase::clearBegin:case Phase::waitHigh:case Phase::waitLow:case Phase::waitA:case Phase::waitALow:case Phase::waitAHigh:return 5;
  case Phase::finished:return 0;
  case Phase::sum:case Phase::decrement:case Phase::conditionalSubtract:case Phase::offsetAdd:case Phase::pllRead:case Phase::pllCompare:case Phase::pllWrite:case Phase::configRead:case Phase::configZero:case Phase::configPositive:case Phase::configNop:case Phase::configRccr:case Phase::configTccr:case Phase::clearWord:case Phase::irqNop:return 1;
  default:return 0;
  }
 }
 std::uint64_t retiredCycles()const noexcept{return retiredCycles_;}
 // The cold caller retains its numerical PC while the serial owner retires
 // the P52000 routine, including IRQ windows before the physical RTS.
 std::optional<unsigned> currentColdSyncPC()const noexcept {
  if(entry_!=0x52000||mode_.processing!=Processing::ordinary)return {};
  switch(phase_){
  case Phase::enable:return 0x52000;
  case Phase::waitHigh:return 0x52001;
  case Phase::waitLow:return 0x52003;
  case Phase::writeZero:return 0x52005;
  case Phase::writeThree:return 0x52007;
  case Phase::returnBody:return 0x52009;
  case Phase::finished:return status_==Status::applied?std::optional<unsigned>(0x51ff7):std::nullopt;
  default:return {};
  }
 }
 unsigned entry()const noexcept{return entry_;}
 Status status()const noexcept{return status_;}std::uint64_t retiredInstructions()const noexcept{return retired_;}const Registers&provisionalRegisters()const noexcept{return state_;}const Writes&provisionalWrites()const noexcept{return writes_;}const PeripheralState&peripheralState()const noexcept{return peripheral_;}const Mode&mode()const noexcept{return mode_;}
};
}

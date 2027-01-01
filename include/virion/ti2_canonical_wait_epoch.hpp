#pragma once
#include "ti2_canonical_output_frame.hpp"
#include "ti2_canonical_input_frame.hpp"
#include "ti2_canonical_budget_primitives.hpp"
#include "ti2_canonical_frame_utilities.hpp"

namespace virion::ti2::canonical_wait_epoch {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Status=canonical_program_supervisor::Status;using Result=canonical_program_supervisor::Result;
enum class Phase {output55257,budget55259,pollBegin5200A,pollFalling5200C,pollRising5200E,afterPoll5525F,retire55253,advance55254,complete53840};
struct Cursor {Registers registers;Phase phase=Phase::output55257;};
namespace detail {
struct ClearDescriptors {
 template<class Read,class Writes>
 canonical_frame_utilities::Status operator()(unsigned entry,Registers& registers,const Read& read,
                                              Writes& writes)const noexcept {
  using Utility=canonical_frame_utilities::Status;
  if(entry!=0x55435&&entry!=0x55440&&entry!=0x55452)return Utility::unsupportedCall;
  canonical_input_frame::detail::Descriptors calls;
  const auto status=canonical_postmix::process(entry,registers,read,writes,calls).status;
  switch(status){
  case Status::applied:return Utility::applied;
  case Status::missingWord:return Utility::missingWord;
  case Status::invalidAddress:return Utility::invalidAddress;
  case Status::unsupportedAddressing:return Utility::unsupportedAddressing;
  case Status::capacity:return Utility::capacity;
  default:return Utility::invalidInput;
  }
 }
};
template<class Read,class Writes>struct Machine:canonical_postmix::Machine<Read,Writes,canonical_input_frame::detail::Descriptors> {
 using Base=canonical_postmix::Machine<Read,Writes,canonical_input_frame::detail::Descriptors>;
 using Base::r;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::wrap;using Base::transfer;using Base::good;
 Machine(const Read& read,Writes& writes,Registers& registers,canonical_input_frame::detail::Descriptors& calls)noexcept:Base{read,writes,registers,calls}{}
 void advance()noexcept {
  r.b=I(y(0x55247))*q;r.y1=0x800;r.b=wrap(r.b+I(r.y1)*q);r.x0=0x4c000;const bool wrapped=r.b>=I(r.x0)*q;r.x0=0x2000;if(wrapped)r.b=wrap(r.b-I(r.x0)*q);r.x0=0;put(0x55249,r.x0);sy(0x55247,transfer(r.b));
 }
};
}

// Main-loop continuation after P53C24. P53867 publishes the measured ring
// load before idle buffers are cleared, telemetry is emitted, and accounting
// is reset. P5386F jumps to the existing output/wait sequence.
template<class Read,class Writes>
Result prepareFromMainTail(const Registers& actual,const Read& read,Writes& writes,Cursor& output)noexcept {
 auto next=actual;auto pending=writes;
 const auto measured=canonical_budget::process(canonical_budget::Entry::ringMeter55267,next,read,pending);
 using Budget=canonical_budget::Status;
 if(measured!=Budget::applied)
  return {measured==Budget::missingWord?Status::missingWord:measured==Budget::invalidAddress?Status::invalidAddress:
          measured==Budget::capacity?Status::capacity:Status::invalidInput,0x55267};
 if(!pending.stage(wave_cache::key(Space::x,0x55248),wave_cache::transfer(next.a)))
  return {Status::capacity,0x53867};
 detail::ClearDescriptors descriptors;
 for(unsigned entry:{0x552f3u,0x54b70u,0x549e7u}){
  const auto serviced=canonical_frame_utilities::process(entry,next,read,pending,descriptors);
  using Utility=canonical_frame_utilities::Status;
  if(!serviced)
   return {serviced.status==Utility::missingWord?Status::missingWord:
           serviced.status==Utility::invalidAddress?Status::invalidAddress:
           serviced.status==Utility::capacity?Status::capacity:
           serviced.status==Utility::unsupportedAddressing?Status::unsupportedAddressing:
           serviced.status==Utility::unsupportedCall?Status::unsupportedCall:Status::invalidInput,
           serviced.endpoint?serviced.endpoint:entry};
 }
 writes=pending;output={next,Phase::output55257};
 return {Status::applied,0,0x55257};
}
// Actual output/wait/retire/reader-advance loop in ordinary unscaled56 mode.
// One poll step consumes one real X:FFFFB3 observation. Waiting remains an
// explicit state until the actual owner publishes the required edge. This API
// supplies no clock, IRQ, R7 advance, successful polling callback or RTS.
// complete53840 is the original JMP into the next main-loop epoch.
template<class Read,class Writes>Result step(const Cursor& actual,const Read& read,Writes& writes,Cursor& output)noexcept {
 if(unsigned(actual.phase)>=unsigned(Phase::complete53840))return {Status::invalidInput};
 const auto& registers=actual.registers;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return {Status::invalidInput};
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return {Status::invalidInput};
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto next=actual;auto pending=writes;auto& r=next.registers;canonical_input_frame::detail::Descriptors descriptors;
 detail::Machine<Read,Writes> machine{read,pending,r,descriptors};
 switch(actual.phase){
 case Phase::output55257:{canonical_output_frame::Statistics statistics;const auto result=canonical_output_frame::process(r,read,pending,statistics);if(!result)return result;next.phase=Phase::budget55259;break;}
 case Phase::budget55259:{
  const auto status=canonical_budget::process(canonical_budget::Entry::ringMeter55267,r,read,pending);using S=canonical_budget::Status;
  if(status!=S::applied)return {status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput,0x55267};
  next.phase=r.b>=0?Phase::retire55253:Phase::pollBegin5200A;break;
 }
 case Phase::pollBegin5200A:case Phase::pollFalling5200C:case Phase::pollRising5200E:{
  const auto port=read(Space::x,0xffffb3);if(!port||!wave_cache::word(*port))return {Status::missingWord,0x5200a};
  const bool high=(unsigned(*port)&0x2000u)!=0;
  if(actual.phase==Phase::pollBegin5200A)next.phase=high?Phase::pollFalling5200C:Phase::pollRising5200E;
  else if(actual.phase==Phase::pollFalling5200C){if(!high)next.phase=Phase::pollRising5200E;}
  else if(high)next.phase=Phase::afterPoll5525F;
  break;
 }
 case Phase::afterPoll5525F:
  r.a=I(dsp_lab::sign_extend(r.r[7],24))*0x1000000;r.x0=0x4bfe0;
  // The high-pointer branch calls actual P52011, a literal RTS, then rejoins
  // the same budget loop. Neither branch advances the producer or its clock.
  next.phase=Phase::budget55259;break;
 case Phase::retire55253:machine.retire55293();next.phase=Phase::advance55254;break;
 case Phase::advance55254:machine.advance();next.phase=Phase::complete53840;break;
 case Phase::complete53840:return {Status::invalidInput};
 }
 const auto result=machine.result();if(!result)return result;writes=pending;output=next;return result;
}

enum class BridgeStatus {applied,invalidInput,eventBoundary,body,unknownTiming};
struct BridgeInterval {
 std::uint64_t instructionsBeforePrelude=0;
 bool interruptsComplete=false,interruptPending=false;
};
struct BridgeResult {
 BridgeStatus status=BridgeStatus::invalidInput;
 unsigned instructions=0,cycles=0,continuation=0;
 explicit operator bool()const noexcept{return status==BridgeStatus::applied;}
};

// The actual P5525F -> P55259 decision, ending at P5525D or P55253.
// Model timing includes the atomic REP of 12 DIV instructions in P55267.
// A full board supplies its earliest prelude and complete interrupt facts.
// Any event in the interval rejects the whole transaction. The caller owns
// stack/CCR, the next JSR, and any due peripheral or interrupt execution.
template<class Read,class Writes>
BridgeResult stepQuietBridge(const Cursor& actual,const Read& read,Writes& writes,
                            const BridgeInterval& interval,Cursor& output)noexcept {
 const auto pointer=actual.registers.r[7];
 if(actual.phase!=Phase::afterPoll5525F||pointer<0x4a000||pointer>=0x4c000)return {};
 const bool high=pointer>0x4bfe0;
 const unsigned instructions=high?43u:40u;
 const unsigned cycles=high?84u:73u;
 if(!interval.interruptsComplete||interval.interruptPending||interval.instructionsBeforePrelude<instructions)
  return {BridgeStatus::eventBoundary};
 auto pending=writes;
 Cursor meter,next;
 if(!step(actual,read,pending,meter)||!step(meter,read,pending,next))return {BridgeStatus::body};
 writes=pending;output=next;
 return {BridgeStatus::applied,instructions,cycles,next.phase==Phase::retire55253?0x55253u:0x5525du};
}

// P55253 retires the producer's active descriptors; P55254 advances its
// ring cursor and jumps to P53840. The caller establishes ordinary unscaled
// mode with zero-count DO skipping the loop. A descriptor's inactive clear
// can call a different timed body, so this boundary admits active rows only.
template<class Read,class Writes>
BridgeResult stepQuietRetirement(const Cursor& actual,const Read& read,Writes& writes,
                                const BridgeInterval& interval,Cursor& output)noexcept {
 if(actual.phase!=Phase::retire55253||actual.registers.m[1]!=0xffffffu)return {};
 if(!interval.interruptsComplete||interval.interruptPending)return {BridgeStatus::eventBoundary};
 const auto get=[&](unsigned address){
  auto value=writes.latest(wave_cache::key(Space::y,address));
  return value?value:read(Space::y,address);
 };
 const auto first=get(0x55251),count=get(0x55252);
 if(!first||!count||*first<0||*count<0||*count>1024||unsigned(*first)+5u*unsigned(*count)>=0xc0000)
  return {BridgeStatus::body};
 for(unsigned row=0;row<unsigned(*count);++row){
  const auto active=get(unsigned(*first)+5*row+3);
  if(!active||!wave_cache::word(*active))return {BridgeStatus::body};
  if(!*active)return {BridgeStatus::unknownTiming};
 }
 const unsigned instructions=17u+7u*unsigned(*count);
 const unsigned cycles=50u+15u*unsigned(*count);
 if(interval.instructionsBeforePrelude<instructions)return {BridgeStatus::eventBoundary};
 auto pending=writes;
 Cursor advance,next;
 if(!step(actual,read,pending,advance)||!step(advance,read,pending,next))return {BridgeStatus::body};
 writes=pending;output=next;
 return {BridgeStatus::applied,instructions,cycles,0x53840u};
}
} // namespace virion::ti2::canonical_wait_epoch

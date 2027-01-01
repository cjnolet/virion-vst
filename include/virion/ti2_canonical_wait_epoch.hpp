#pragma once
#include "ti2_canonical_output_frame.hpp"
#include "ti2_canonical_input_frame.hpp"
#include "ti2_canonical_budget_primitives.hpp"

namespace virion::ti2::canonical_wait_epoch {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Status=canonical_program_supervisor::Status;using Result=canonical_program_supervisor::Result;
enum class Phase {output55257,budget55259,pollBegin5200A,pollFalling5200C,pollRising5200E,afterPoll5525F,retire55253,advance55254,complete53840};
struct Cursor {Registers registers;Phase phase=Phase::output55257;};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_postmix::Machine<Read,Writes,canonical_input_frame::detail::Descriptors> {
 using Base=canonical_postmix::Machine<Read,Writes,canonical_input_frame::detail::Descriptors>;
 using Base::r;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::wrap;using Base::transfer;using Base::good;
 Machine(const Read& read,Writes& writes,Registers& registers,canonical_input_frame::detail::Descriptors& calls)noexcept:Base{read,writes,registers,calls}{}
 void advance()noexcept {
  r.b=I(y(0x55247))*q;r.y1=0x800;r.b=wrap(r.b+I(r.y1)*q);r.x0=0x4c000;const bool wrapped=r.b>=I(r.x0)*q;r.x0=0x2000;if(wrapped)r.b=wrap(r.b-I(r.x0)*q);r.x0=0;put(0x55249,r.x0);sy(0x55247,transfer(r.b));
 }
};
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
} // namespace virion::ti2::canonical_wait_epoch

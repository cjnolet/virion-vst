#pragma once
#include "ti2_canonical_activation.hpp"
#include "ti2_canonical_budget_primitives.hpp"

namespace virion::ti2::canonical_builder_budget {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Status=linked_shrink::Status;
enum class Entry {begin550AA,resume550C0};
// A selected phase is the original JMP(R0) boundary, not an executed builder
// callback. returned=true denotes the actual shared RTS path.
struct Frontier {unsigned nextEntry=0x101;bool returned=true;};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;using Base::r;using Base::q;using Base::get;using Base::put;using Base::bits;using Base::wrap;
 Frontier frontier;
 Machine(const Read& read,Writes& writes,Registers& registers)noexcept:Base{read,writes,registers}{}
 bool good()const noexcept{return this->status==Status::applied;}
 void budget()noexcept {
  if(!good())return;const auto status=canonical_budget::process(canonical_budget::Entry::ringMeter55267,r,this->original,this->writes);using S=canonical_budget::Status;
  if(status!=S::applied){this->status=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return;}
  r.x0=0x400000;if(r.a>I(r.x0)*q)return;
  r.a=I(get(0x55250))*q;r.x0=get(0x5524f);r.a=wrap(r.a+I(r.x0)*q);if(r.a||!good())return;
  r.a=I(get(0x53b06))*q;r.x0=0x4000;if(r.a<I(r.x0)*q||!good())return;
  r.r[0]=bits(get(0x550a4));if(good())frontier={r.r[0],false};
 }
 void begin()noexcept {
  r.b=wrap(I(get(0x550a6))*q-I(0x40)*q);if(r.b<0)r.b=0;r.a=I(get(0x550a3))*q;put(0x550a6,wave_cache::transfer(r.b));if(!r.a||!good())return;
  if(!r.b){budget();return;}if(r.a<0)return;
  r.x0=-0x10000;put(0x550a3,r.x0);r.x0=get(0x550a8);put(0x550a6,r.x0);
 }
};
}
// Native P550AA/P550C0 CPU selection prefixes. The caller supplies actual R7,
// countdown, resource/busy words and selected phase. No host elapsed time or
// original processing cost is invented. The caller executes any selected phase
// through its real native owner before resuming at P550C0.
template<class Read,class Writes>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes,Frontier& frontier)noexcept {
 if(entry!=Entry::begin550AA&&entry!=Entry::resume550C0)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto returned=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,returned};if(entry==Entry::begin550AA)machine.begin();else machine.budget();if(!machine.good())return machine.status;registers=returned;writes=pending;frontier=machine.frontier;return Status::applied;
}
} // namespace virion::ti2::canonical_builder_budget

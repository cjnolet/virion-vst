#pragma once
#include "ti2_canonical_registers.hpp"
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::held_note {
using Word=wave_cache::Word;using I=wave_cache::I;using Registers=canonical_registers::State;
using Journal=program_context::Journal;using Space=wave_cache::Space;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity};
// Actual P52CC9 entry inherits the preceding CMP's LT condition. The full
// scheduler owns flags; this leaf receives that actual condition explicitly.
// M2 is the actual raw address modifier, never a linear-address assumption.
template<class Read,class WriteJournal=Journal>Status process(bool actualComparisonLess,Registers& registers,
                                  const Read& read,WriteJournal& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto r=registers;auto pending=writes;Status status=Status::applied;
 const auto get=[&](unsigned at)->Word{
  if(status!=Status::applied)return 0;if(at>0xbffffu){status=Status::invalidAddress;return 0;}
  auto value=pending.latest(at);if(!value)value=read(Space::x,at);
  if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
 };
 const auto put=[&](unsigned at,Word value){if(status!=Status::applied)return;if(at>0xbffffu)status=Status::invalidAddress;else if(!pending.stage(at,value))status=Status::capacity;};
 const auto move=[&](unsigned count){if(status!=Status::applied)return;const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[2],count,r.m[2],dsp_lab::runtime::AddressDirection::add);if(at)r.r[2]=*at;else status=Status::unsupportedAddressing;};
 constexpr I q=0x1000000;r.r[2]=0x49a31;r.n[2]=3;r.x0=get(0x48355);
 for(unsigned iteration=0;iteration<16&&status==Status::applied;++iteration){
  r.a=I(get(r.r[2]))*q;
  if(actualComparisonLess){
   if(r.a==I(r.y1)*q){r.x0=0;put(r.r[2],0);move(1);r.x1=get(r.r[2]);move(1);r.x0=get(r.r[2]);break;}
  }else if(!r.a){put(r.r[2],r.y1);move(1);put(r.r[2],r.x1);move(1);put(r.r[2],r.x0);break;}
  move(3);
 }
 r.a=(I(r.x0)+r.y1)*q;if(r.a<0)r.a=0;r.y1=wave_cache::transfer(r.a);
 if(status!=Status::applied)return status;registers=r;writes=pending;return Status::applied;
}
} // namespace virion::ti2::held_note

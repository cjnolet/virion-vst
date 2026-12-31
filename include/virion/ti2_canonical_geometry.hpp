#pragma once
#include "ti2_canonical_registers.hpp"
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::canonical_geometry {
using Word=wave_cache::Word;using I=wave_cache::I;using Registers=canonical_registers::State;
using Journal=program_context::Journal;using Space=wave_cache::Space;
enum class Entry {initialize181,copy18E};
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity};
// Actual P181/P18E. The incoming Y0 (P181) or full B (P18E) selects the
// executing canonical geometry table. No host block size/default is inferred.
template<class Read,class WriteJournal=Journal>Status process(Entry entry,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(entry!=Entry::initialize181&&entry!=Entry::copy18E)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto r=registers;auto pending=writes;Status status=Status::applied;
 const auto get=[&](unsigned at)->Word{
  if(status!=Status::applied)return 0;if(at>0xbffffu){status=Status::invalidAddress;return 0;}
  auto value=pending.latest(wave_cache::key(Space::y,at));if(!value)value=read(Space::y,at);
  if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
 };
 const auto put=[&](unsigned at,Word value){if(status!=Status::applied)return;if(at>0xbffffu)status=Status::invalidAddress;else if(!pending.stage(wave_cache::key(Space::y,at),value))status=Status::capacity;};
 const auto step=[&](unsigned index){if(status!=Status::applied)return;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],1,r.m[index],dsp_lab::runtime::AddressDirection::add);if(next)r.r[index]=*next;else status=Status::unsupportedAddressing;};
 constexpr I q=0x1000000;
 if(entry==Entry::initialize181)r.b=I(r.y0)*q;
 r.b=dsp_lab::sign_extend((std::uint64_t(r.b)<<3)&0xffffffffffffffULL,56);
 r.b=dsp_lab::sign_extend(std::uint64_t(r.b+I(0x4f000)*q)&0xffffffffffffffULL,56);r.r[0]=0x20;r.r[1]=unsigned(wave_cache::transfer(r.b))&0xffffffu;
 for(unsigned i=0;i<7&&status==Status::applied;++i){r.x0=get(r.r[1]);step(1);put(r.r[0],r.x0);step(0);}
 if(entry==Entry::initialize181){
  r.x0=get(0x22);put(0x2e,r.x0);r.x0=get(0x20);r.a=I(get(0x48))*q;
  if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;put(0x2d,r.x0);put(0x2f,r.x0);put(0x49,wave_cache::transfer(r.a));
 }
 if(status!=Status::applied)return status;registers=r;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_geometry

#pragma once
#include "ti2_canonical_clock.hpp"

namespace virion::ti2::canonical_esai_irq {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Status=canonical_clock::Status;
struct Return {unsigned pc=0,savedStatus=0;};
inline constexpr bool supports(unsigned entry)noexcept {
 return entry==0xd1f||entry==0xd3f||entry==0xd5e||entry==0x52012||entry==0x52019||entry==0x5201b||entry==0x52026;
}
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers& r;canonical_clock::detail::IO<Read,Writes> io;static constexpr I q=0x1000000;
 static unsigned bits(Word v)noexcept{return unsigned(v)&0xffffffu;}
 static Word stored(unsigned v)noexcept{return Word(dsp_lab::sign_extend(v&0xffffffu,24));}
 static I wrap(I v)noexcept{return dsp_lab::sign_extend(std::uint64_t(v)&0xffffffffffffffULL,56);}
 Word get(Space area,unsigned at)noexcept{return io.get(area,at);}
 void put(Space area,unsigned at,Word value)noexcept{io.put(area,at,value);}
 unsigned at(int offset)noexcept {
  if(io.status!=Status::applied)return 0;
  const auto address=dsp_lab::runtime::advanceDsp56300Address24(r.r[7],offset<0?-offset:offset,r.m[7],offset<0?dsp_lab::runtime::AddressDirection::subtract:dsp_lab::runtime::AddressDirection::add);
  if(!address){io.status=Status::invalidAddress;return 0;}return *address;
 }
 void step(int amount)noexcept{const auto next=at(amount);if(io.status==Status::applied)r.r[7]=next;}
 void save(bool accumulator)noexcept {
  put(Space::x,0x18,r.x0);if(!accumulator)return;
  put(Space::x,0x19,Word(dsp_lab::sign_extend((std::uint64_t(r.a)>>48)&255u,8)));
  put(Space::x,0x1a,stored(unsigned(std::uint64_t(r.a)>>24)));put(Space::x,0x1b,stored(unsigned(r.a)));put(Space::x,0x1c,r.y0);
 }
 void restore(bool accumulator)noexcept {
  r.x0=get(Space::x,0x18);if(!accumulator)return;
  const auto a2=get(Space::x,0x19),a1=get(Space::x,0x1a),a0=get(Space::x,0x1b);
  r.a=dsp_lab::sign_extend((std::uint64_t(unsigned(a2)&255u)<<48)|(std::uint64_t(bits(a1))<<24)|bits(a0),56);r.y0=get(Space::x,0x1c);
 }
 void mix(bool second)noexcept {
  r.r[7]=bits(get(Space::x,0x17));save(true);
  r.x0=get(Space::y,at(second?15:12));r.a=I(get(Space::y,at(second?3:6)))*q;r.a=wrap(r.a+I(r.x0)*q);r.y0=get(Space::y,second?0x520cb:0x520b8);
  r.x0=get(Space::y,at(second?6:3));r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=get(Space::y,at(13));
  put(Space::x,second?0xffffa4:0xffffa2,wave_cache::transfer(r.a));if(!second)put(Space::x,0xffffd2,wave_cache::transfer(r.a));
  r.a=wrap(I(get(Space::y,at(7)))*q+I(r.x0)*q);r.x0=get(Space::y,at(14));put(Space::x,second?0xffffa2:0xffffa3,wave_cache::transfer(r.a));
  r.a=wrap(I(get(Space::y,at(2)))*q+I(r.x0)*q);r.x0=get(Space::x,0xffffa8);put(Space::x,second?0xffffa3:0xffffa4,wave_cache::transfer(r.a));
  put(Space::y,at(second?25:32),r.x0);step(int(dsp_lab::sign_extend(r.n[7],24)));put(Space::x,0x17,stored(r.r[7]));restore(true);
 }
 void direct()noexcept {
  r.r[7]=bits(get(Space::x,0x17));step(12);save(false);
  put(Space::x,0xffffa2,get(Space::y,r.r[7]));put(Space::x,0xffffd2,get(Space::y,r.r[7]));step(1);
  put(Space::x,0xffffa3,get(Space::y,r.r[7]));step(1);put(Space::x,0xffffa4,get(Space::y,r.r[7]));step(1);
  r.x0=get(Space::x,0xffffa8);put(Space::y,at(17),r.x0);step(1);put(Space::x,0x17,stored(r.r[7]));restore(false);
 }
 void run(unsigned entry)noexcept {
  if(entry==0x52019){put(Space::x,0xffffb3,stored(bits(get(Space::x,0xffffb3))&~0x4000u));entry=0xd1f;}
  if(entry==0xd1f||entry==0xd3f){mix(entry==0xd3f);return;}if(entry==0xd5e){direct();return;}
  if(entry==0x52012){r.r[7]=0x4a000;put(Space::x,0x17,stored(r.r[7]));put(Space::x,0xffffb5,stored(bits(get(Space::x,0xffffb5))&~0x800000u));return;}
  save(false);r.x0=get(Space::y,0xffff93);
  if(entry==0x5201b){r.x0=get(Space::y,0xffff88);r.x0=get(Space::y,0xffff89);r.x0=0;put(Space::y,r.r[7],r.x0);step(1);put(Space::y,r.r[7],r.x0);step(1);}
  else{r.x0=0;put(Space::y,0xffff80,r.x0);put(Space::y,0xffff81,r.x0);step(1);step(1);}
  restore(false);
 }
};
}
// Actual TI2 ESAI interrupt CPU bodies, not interrupt or clock admission.
// Read supplies the admitted event's stable canonical RAM/I/O snapshot; writes
// retain ordered RAM and peripheral commands for its real owner to publish.
// The caller must supply the actual entry SSH and saved SSL status. The RTI
// action returns that exact frame and never creates a successful event/frame.
template<class Read,class Writes>Status process(unsigned entry,Registers& registers,const Read& read,Writes& writes,
 const ReturnStack* actualStack,std::optional<unsigned> actualSavedStatus,Return& returned)noexcept {
 if(!supports(entry))return Status::unsupportedEntry;
 if(!actualStack||!actualStack->valid()||!actualStack->size||!actualSavedStatus)return Status::missingStack;
 if(*actualSavedStatus>0xffffffu||(*actualSavedStatus&0x326c00u))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{next,{read,pending}};machine.run(entry);
 if(machine.io.status!=Status::applied)return machine.io.status;registers=next;writes=pending;returned={actualStack->top[0],*actualSavedStatus};return Status::applied;
}
} // namespace virion::ti2::canonical_esai_irq

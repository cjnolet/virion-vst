#pragma once
#include "ti2_canonical_clock.hpp"
#include "ti2_canonical_retirement.hpp"

namespace virion::ti2::canonical_pending_activation {
using Registers=canonical_registers::State;using Word=wave_cache::Word;
using I=std::int64_t;using Space=wave_cache::Space;using Status=canonical_clock::Status;
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers& r;canonical_clock::detail::IO<Read,Writes> io;static constexpr I q=0x1000000;
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}
 Word x(unsigned at)noexcept{return io.get(Space::x,at);}Word y(unsigned at)noexcept{return io.get(Space::y,at);}
 void put(unsigned at,Word value)noexcept{io.put(Space::x,at,value);}
 bool good()const noexcept{return io.status==Status::applied;}
 unsigned at(unsigned index,int offset)noexcept {
  if(!good())return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],offset,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!next){io.status=Status::invalidAddress;return 0;}return *next;
 }
 bool retire(canonical_retirement::Entry entry)noexcept {
  if(!good())return false;const auto read=[&](Space area,unsigned address){return io.read(area,address);};
  const auto status=canonical_retirement::process(entry,r,read,io.writes);using S=canonical_retirement::Status;
  if(status!=S::applied)io.status=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress||status==S::unsupportedAddressing?Status::invalidAddress:Status::invalidInput;
  return good();
 }
 void linkActive()noexcept {
  // P544BD: actual circular active chain; no new work identities are chosen.
  r.r[0]=bits(x(0x54135));r.a=I(x(0x1f44))*q;r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a){r.r[1]=bits(x(at(2,3)));put(0x1f7b,canonical_clock::detail::raw(r.r[2]));put(0x1f7a,canonical_clock::detail::raw(r.r[1]));put(at(2,3),canonical_clock::detail::raw(r.r[0]));put(at(1,4),canonical_clock::detail::raw(r.r[0]));}
  else {put(0x1f7b,canonical_clock::detail::raw(r.r[0]));put(0x1f7a,canonical_clock::detail::raw(r.r[0]));}
  put(0x1f44,canonical_clock::detail::raw(r.r[0]));
 }
 void addCost(unsigned accumulator)noexcept {
  r.b=dsp_lab::runtime::detail::floorShiftI64<3>(I(x(0x1f5b))*q);r.a=I(x(accumulator))*q;r.x0=x(0x548d5);r.y0=wave_cache::transfer(r.b);
  r.a=wrap(r.a+r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);put(accumulator,wave_cache::transfer(r.a));
 }
 bool budget()noexcept {
  // P54714..5473D, retaining fractions before each parallel transfer.
  r.b=canonical_clock::detail::shift(I(x(0x548d8))*q,3);r.a=I(x(0x1f5b))*q;r.x1=0x2a0000;r.y0=wave_cache::transfer(r.a);if(r.a>I(r.x1)*q)r.a=I(r.x1)*q;
  r.b=canonical_clock::detail::half(wrap(r.b+r.a));r.a=I(x(0x548d4))*q;r.x1=wave_cache::transfer(r.b);r.x0=0x300000;
  const bool low=r.a<I(r.x0)*q;r.a=I(x(0x54144))*q;if(low)r.a=wrap(r.a+I(r.x0)*q);if(r.a)r.b=wrap(r.b+I(r.x1)*q);r.b=wrap(r.b+I(r.x1)*q);
  r.x0=x(0x54142);r.a=wrap(2*I(r.y0)*r.x0);r.a=canonical_clock::detail::shift(r.a,21);r.b=wrap(r.b+r.a);
  r.x0=x(0x548db);r.b=wrap(r.b+I(r.x0)*q);r.a=I(x(0x55248))*q;r.x0=x(0x545fc);r.a=wrap(r.a-I(r.x0)*q);r.x0=x(0x548cf);r.x1=0x400000;
  if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;r.a=wrap(r.a-I(r.x1)*q);if(r.a>0)r.a=canonical_clock::detail::shift(r.a,1);r.a=wrap(r.a+I(r.x1)*q);r.a=wrap(r.a+r.b);r.x0=0x7f0000;
  return good()&&r.a<I(r.x0)*q;
 }
 void immediate()noexcept {
  // Shared P546F5 continuation used by the original immediate path.
  addCost(0x548d8);r.x0=0x50000;put(0x1f7f,r.x0);r.a=wrap(I(x(0x1f3e))*q+q);put(0x1f3e,wave_cache::transfer(r.a));
  r.x0=0x10000;r.a=wrap(I(x(0x1f40))*q+I(r.x0)*q);put(0x1f40,wave_cache::transfer(r.a));linkActive();retire(canonical_retirement::Entry::save54426);
 }
 void run()noexcept {
  for(unsigned visits=0;visits<32768&&good();++visits){
   if(!budget())return;r.r[0]=bits(x(0x1f47));if(!retire(canonical_retirement::Entry::load5441B)||!retire(canonical_retirement::Entry::pending547BD))return;
   r.a=I(x(0x1f89))*q;r.x0=x(0x55865);r.a=wrap(r.a-I(r.x0)*q);r.a=I(canonical_clock::detail::high(r.a))*q;r.a=dsp_lab::runtime::detail::floorShiftI64<10>(r.a);
   if(r.a<0){
    // Original Y4A/Y4B recurrence and its jitter extraction, not a host PRNG.
    const auto read=[&](Space area,unsigned address){return io.read(area,address);};const auto status=canonical_clock::process(0x53111,r,read,io.writes);if(status!=Status::applied){io.status=status;return;}
    if(r.a<0)r.a=-r.a;r.a=dsp_lab::runtime::detail::floorShiftI64<18>(r.a);
   }
   // P54759 joins positive elapsed time and jitter. Both continue through
   // P546F5; the separate delayed-admission owner starts at P5476A.
   r.x1=0x600;r.b=I(x(0x1f52))*q;
   if(r.a>I(r.x1)*q)r.a=0;r.b=wrap(r.b+r.a);if(r.b>=I(r.x1)*q)r.b=wrap(r.b-I(r.x1)*q);put(0x1f89,wave_cache::transfer(r.b));immediate();if(!good())return;
   r.a=I(x(0x1f47))*q;if(!r.a)return;
  }
  if(good())io.status=Status::invalidInput;
 }
};
}
// Actual P54714 with native P5441B/P547BD/P544BD/P546F5/P54426 calls.
// Ordinary56 arithmetic, caller-owned canonical service time and queue. No
// MIDI/native-voice identity, scheduler clock or activation resource is invented.
template<class Read,class Writes>Status process(Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{next,{read,pending}};machine.run();
 if(!machine.good())return machine.io.status;registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_pending_activation

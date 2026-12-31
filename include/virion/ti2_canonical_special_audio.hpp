#pragma once
#include "ti2_canonical_clock.hpp"

namespace virion::ti2::canonical_special_audio {
using Registers=canonical_registers::State;using Word=wave_cache::Word;
using I=std::int64_t;using Space=wave_cache::Space;using Status=canonical_clock::Status;
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers& r;canonical_clock::detail::IO<Read,Writes> io;
 static constexpr I q=0x1000000;
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 Word get(Space area,unsigned address)noexcept{return io.get(area,address);}
 void put(Space area,unsigned address,Word value)noexcept{io.put(area,address,value);}
 void advance(unsigned index,Word offset)noexcept {
  if(io.status!=Status::applied)return;
  const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],offset,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!next){io.status=Status::invalidAddress;return;}r.r[index]=*next;
 }
 Word takeY()noexcept {const auto value=get(Space::y,r.r[6]);advance(6,1);return value;}
 void output(I value)noexcept {
  put(Space::x,r.r[0],wave_cache::transfer(value));advance(0,canonical_clock::detail::raw(r.n[0]));
 }
 static unsigned iterations(unsigned count)noexcept {return count;}
 void copy()noexcept {
  // P53E34. Both prefetches and each parallel Y read precede the X
  // store, including when those addresses alias the same external RAM.
  r.n[0]=bits(get(Space::x,0x55247));r.n[6]=bits(get(Space::x,0x54139));r.n[2]=bits(get(Space::y,0x26));
  advance(0,canonical_clock::detail::raw(r.n[0]));r.n[0]=32;
  advance(6,canonical_clock::detail::raw(r.n[6]));put(Space::y,0x34,canonical_clock::detail::raw(r.r[6]));
  r.a=I(takeY())*q;r.b=I(takeY())*q;
  const auto count=iterations(r.n[2]);
  for(unsigned i=0;i<count&&io.status==Status::applied;++i){
   auto previous=r.a;const auto nextA=takeY();output(previous);r.a=I(nextA)*q;
   previous=r.b;const auto nextB=takeY();output(previous);r.b=I(nextB)*q;
  }
  output(r.a);output(r.b);
  r.n[2]=bits(get(Space::y,0x22));r.r[6]=bits(get(Space::y,0x34));r.a=0;
  const auto clearCount=iterations(r.n[2]);
  for(unsigned i=0;i<clearCount&&io.status==Status::applied;++i){put(Space::y,r.r[6],0);advance(6,1);}
 }
 void run(unsigned entry)noexcept {
  if(entry==0x53e34){copy();return;}
  if(entry!=0x53e14){io.status=Status::unsupportedEntry;return;}
  r.x0=0x18000;put(Space::x,0x1f57,r.x0);r.x0=get(Space::x,0x1f3c);put(Space::x,0x53c59,r.x0);
  r.r[6]=bits(get(Space::x,0x1f50));r.r[0]=4;copy();
  r.r[6]=bits(get(Space::x,0x1f51));r.r[0]=0x14;copy();
  r.b=I(get(Space::x,0x1f49))*q;r.x1=get(Space::x,0x1f48);r.a=I(get(Space::x,0x1f3e))*q;r.x0=get(Space::y,0x28);
  if(r.a>0)r.b=I(r.x1)*q;
  else {r.b=canonical_clock::detail::wrap(r.b-I(r.x0)*q);if(r.b<=0)r.b=0;}
  put(Space::x,0x1f49,wave_cache::transfer(r.b));
 }
};
}
// Exact P53E14/P53E34 bodies. The executing geometry, source owners and all
// R/N/M values are supplied by the caller. Ordinary mode has SR_SC clear,
// full24-bit DO counts and a skipped zero loop. No host geometry is inferred.
// State and ordered physical RAM writes publish together only on success.
template<class Read,class Writes>Status process(unsigned entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{next,{read,pending}};machine.run(entry);
 if(machine.io.status!=Status::applied)return machine.io.status;registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_special_audio

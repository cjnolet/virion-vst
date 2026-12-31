#pragma once
#include "ti2_canonical_activation.hpp"

namespace virion::ti2::canonical_buffer_owner {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;
using Space=wave_cache::Space;using Status=linked_shrink::Status;
enum class Entry {service5CC42,clear5CC9F};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;using Base::r;using Base::status;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::bits;using Base::stored;using Base::at;using Base::step;using Base::wrap;
 Machine(const Read& read,Writes& writes,Registers& registers)noexcept:Base{read,writes,registers}{}
 bool good()const noexcept{return status==Status::applied;}
 I take(unsigned index,Space area)noexcept {const auto value=area==Space::x?get(r.r[index]):y(r.r[index]);step(index,1);return I(value)*q;}
 void saveOld(unsigned destination)noexcept {
  for(unsigned i=0;i<0x300&&good();++i){
   auto previous=r.a;const auto nextA=take(6,Space::y);put(r.r[destination],wave_cache::transfer(previous));step(destination,1);r.a=nextA;
   previous=r.b;const auto nextB=take(6,Space::y);put(r.r[destination],wave_cache::transfer(previous));step(destination,1);r.b=nextB;
  }
 }
 void loadNew()noexcept {
  r.a=take(0,Space::x);r.b=take(0,Space::x);
  for(unsigned i=0;i<0x300&&good();++i){
   auto previous=r.a;const auto nextA=take(0,Space::x);sy(r.r[6],wave_cache::transfer(previous));step(6,1);r.a=nextA;
   previous=r.b;const auto nextB=take(0,Space::x);sy(r.r[6],wave_cache::transfer(previous));step(6,1);r.b=nextB;
  }
 }
 void run(Entry entry)noexcept {
  if(entry==Entry::clear5CC9F){r.a=I(get(0x5cc3e))*q;r.x0=get(0x54132);r.x1=0;if(r.a==I(r.x0)*q){put(0x5cc3e,r.x1);put(0x5cc3f,r.x1);}return;}
  r.a=I(get(0x55248))*q;r.x0=0x400000;r.r[1]=bits(get(0x5cc3e));if(r.a>=I(r.x0)*q||!good())return;
  Base::select();r.a=I(stored(r.r[1]))*q;const bool selected=r.a!=0;r.y1=get(at(1,6));if(selected)r.a=I(r.y1)*q;put(0x5cc3f,wave_cache::transfer(r.a));
  r.x0=0;sy(0x34,r.x0);sy(0x35,r.x0);r.r[1]=0;bool complete=false;
  for(unsigned visits=0;visits<32768&&good();++visits){
   Base::next();r.x1=y(0x35);if(!r.a){complete=true;break;}r.b=I(get(at(1,6)))*q;
   if(r.b>I(r.x1)*q){sy(0x35,wave_cache::transfer(r.b));r.x0=get(0x54132);sy(0x34,r.x0);}
  }
  if(!good())return;if(!complete){status=Status::invalidInput;return;}
  r.a=I(get(0x5cc3f))*q;r.x0=3;r.a=wrap(r.a+I(r.x0)*q);r.x0=y(0x35);if(r.a>=I(r.x0)*q||!good())return;
  r.a=I(get(0x5cc3e))*q;r.r[6]=0x1000;r.r[1]=bits(wave_cache::transfer(r.a));
  if(r.a){
   Base::select();r.r[0]=bits(get(0x5cc40));r.r[2]=bits(get(0x5cc41));r.a=take(6,Space::y);r.b=take(6,Space::y);
   put(at(1,0x19),stored(r.r[0]));put(at(1,0x18),stored(r.r[2]));saveOld(0);saveOld(2);
  }
  r.r[1]=bits(y(0x34));r.r[6]=0x1000;put(0x5cc3e,stored(r.r[1]));Base::select();
  r.r[0]=bits(get(at(1,0x18)));put(at(1,0x18),stored(r.r[6]));put(0x5cc40,stored(r.r[0]));loadNew();
  r.r[0]=bits(get(at(1,0x19)));put(at(1,0x19),stored(r.r[6]));put(0x5cc41,stored(r.r[0]));loadNew();
 }
};
}
// Original P5CC42/P5CC9F, including real program selection, both1536-word
// source spans and their prefetches. Caller owns all retained program/RAM and
// R/N/M values. No replacement owner, allocation or native voice index is used.
template<class Read,class Writes>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 if(entry!=Entry::service5CC42&&entry!=Entry::clear5CC9F)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,next};machine.run(entry);
 if(!machine.good())return machine.status;registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_buffer_owner

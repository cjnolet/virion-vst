#pragma once
#include "ti2_canonical_linked_shrink.hpp"

namespace virion::ti2::canonical_allocation {
using Word=linked_shrink::Word;using I=linked_shrink::I;using Registers=canonical_registers::State;
using Journal=program_context::Journal;using Space=wave_cache::Space;using Status=linked_shrink::Status;
enum class Entry {low53B0F,high53B23,checkedLow53B38,checkedHigh53B54,linked53B71};
template<class Read,class WriteJournal>class Machine:public linked_shrink::Machine<Read,WriteJournal> {
public:
 using Base=linked_shrink::Machine<Read,WriteJournal>;using Base::r;using Base::status;using Base::get;using Base::put;
 using Base::at;using Base::step;using Base::take;using Base::give;using Base::bits;using Base::stored;using Base::q;
 Machine(const Read& read,WriteJournal& writes,Registers& actual)noexcept:Base{read,writes,actual}{}
 void allocate(bool high,bool checked)noexcept {
  if(checked){r.a=2*I(get(0x53b06))*q;r.r[0]=bits(get(high?0x53b04:0x53b03));r.x0=get(high?0x53b03:0x53b04);r.y1=0;
   if(status!=Status::applied)return;if(r.a<I(r.y0)*q){r.a=0;return;}
  }else {r.b=I(get(0x53b06))*q;r.r[0]=bits(get(high?0x53b04:0x53b03));r.b-=I(r.y0)*q;r.x0=get(high?0x53b03:0x53b04);put(0x53b06,wave_cache::transfer(r.b));}
  for(unsigned scan=0;scan<1024&&status==Status::applied;++scan){
   r.b=I(r.r[0])*q;if(checked)r.y1=0;
   if(high?r.b<=I(r.x0)*q:r.b>=I(r.x0)*q){if(checked)r.a=0;else status=Status::capacity;return;}
   if(high){step(0,-1);r.b=I(take(0,-1))*q;r.a=I(get(r.r[0]))*q;}
   else {r.a=I(take(0,1))*q;r.b=I(take(0,1))*q;}
   if(r.b<I(r.y0)*q)continue;
   if(high){r.b-=I(r.y0)*q;r.a+=r.b;put(at(0,1),wave_cache::transfer(r.b));r.y1=wave_cache::transfer(r.a);}
   else {r.y1=wave_cache::transfer(r.a);r.a+=I(r.y0)*q;r.b-=I(r.y0)*q;put(at(0,-2),wave_cache::transfer(r.a));put(at(0,-1),wave_cache::transfer(r.b));}
   if(checked){r.b=I(get(0x53b06))*q;r.b-=I(r.y0)*q;put(0x53b06,wave_cache::transfer(r.b));}
   return;
  }
  if(status==Status::applied)status=Status::invalidInput;
 }
 void run(Entry entry)noexcept {
  if(entry!=Entry::linked53B71){allocate(entry==Entry::high53B23||entry==Entry::checkedHigh53B54,entry==Entry::checkedLow53B38||entry==Entry::checkedHigh53B54);return;}
  r.b=I(r.y0)*q;r.b+=2*q;r.y0=wave_cache::transfer(r.b);allocate(false,false);if(status!=Status::applied)return;
  r.r[0]=bits(r.y1);r.b=I(r.y0)*q;r.x0=get(r.r[6]);r.b-=2*q;
  put(r.r[6],stored(r.r[0]));give(0,1,r.y0);give(0,1,r.x0);r.y0=wave_cache::transfer(r.b);r.y1=stored(r.r[0]);
 }
};
// Actual allocator entries, including authentic checked-null returns and the
// linked header's raw M0 advances. Unchecked DEBUG exhaustion is a failure.
template<class Read,class WriteJournal=Journal>Status process(Entry entry,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(entry!=Entry::low53B0F&&entry!=Entry::high53B23&&entry!=Entry::checkedLow53B38&&entry!=Entry::checkedHigh53B54&&entry!=Entry::linked53B71)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55)||registers.y0<0||(entry==Entry::linked53B71&&registers.y0>0x7ffffd))return Status::invalidInput;
 auto pending=writes;auto returned=registers;Machine<Read,WriteJournal> machine(read,pending,returned);machine.run(entry);
 if(machine.status!=Status::applied)return machine.status;registers=returned;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_allocation

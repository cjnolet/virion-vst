#pragma once
#include "ti2_canonical_registers.hpp"
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::linked_shrink {
using Word=wave_cache::Word;using I=wave_cache::I;using Registers=canonical_registers::State;
using Journal=program_context::Journal;using Space=wave_cache::Space;
enum class Entry {shrink53B7F,free53B8C};
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity};
template<class Read,class WriteJournal>class Machine {
public:
 const Read& original;WriteJournal& writes;Registers& r;Status status=Status::applied;
 static constexpr I q=0x1000000;
 Word get(unsigned at)noexcept {
  if(status!=Status::applied)return 0;if(at>0xbffffu){status=Status::invalidAddress;return 0;}
  auto value=writes.latest(at);if(!value)value=original(Space::x,at);
  if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
 }
 void put(unsigned at,Word value)noexcept {if(status!=Status::applied)return;if(at>0xbffffu)status=Status::invalidAddress;else if(!writes.stage(at,value))status=Status::capacity;}
 unsigned at(unsigned index,int delta=0)noexcept {
  if(status!=Status::applied)return 0;
  const auto value=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],delta<0?-delta:delta,r.m[index],delta<0?dsp_lab::runtime::AddressDirection::subtract:dsp_lab::runtime::AddressDirection::add);
  if(!value){status=Status::unsupportedAddressing;return 0;}return *value;
 }
 void step(unsigned index,int delta)noexcept {const auto next=at(index,delta);if(status==Status::applied)r.r[index]=next;}
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 static Word stored(unsigned value)noexcept{return Word(dsp_lab::sign_extend(value&0xffffffu,24));}
 Word take(unsigned index,int delta)noexcept {const auto value=get(r.r[index]);step(index,delta);return value;}
 void give(unsigned index,int delta,Word value)noexcept {put(r.r[index],value);step(index,delta);}
 void restore()noexcept {r.r[3]=bits(get(0x53b07));}
 void run(Entry entry)noexcept {
  if(entry==Entry::shrink53B7F){
   r.a=I(r.y1)*q;r.r[6]=bits(r.y1);r.a+=I(r.y0)*q;r.y1=wave_cache::transfer(r.a);
   step(6,-1);step(6,-1);r.b=I(get(r.r[6]))*q;r.a=I(r.y0)*q;r.a+=2*q;
   put(r.r[6],wave_cache::transfer(r.a));r.b-=r.a;r.y0=wave_cache::transfer(r.b);
   if(status!=Status::applied)return;
   if(r.y0<0){status=Status::invalidInput;return;}
  }
  put(0x53b07,stored(r.r[3]));r.b=I(get(0x53b06))*q;r.r[0]=bits(get(0x53b03));
  r.b+=I(r.y0)*q;r.r[3]=0x53b03;put(0x53b06,wave_cache::transfer(r.b));
  for(unsigned scan=0;scan<1024&&status==Status::applied;++scan){
   r.b=I(r.r[0])*q;r.x0=get(at(3,1));if(status!=Status::applied)return;
   if(r.b>=I(r.x0)*q){
    r.r[0]=bits(get(at(3,1)));r.b=I(r.r[0])*q;r.b+=2*q;step(0,-1);
    put(at(3,1),wave_cache::transfer(r.b));r.x0=get(at(3,2));
    if(status!=Status::applied)return;
    if(r.b>I(r.x0)*q){status=Status::capacity;return;}
    for(unsigned shift=0;shift<1024&&status==Status::applied;++shift){
     r.b=I(take(0,-1))*q;r.a=I(take(0,-1))*q;
     if(r.a<I(r.y1)*q){put(at(0,4),r.y0);put(at(0,3),r.y1);restore();return;}
     put(at(0,4),wave_cache::transfer(r.b));put(at(0,3),wave_cache::transfer(r.a));
    }
    if(status==Status::applied)status=Status::invalidInput;return;
   }
   r.a=(I(r.y1)+r.y0)*q;r.x1=wave_cache::transfer(r.a);
   r.a=I(take(0,1))*q;const bool prepend=r.a==I(r.x1)*q;r.b=I(take(0,1))*q;
   if(prepend){r.a-=I(r.y0)*q;r.b+=I(r.y0)*q;put(at(0,-2),wave_cache::transfer(r.a));put(at(0,-1),wave_cache::transfer(r.b));restore();return;}
   r.a+=r.b;if(r.a!=I(r.y1)*q)continue;
   r.b+=I(r.y0)*q;r.x0=stored(r.r[0]);r.a+=I(r.y0)*q;step(0,-1);put(r.r[0],wave_cache::transfer(r.b));
   r.b=I(get(at(3,1)))*q;const bool last=r.b==I(r.x0)*q;r.b=I(take(0,1))*q;
   if(last){restore();return;}
   r.y1=get(at(0));if(r.a<I(r.y1)*q){restore();return;}
   r.y0=get(at(0,1));r.b+=I(r.y0)*q;put(at(0,-1),wave_cache::transfer(r.b));
   r.b=I(get(at(3,1)))*q;r.b-=2*q;put(at(3,1),wave_cache::transfer(r.b));
   for(unsigned shift=0;shift<1024&&status==Status::applied;++shift){
    r.x1=get(at(0,2));r.x0=get(at(0,3));give(0,1,r.x1);give(0,1,r.x0);r.x0=stored(r.r[0]);
    if(r.b<=I(r.x0)*q){restore();return;}
   }
   if(status==Status::applied)status=Status::invalidInput;return;
  }
  if(status==Status::applied)status=Status::invalidInput;
 }
};
// Literal linked-allocation shrink and immediate free-table continuation.
// Unlike P53BDC this never poisons payloads or starts deferred DMA clearing.
// All canonical stores retain their original order and raw AGU modifiers.
template<class Read,class WriteJournal=Journal>Status process(Entry entry,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(entry!=Entry::shrink53B7F&&entry!=Entry::free53B8C)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55)||registers.y0<0||registers.y1<0)return Status::invalidInput;
 auto pending=writes;auto returned=registers;Machine<Read,WriteJournal> machine{read,pending,returned};machine.run(entry);
 if(machine.status!=Status::applied)return machine.status;registers=returned;writes=pending;return Status::applied;
}
} // namespace virion::ti2::linked_shrink

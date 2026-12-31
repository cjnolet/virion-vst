#pragma once
#include "ti2_canonical_bus.hpp"
#include "ti2_canonical_linked_shrink.hpp"

namespace virion::ti2::canonical_release {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Entry {free53BDC,chain53BEB,poll53C24};
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,invalidChain};
template<class Read,class WriteJournal>class Machine {
public:
 const Read& original;WriteJournal& writes;Registers& r;Status status=Status::applied;static constexpr I q=0x1000000;
 static unsigned bits(Word v)noexcept{return unsigned(v)&0xffffffu;}
 static Word word(unsigned v)noexcept{return Word(dsp_lab::sign_extend(v&0xffffffu,24));}
 static Word low(I v)noexcept{return word(unsigned(std::uint64_t(v)&0xffffffu));}
 Word get(Space area,unsigned at)noexcept {
  if(status!=Status::applied)return 0;const auto key=canonical_bus::key(area,at);if(!key){status=Status::invalidAddress;return 0;}
  auto v=writes.latest(*key);if(!v)v=original(area,at);if(!v||!wave_cache::word(*v)){status=Status::missingWord;return 0;}return *v;
 }
 Word x(unsigned at)noexcept{return get(Space::x,at);}
 void put(unsigned at,Word v)noexcept {
  if(status!=Status::applied)return;const auto key=canonical_bus::key(Space::x,at);
  if(!key){status=Status::invalidAddress;return;}if(!writes.stage(*key,v))status=Status::capacity;
 }
 unsigned at(unsigned index,int delta=0)noexcept {
  if(status!=Status::applied)return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],delta<0?-delta:delta,r.m[index],delta<0?dsp_lab::runtime::AddressDirection::subtract:dsp_lab::runtime::AddressDirection::add);
  if(!next){status=Status::unsupportedAddressing;return 0;}return *next;
 }
 void step(unsigned index,int delta)noexcept{const auto next=at(index,delta);if(status==Status::applied)r.r[index]=next;}
 Word take(unsigned index)noexcept{const auto v=x(r.r[index]);step(index,1);return v;}
 void give(unsigned index,Word v)noexcept{put(r.r[index],v);step(index,1);}
 void immediate()noexcept {
  if(status!=Status::applied)return;
  const auto result=linked_shrink::process(linked_shrink::Entry::free53B8C,r,original,writes);
  switch(result){case linked_shrink::Status::applied:return;case linked_shrink::Status::missingWord:status=Status::missingWord;return;case linked_shrink::Status::capacity:status=Status::capacity;return;case linked_shrink::Status::invalidAddress:status=Status::invalidAddress;return;case linked_shrink::Status::unsupportedAddressing:status=Status::unsupportedAddressing;return;default:status=Status::invalidInput;return;}
 }
 void poll()noexcept {
  r.r[6]=bits(x(0x53b09));
  for(unsigned scan=0;scan<2048&&status==Status::applied;++scan){
   r.a=I(word(r.r[6]))*q;r.y1=word(r.r[6]);
   if(!r.a){put(0x53b0a,wave_cache::transfer(r.a));put(0x53b09,wave_cache::transfer(r.a));return;}
   r.x0=x(0x53b0b);r.x1=get(Space::y,0x4d);
   if(r.a==I(r.x0)*q){put(0x53b09,wave_cache::transfer(r.a));return;}
   r.y0=x(r.r[6]);give(6,r.x1);r.x0=x(r.r[6]);give(6,r.x1);r.r[6]=bits(r.x0);immediate();
  }
  if(status==Status::applied)status=Status::invalidChain;
 }
 void chain()noexcept {
  put(0x53b0d,word(r.r[6]));poll();r.r[6]=bits(x(0x53b0d));r.a=0;r.r[0]=bits(x(0x53b0a));
  r.b=I(x(r.r[6]))*q;put(r.r[6],wave_cache::transfer(r.a));if(!r.b||status!=Status::applied)return;
  r.a=I(word(r.r[0]))*q;r.r[6]=bits(wave_cache::transfer(r.b));
  if(r.a){
   r.a=I(x(0x53b0c))*q;if(!r.a)r.a=r.b;put(at(0,1),word(r.r[6]));put(0x53b0c,wave_cache::transfer(r.a));
  }else{
   put(0x53b09,word(r.r[6]));put(0x53b0b,word(r.r[6]));bool stopped=false;
   for(unsigned scan=0;scan<2048&&status==Status::applied;++scan){
    r.a=I(take(6))*q;r.a-=3*q;const bool shortBlock=r.a<0;
    const auto link=take(6);r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(link),56);
    if(!shortBlock){
     put(0xffffef,0x4d);put(0xffffee,word(r.r[6]));put(0xffffed,wave_cache::transfer(r.a));put(0xffffec,word(0xd802c1));
     put(0x53b0c,low(r.a));step(6,-1);step(6,-1);stopped=true;break;
    }
    put(0x53b0b,low(r.a));r.a=I(low(r.a))*q;step(6,-1);step(6,-1);
    if(!r.a){stopped=true;break;}r.r[6]=bits(wave_cache::transfer(r.a));
   }
   if(!stopped&&status==Status::applied){status=Status::invalidChain;return;}
  }
  for(unsigned scan=0;scan<2048&&status==Status::applied;++scan){
   r.a=I(x(at(6,1)))*q;r.x0=word(r.r[6]);r.r[6]=bits(wave_cache::transfer(r.a));
   if(!r.a){put(0x53b0a,r.x0);return;}
  }
  if(status==Status::applied)status=Status::invalidChain;
 }
 void free()noexcept {
  r.r[6]=0x53b08;r.a=I(r.y0)*q;r.r[0]=bits(r.y1);
  if(r.a<=32*q){r.x0=get(Space::y,0x4d);for(unsigned i=0;i<bits(r.y0)&&status==Status::applied;++i)give(0,r.x0);immediate();}
  else{give(0,r.y0);r.a=0;put(r.r[6],r.y1);put(r.r[0],wave_cache::transfer(r.a));chain();}
 }
};
// Literal RAM and peripheral-command publication. DMA execution/completion is
// a separate executing peripheral phase, never inferred from queue insertion.
// Ordinary SR_SC-clear arithmetic; flags/interrupt masking remain caller-owned.
template<class Read,class WriteJournal=Journal>
Status process(Entry entry,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(entry!=Entry::free53BDC&&entry!=Entry::chain53BEB&&entry!=Entry::poll53C24)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 if(entry==Entry::free53BDC&&(registers.y0<0||registers.y1<0))return Status::invalidInput;
 auto pending=writes;auto r=registers;Machine<Read,WriteJournal> machine{read,pending,r};
 if(entry==Entry::free53BDC)machine.free();else if(entry==Entry::chain53BEB)machine.chain();else machine.poll();
 if(machine.status!=Status::applied)return machine.status;writes=pending;registers=r;return Status::applied;
}
} // namespace virion::ti2::canonical_release

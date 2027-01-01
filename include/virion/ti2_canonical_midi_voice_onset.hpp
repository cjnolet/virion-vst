#pragma once
#include "ti2_canonical_midi_note_on.hpp"
#include "ti2_canonical_midi_note_registers.hpp"
#include "ti2_canonical_midi_router.hpp"
#include "ti2_canonical_full_voice_initialization.hpp"
#include "ti2_canonical_key_scale.hpp"
#include "ti2_canonical_program_lifecycle.hpp"
#include "ti2_canonical_receiver_services.hpp"

namespace virion::ti2::canonical_midi_voice_onset {
namespace Onset=canonical_midi_note_on;
namespace NoteRegisters=canonical_midi_note_registers;
using namespace canonical_voice_initialization;

template<class Read,class Writes,class Calls>
class Machine:public NoteRegisters::Machine<Read,Writes> {
 using Base=NoteRegisters::Machine<Read,Writes>;
public:
 using Base::r;using Base::get;using Base::y;using Base::put;using Base::sy;using Base::at;
 using Base::step;using Base::q;using Base::bits;using Base::stored;using Base::wrap;using Base::good;
 Machine(const Read& read,Writes& writes,Registers& registers,Reject& rejected,Calls& calls,
         const ReturnStack& stack,unsigned loopAddress)noexcept:
     Base(read,writes,registers,rejected),calls_(calls),stack_(stack),loopAddress_(loopAddress){}

 void ordinary()noexcept {
  r.a=I(y(at(4,0x118)))*q;r.x0=0x50000;
  if(!r.a||r.a==I(r.x0)*q){
   r.a=I(get(at(1,0x111)))*q;
   if(!r.a&&queue())return;
  }
  r.a=I(get(0x485a4))*q;if(r.a&&!complete(canonical_key_scale::process(canonical_key_scale::Entry::on53292,r,this->original,this->writes),0x53292))return;
  r.b=I(get(at(1,0xb1)))*q;if(r.b==I(0x30000)*q){
   auto stack=stack_;
   if(!push(stack,0x53390)){this->issue={Status::invalidInput,0x51aa9};return;}
   if(!complete(canonical_receiver_services::flushFromEntry(r,this->original,this->writes,&stack,loopAddress_),0x51aa9))return;
  }
  r.a=I(y(at(4,0x118)))*q;if(r.a==I(0x50000)*q&&!gate())return;
  r.a=I(get(at(1,0x93)))*q;if(r.a==I(0x20000)*q&&!gate())return;
  r.a=I(get(at(1,0x111)))*q;
  if(r.a){
   r.a=I(y(at(4,0x112)))*q;r.x0=-0x800000;put(0x4923e,r.x0);
   if(r.a)pair(0);else singleton(0);
   return;
  }
  r.x0=y(at(4,-0xb));put(at(1,-0xb),r.x0);saveEvent();
  put(1,stored(r.r[1]));sy(1,stored(r.r[4]));
  r.a=I(y(at(4,0x117)))*q;r.x0=0x10000;r.a=wrap(r.a+I(r.x0)*q);
  if(!good())return;
  const auto lanes=wave_cache::transfer(r.a);
  if(lanes<0x10000||lanes>0x7f0000||(bits(lanes)&0xffffu)){
   this->issue={Status::invalidInput,0x533aa};return;
  }
  r.b=dsp_lab::runtime::detail::floorShiftI64<17>(r.a);put(0x4923d,lanes);
  r.x0=wave_cache::transfer(r.b);r.b=0x7fffff;
  const auto divided=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.b),false,false,false},r.x0,24);
  if(!divided){this->issue={Status::invalidInput,0x533b2};return;}
  r.b=wrap(I(divided->accumulator)*2);r.x0=0;put(0x4923e,r.x0);put(0x4923f,this->low(r.b));
  if(bits(lanes)&0x10000u){
   r.x0=0x10000;r.a=wrap(r.a-I(r.x0)*q);put(0x4923d,wave_cache::transfer(r.a));
   singleton(0x533c0);reloadEvent();
  }
  for(unsigned i=0;i<=63&&good();++i){
   r.a=I(get(0x4923d))*q;r.x0=0x20000;if(!r.a)return;
   r.a=wrap(r.a-I(r.x0)*q);r.b=I(get(0x4923e))*q;r.x0=get(0x4923f);
   r.b=wrap(r.b+I(r.x0)*q);put(0x4923d,wave_cache::transfer(r.a));put(0x4923e,wave_cache::transfer(r.b));
   pair(0x533d1);reloadEvent();
  }
  if(good())this->issue={Status::invalidInput,0x533c3};
 }

 void held()noexcept {
  r.n[1]=0x126;r.r[2]=at(1,int(r.n[1]));r.n[2]=r.r[2]<0x4000?0:0x169;
  r.a=I(y(at(4,0x11b)))*q;r.x0=stored(r.r[2]);r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a>=I(r.x0)*q||!good())return;
  sy(at(2,int(r.n[2])),r.y0);put(r.r[2],r.y1);step(2,1);sy(at(4,0x11b),stored(r.r[2]));
  legato();
 }

 // P5348D also follows release of the newest held key. That entry already
 // has the restored pitch and velocity and must not enqueue another key.
 void legato()noexcept {
  sy(0x34,stored(r.r[1]));if(!part(canonical_part_context::Entry::select24C))return;
  r.a=wrap(I(std::uint64_t(I(get(at(1,5)))*q)<<16));r.r[1]=bits(y(0x34));r.x0=get(0x49235);
  if(!r.a){ordinary();return;}
  retrigger();
 }
protected:
 template<class S>bool complete(S status,unsigned pc)noexcept {
  if(status!=S::applied)this->issue={status==S::missingWord?Status::missingWord:
     status==S::invalidAddress?Status::invalidAddress:status==S::capacity?Status::capacity:
     status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput,pc};
  return good();
 }
 bool part(canonical_part_context::Entry entry)noexcept {
  if(!good())return false;
  return complete(canonical_part_context::process(entry,r,this->original,this->writes),unsigned(entry));
 }
private:
 Calls& calls_;
 const ReturnStack& stack_;
 unsigned loopAddress_;
 void saveEvent()noexcept {put(3,r.y1);sy(3,r.y0);}
 void reloadEvent()noexcept {this->loadY3();r.r[1]=bits(get(1));r.r[4]=bits(y(1));}
 static bool push(ReturnStack& stack,unsigned pc)noexcept {
  if(!pc)return true;
  if(stack.size>=63)return false;
  for(unsigned i=stack.size;i>0;--i)stack.top[i]=stack.top[i-1];
  stack.top[0]=pc;++stack.size;return true;
 }
 bool gate()noexcept {
  if(!good())return false;
  const auto result=canonical_program_lifecycle::process(canonical_program_lifecycle::Entry::gate535C2,r,this->original,this->writes);
  return complete(result.status,0x535c2);
 }
 // Return true when the actual P53CEF path completes the caller or defers
 // to the strided event buffer. Otherwise P53DEE restores the chosen part.
 bool queue()noexcept {
  if(!part(canonical_part_context::Entry::select24C))return true;
  r.r[5]=0x53dee;r.a=I(get(0x54136))*q;r.x1=y(0x16);
  r.a=I(stored(bits(this->high(r.a))&bits(r.x1)))*q;r.b=I(get(0x48293))*q;
  if(r.b)r.a=wrap(r.a-I(r.x1)*q);
  if(r.a||!good())return true;
  r.a=I(get(at(1,0x38)))*q;
  if(r.a)return !part(canonical_part_context::Entry::part257);
  r.a=I(get(0x548d4))*q;r.x0=get(0x53c58);
  if(r.a<=I(0x280000)*q||r.a<=I(r.x0)*q)return !part(canonical_part_context::Entry::part257);
  r.a=I(get(0x53c60))*q;if(r.a)return !part(canonical_part_context::Entry::part257);
  r.a=I(get(0x53c5c))*q;r.x1=get(0x54132);
  if(r.a!=I(r.x1)*q){
   if(r.a)return !part(canonical_part_context::Entry::part257);
   r.a=I(get(at(1,6)))*q;if(!r.a)return !part(canonical_part_context::Entry::part257);
   put(0x53c5c,r.x1);
  }
  enqueue();return true;
 }
 void enqueue()noexcept {
  r.x0=-0x10000;put(0x53c5f,r.x0);r.r[0]=bits(get(0x53c55));r.n[0]=0x20;
  put(0x547d8,r.y1);put(0x547d9,r.y0);r.x0=0x123456;
  queueWord(r.x0);r.x0=get(0x54136);queueWord(r.x0);queueWord(r.y1);queueWord(r.y0);
  r.x1=get(0x54145);queueWord(r.x1);r.a=0;r.b=wrap((I(stored(r.r[0]))+0xc0)*q);
  r.x0=get(0x53c57);put(r.r[0],0);if(r.b<I(r.x0)*q)r.b=0;
  put(0x53c55,stored(r.r[0]));put(0x53c60,wave_cache::transfer(r.b));this->admit();
  r.y1=get(0x547d8);r.y0=get(0x547d9);
 }
 void queueWord(Word value)noexcept {sy(r.r[0],value);step(0,int(r.n[0]));}
 bool freshVoice(unsigned following)noexcept {
  const auto boundary=this->fresh(following);
  if(!good()||boundary!=NoteRegisters::FreshBoundary::work55FE5)return false;
  this->work();this->afterWork();return good();
 }
 void source(unsigned outerReturn,unsigned innerReturn=0)noexcept {
  auto stack=stack_;
  if(!good())return;
  if(!push(stack,outerReturn)||!push(stack,innerReturn)){this->issue={Status::invalidInput,0x564cb};return;}
  const auto returned=canonical_full_voice_initialization::process(0x564cb,r,this->original,this->writes,calls_,&stack,loopAddress_);
  if(!returned)this->issue=returned;
 }
 void singleton(unsigned outerReturn)noexcept {
  if(!freshVoice(0x533d6))return;
  r.x0=0;put(at(0,0x30),r.x0);sy(at(0,0x30),r.x0);this->activation();
  sy(at(0,0x2e),wave_cache::transfer(r.a));source(outerReturn);
 }
 void pair(unsigned outerReturn)noexcept {
  if(!freshVoice(0x533df))return;
  put(0x49240,stored(r.r[0]));if(!freshVoice(0x533e2))return;
  r.r[5]=bits(get(0x49240));r.a=I(get(0x4923e))*q;put(at(0,0x30),stored(r.r[5]));
  r.b=r.a;r.a=wrap(-r.a);put(at(5,0x30),stored(r.r[0]));
  sy(at(0,0x30),wave_cache::transfer(r.a));sy(at(5,0x30),wave_cache::transfer(r.b));
  this->activation();sy(at(0,0x2e),wave_cache::transfer(r.a));sy(at(5,0x2e),wave_cache::transfer(r.a));
  source(outerReturn,0x533f3);r.r[0]=bits(get(0x49240));put(2,stored(r.r[0]));
  r.x0=get(at(0,0x2b));sy(2,r.x0);source(outerReturn);
 }
 void replace()noexcept {
  saveEvent();
  if(!complete(canonical_key_reset::process(canonical_key_reset::Entry::programSteal5361E,r,this->original,this->writes),0x5361e))return;
  this->loadY3();r.x0=get(0x55868);put(0x54145,r.x0);ordinary();
 }
 bool findRetained()noexcept {
  r.r[0]=0x50;r.n[0]=0x32;r.x0=stored(r.r[1]);r.x1=get(0x4923f);r.a=I(get(0x49236))*q;
  const auto count=wave_cache::transfer(r.a);
  if(count<0||count>55){this->issue={Status::invalidInput,0x534a7};return false;}
  for(int i=0;i<count&&good();++i){
   r.a=I(get(at(0,0x2c)))*q;
   if(r.a==I(r.x0)*q){
    r.a=I(get(at(0,0x2d)))*q;
    if(r.a<=I(r.x1)*q){
     r.a=I(y(at(0,0x2c)))*q;if(r.a!=I(0x50000)*q)return good();
    }
   }
   step(0,int(r.n[0]));
  }
  return false;
 }
 void retrigger()noexcept {
  put(0x4923d,wave_cache::transfer(r.a));put(0x4923f,r.x0);
  r.x0=y(at(4,0x117));r.a=wrap(r.a-I(r.x0)*q);r.x0=0x10000;r.a=wrap(r.a-I(r.x0)*q);
  if(r.a){replace();return;}
  for(unsigned attempt=0;attempt<55&&good();++attempt){
   if(!findRetained()){if(good())replace();return;}
   r.b=I(y(at(4,0x118)))*q;r.a=r.b<I(0x30000)*q?0:-I(0x10000)*q;
   r.b=I(y(at(0,0x2c)))*q;if(r.b>=I(0x20000)*q){replace();return;}
   if(r.b==-I(0x20000)*q)r.a=0;
   put(0x49239,wave_cache::transfer(r.b));put(0x49238,wave_cache::transfer(r.a));
   if(r.b<-I(0x20000)*q){replace();return;}
   const bool held=r.a<0;
   r.b=I(r.y0)*q;r.y0=get(at(0,0x2f));if(held)r.b=I(r.y0)*q;r.y0=wave_cache::transfer(r.b);
   if(!held){
    r.b=I(get(at(0,0)))*q;
    if(r.b<I(0x400000)*q){r.b=I(get(at(1,-0x40)))*q;if(r.b>I(0x100000)*q){replace();return;}}
   }
   r.a=I(get(at(0,0x30)))*q;r.b=I(get(0x4923d))*q;r.x0=0x10000;
   if(r.a)r.b=wrap(r.b-I(r.x0)*q);
   r.b=wrap(r.b-I(r.x0)*q);put(0x4923d,wave_cache::transfer(r.b));
   updateRetained(0x534eb);r.a=I(get(at(0,0x30)))*q;r.r[0]=bits(wave_cache::transfer(r.a));
   if(r.a)updateRetained(0x534f0);
   r.b=I(get(0x4923d))*q;if(!r.b)return;
  }
  if(good())this->issue={Status::invalidInput,0x534a0};
 }
 void updateRetained(unsigned sourceReturn)noexcept {
  put(at(0,0x2e),r.y1);put(at(0,0x2f),r.y0);r.a=I(get(0x4923b))*q;if(!r.a)r.a=I(r.y0)*q;
  sy(at(0,0x2f),wave_cache::transfer(r.a));
  r.a=I(get(at(0,0)))*q;r.x0=0x10000;r.b=I(get(0x49238))*q;if(r.a<I(0x100)*q)r.b=I(r.x0)*q;
  sy(at(0,0x2c),r.x0);put(0x49238,wave_cache::transfer(r.b));
  const auto serial=bits(get(0x49235));
  r.a=wrap(I((std::uint64_t(r.a)&~std::uint64_t{0xffffff})|serial)+1);
  const auto advanced=stored(unsigned(std::uint64_t(r.a)&0xffffffu));
  put(at(0,0x2d),advanced);put(0x49235,advanced);
  r.a=I(r.y0)*q;this->velocity1B9();r.y0=wave_cache::transfer(r.a);
  put(0,stored(r.r[1]));sy(0,stored(r.r[4]));put(2,stored(r.r[0]));saveEvent();
  r.r[5]=bits(get(at(0,0x2b)));sy(2,stored(r.r[5]));r.r[5]=bits(get(at(5,0x33)));
  sy(0x34,stored(r.r[1]));if(!part(canonical_part_context::Entry::select24C))return;
  r.x0=-1;sy(at(5,0x10),r.x0);r.a=I(y(at(5,7)))*q;r.x0=0x20000;
  if(r.a<=I(r.x0)*q){r.a=wrap(I(get(at(1,4)))*q+q);r.x0=0;sy(at(5,0xd),0);put(at(1,4),wave_cache::transfer(r.a));}
  r.a=I(y(at(5,8)))*q;r.x0=0x40000;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;
  sy(at(5,7),r.x0);sy(at(5,8),wave_cache::transfer(r.a));r.r[1]=bits(y(0x34));source(sourceReturn);
 }
};

// Exact register-carrying routes through the ordinary and held-key owners.
template<class Read,class Calls,class Writes=Journal>
Result process(Onset::Continuation continuation,Registers& registers,const Read& read,Writes& writes,
               Calls& calls,const ReturnStack& stack,unsigned loopAddress)noexcept {
 if(continuation!=Onset::Continuation::polyphonic53379&&continuation!=Onset::Continuation::held5347D)
  return {Status::unsupportedEntry,unsigned(continuation)};
 if(!NoteRegisters::valid(registers)||!stack.valid()||!stack.size||loopAddress>0xffffffu)return {Status::invalidInput};
 auto next=registers;
 auto pending=writes;
 auto nextCalls=calls;
 Reject reject;
 Machine<Read,Writes,Calls> machine(read,pending,next,reject,nextCalls,stack,loopAddress);
 if(continuation==Onset::Continuation::polyphonic53379)machine.ordinary();else machine.held();
 const auto result=machine.result();
 if(!result)return result;
 registers=next;
 writes=pending;
 calls=nextCalls;
 return result;
}

// The mirrored P53337 handler uses the real Router state, including caller
// stack and LA. Direct-program, ARP, release and active Atomizer terminals
// remain explicit rejections until their complete register contracts join.
template<class Calls>struct PartNoteOnCalls {
 Calls sources;
 template<class Read>
 bool operator()(unsigned entry,midi_router::State& state,const Read& read,Journal& writes,
                 const ReturnStack* stack,std::optional<unsigned> loopAddress)noexcept {
  if(entry!=unsigned(Onset::Entry::incoming53337)||!stack||!loopAddress)return false;
  auto next=state.registers;
  auto pending=writes;
  Onset::Result dispatch;
  if(Onset::process(Onset::Entry::incoming53337,next,read,pending,dispatch)!=Onset::Status::applied)return false;
  if(dispatch.continuation!=Onset::Continuation::returned&&
     !process(dispatch.continuation,next,read,pending,sources,*stack,*loopAddress))return false;
  state.registers=next;
  writes=pending;
  return true;
 }
};
} // namespace virion::ti2::canonical_midi_voice_onset

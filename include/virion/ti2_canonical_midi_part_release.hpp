#pragma once
#include "ti2_canonical_arpeggiator_keys.hpp"
#include "ti2_canonical_midi_voice_onset.hpp"
#include "ti2_canonical_note_release.hpp"

namespace virion::ti2::canonical_midi_part_release {
namespace Onset=canonical_midi_note_on;
namespace VoiceOnset=canonical_midi_voice_onset;
namespace ArpKeys=canonical_arpeggiator_keys;
using namespace canonical_voice_initialization;

enum class Entry:unsigned {noteOff53548=0x53548,arpNoteOn516A4=0x516a4};

template<class Read,class Writes,class Calls>class Machine;

template<class Calls>struct KeyVoiceCalls {
 Calls sources;
 template<class Read,class Writes>
 ArpKeys::Status operator()(unsigned entry,Registers& r,const Read& read,Writes& writes,
                           const ReturnStack* stack,std::optional<unsigned> loopAddress)noexcept {
  if(!stack||!stack->valid()||!stack->size||!loopAddress||*loopAddress>0xffffffu)
   return ArpKeys::Status::invalidInput;
  return (*this)(entry,r,read,writes,*stack,*loopAddress);
 }
 template<class Read,class Writes>
 ArpKeys::Status operator()(unsigned entry,Registers& r,const Read& read,Writes& writes,
                           const ReturnStack& stack,unsigned loopAddress)noexcept {
  Reject reject;
  Machine<Read,Writes,Calls> target(read,writes,r,reject,sources,stack,loopAddress);
  switch(entry){
   case 0x53372:target.matrixOn();break;
   case 0x53379:target.ordinary();break;
   case 0x5348d:target.legato();break;
   case 0x5355f:target.releaseSelected();break;
   default:return ArpKeys::Status::unsupportedCall;
  }
  using S=ArpKeys::Status;
  switch(target.result().status){
   case Status::applied:return S::applied;
   case Status::missingWord:return S::missingWord;
   case Status::invalidAddress:return S::invalidAddress;
   case Status::unsupportedAddressing:return S::unsupportedAddressing;
   case Status::capacity:return S::capacity;
   case Status::unsupportedCall:case Status::unsupportedEntry:return S::unsupportedCall;
   default:return S::invalidInput;
  }
 }
};

template<class Read,class Writes,class Calls>
class Machine:public VoiceOnset::Machine<Read,Writes,Calls> {
 using Base=VoiceOnset::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::get;using Base::y;using Base::put;using Base::sy;using Base::at;
 using Base::step;using Base::q;using Base::bits;using Base::stored;using Base::wrap;using Base::good;
 using Base::part;using Base::complete;
 Machine(const Read& read,Writes& writes,Registers& registers,Reject& rejected,Calls& calls,
         const ReturnStack& stack,unsigned loopAddress)noexcept:
     Base(read,writes,registers,rejected,calls,stack,loopAddress),sources_(calls),
     stack_(stack),loopAddress_(loopAddress){}

 void release()noexcept {
  put(1,stored(r.r[1]));
  if(!part(canonical_part_context::Entry::select24C))return;
  const auto offset=canonical_character_control::process(0x124,r,this->original,this->writes);
  if(!complete(offset.status,0x124))return;
  r.a=I(get(at(2,0x566b0)))*q;put(3,r.y1);sy(3,r.y0);
  if(r.a){
   r.a=I(get(0x5eead))*q;r.x0=get(0x54132);const bool active=r.a==I(r.x0)*q;
   r.a=I(r.y1)*q;
   if(active){this->issue={Status::unsupportedCall,0x5efa0};return;}
  }
  r.r[1]=bits(get(1));put(0x4923b,r.y0);put(0x482c6,stored(r.r[1]));
  r.a=I(get(at(1,0x111)))*q;r.x0=0x20000;if(r.a==I(r.x0)*q||!good())return;
  r.a=I(get(at(1,0x95)))*q;
  if(r.a){arpKey(ArpKeys::Entry::off51768);return;}
  releaseSelected();
 }

 void matrixOn()noexcept {
  r.a=I(y(at(4,0x118)))*q;r.x0=0x50000;
  if(!r.a||r.a==I(r.x0)*q)this->ordinary();else Base::held();
 }

 void releaseSelected()noexcept {
  r.x0=get(0x55868);put(0x54145,r.x0);r.a=I(y(at(4,0x118)))*q;r.x0=0x50000;
  if(!r.a||r.a==I(r.x0)*q)physical();else releaseHeld();
 }

 void arpKey(ArpKeys::Entry entry)noexcept {
  if(!good())return;
  KeyVoiceCalls<Calls> callbacks{sources_};
  const auto result=ArpKeys::process(entry,r,this->original,this->writes,callbacks,stack_,loopAddress_);
  if(result){sources_=callbacks.sources;return;}
  if(result.status==ArpKeys::Status::unsupportedCall){this->issue={Status::unsupportedCall,result.endpoint};return;}
  complete(result.status,result.endpoint);
 }

private:
 Calls& sources_;
 const ReturnStack& stack_;
 unsigned loopAddress_;

 void physical()noexcept {
  if(!good())return;
  canonical_note_release::Result result;
  complete(canonical_note_release::process(canonical_note_release::Entry::queued53569,
                                           r,this->original,this->writes,result),0x53569);
 }

 void releaseHeld()noexcept {
  r.n[1]=0x11c;r.r[2]=at(1,int(r.n[1]));r.n[2]=r.r[2]<0x4000?0:0x169;
  const auto end=y(at(4,0x11b));
  if(end<stored(r.r[2])||end>stored(at(1,0x126))){this->issue={Status::invalidInput,0x53521};return;}
  r.a=wrap((I(end)-1)*q);r.b=I(stored(r.r[2]))*q;r.y0=wave_cache::transfer(r.a);
  if(r.b>=r.a){
   r.a=I(get(r.r[2]))*q;
   if(r.a==I(r.y1)*q)sy(at(4,0x11b),stored(r.r[2]));
   physical();return;
  }
  for(unsigned i=0;i<=10&&good();++i){
   r.a=I(get(r.r[2]))*q;r.b=I(stored(r.r[2]))*q;
   if(r.a==I(r.y1)*q){removeHeld();return;}
   step(2,1);
   if(r.b>I(r.y0)*q){physical();return;}
  }
  if(good())this->issue={Status::invalidInput,0x5352d};
 }

 void removeHeld()noexcept {
  r.r[5]=at(2,1);r.n[5]=r.n[2];r.b=I(stored(r.r[2]))*q;
  if(r.b==I(r.y0)*q){
   step(2,-1);r.y1=get(r.r[2]);r.y0=y(at(2,int(r.n[2])));
   sy(at(4,0x11b),wave_cache::transfer(r.b));this->legato();return;
  }
  for(unsigned i=0;i<=10&&good();++i){
   r.x0=y(at(5,int(r.n[5])));r.x1=get(r.r[5]);step(5,1);
   sy(at(2,int(r.n[2])),r.x0);put(r.r[2],r.x1);step(2,1);
   r.b=I(stored(r.r[2]))*q;
   if(r.b>I(r.y0)*q){step(2,-1);sy(at(4,0x11b),stored(r.r[2]));return;}
  }
  if(good())this->issue={Status::invalidInput,0x5353d};
 }
};

template<class Read,class Calls,class Writes=Journal>
Result process(Entry entry,Registers& registers,const Read& read,Writes& writes,Calls& calls,
               const ReturnStack& stack,unsigned loopAddress)noexcept {
 if((entry!=Entry::noteOff53548&&entry!=Entry::arpNoteOn516A4)||
    !canonical_midi_note_registers::valid(registers)||!stack.valid()||!stack.size||loopAddress>0xffffffu)
  return {Status::invalidInput,unsigned(entry)};
 auto next=registers;
 auto pending=writes;
 auto nextCalls=calls;
 Reject reject;
 Machine<Read,Writes,Calls> machine(read,pending,next,reject,nextCalls,stack,loopAddress);
 if(entry==Entry::noteOff53548)machine.release();else machine.arpKey(ArpKeys::Entry::on516A4);
 const auto result=machine.result();
 if(!result)return result;
 registers=next;
 writes=pending;
 calls=nextCalls;
 return result;
}

template<class Read,class Calls,class Writes=Journal>
Result process(Registers& registers,const Read& read,Writes& writes,Calls& calls,
               const ReturnStack& stack,unsigned loopAddress)noexcept {
 return process(Entry::noteOff53548,registers,read,writes,calls,stack,loopAddress);
}

// Mirror P53337 and P53548 using their exact call-site context. A velocity
// zero P53337 follows the same native release terminal as its original tail.
template<class Calls>struct PartNoteCalls {
 Calls sources;
 template<class Read>
 bool operator()(unsigned entry,midi_router::State& state,const Read& read,Journal& writes,
                 const ReturnStack* stack,std::optional<unsigned> loopAddress)noexcept {
  if(!stack||!loopAddress)return false;
  if(entry!=unsigned(Onset::Continuation::release53548)&&entry!=unsigned(Onset::Entry::incoming53337))return false;
  auto next=state.registers;
  auto pending=writes;
  Onset::Continuation continuation=Onset::Continuation::release53548;
  if(entry==unsigned(Onset::Entry::incoming53337)){
   Onset::Result dispatch;
   if(Onset::process(Onset::Entry::incoming53337,next,read,pending,dispatch)!=Onset::Status::applied)return false;
   continuation=dispatch.continuation;
  }
  switch(continuation){
   case Onset::Continuation::returned:break;
   case Onset::Continuation::polyphonic53379:case Onset::Continuation::held5347D:
    if(!VoiceOnset::process(continuation,next,read,pending,sources,*stack,*loopAddress))return false;
    break;
   case Onset::Continuation::release53548:case Onset::Continuation::arp516A4:
    if(!process(Entry(unsigned(continuation)),next,read,pending,sources,*stack,*loopAddress))return false;
    break;
   default:return false;
  }
  state.registers=next;
  writes=pending;
  return true;
 }
};
} // namespace virion::ti2::canonical_midi_part_release

#pragma once
#include "ti2_canonical_arpeggiator.hpp"

namespace virion::ti2::canonical_arpeggiator_keys {
using canonical_arpeggiator::Status;
using canonical_arpeggiator::Registers;
using canonical_arpeggiator::Word;
using canonical_arpeggiator::I;
using canonical_arpeggiator::Space;
using canonical_arpeggiator::Journal;
using canonical_registers::ReturnStack;

enum class Entry:unsigned {on516A4=0x516a4,off51768=0x51768};
struct Result {
 Status status=Status::applied;
 unsigned endpoint=0;
 explicit operator bool()const noexcept{return status==Status::applied;}
};

namespace detail {
template<class Read,class Writes,class Calls>
class Keys:public canonical_arpeggiator::detail::Machine<Read,Writes,Calls> {
 using Base=canonical_arpeggiator::detail::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::io;using Base::calls;using Base::issue;using Base::q;
 using Base::word;using Base::wrap;using Base::bits;using Base::transfer;using Base::low;
 using Base::get;using Base::put;using Base::px;using Base::py;using Base::sx;using Base::sy;
 using Base::at;using Base::step;using Base::spend;using Base::good;using Base::within;
 unsigned rejected=0;
 Keys(Registers& registers,const Read& read,Writes& writes,Calls& dependencies,
      const ReturnStack& stack,unsigned loopAddress,unsigned budget)noexcept:
     Base{registers,{read,writes},dependencies,budget}{
  this->actualStack=stack;
  this->stackKnown=true;
  this->actualLoopAddress=loopAddress;
 }

 bool run(Entry entry)noexcept {
  saveEvent();r.b=I(px(0x95))*q;
  const bool matrix=r.b==I(0x51607)*q;
  const bool noteOn=entry==Entry::on516A4;
  if(!matrix)return noteOn?press():releaseKey();
  const auto entryReturn=noteOn?0x516ab:0x5176f;
  if(!within(entryReturn,[&]{return noteOn?press():releaseKey();}))return false;
  loadEvent();
  return matrixContinuation(noteOn?0x53372:0x5355f);
 }

private:
 void saveEvent(unsigned address=3)noexcept {put(Space::x,address,r.y1);put(Space::y,address,r.y0);}
 void loadEvent(unsigned address=3)noexcept {r.y1=get(Space::x,address);r.y0=get(Space::y,address);}
 Word heldVelocity()noexcept {return get(Space::y,at(2,int(r.n[2])));}
 void heldVelocity(Word value)noexcept {put(Space::y,at(2,int(r.n[2])),value);}

 bool matrixContinuation(unsigned entry)noexcept {
  if(!spend())return false;
  const auto status=canonical_registers::callReceiver(calls,entry,r,io.original,io.writes,
      &this->actualStack,this->actualLoopAddress);
  if(status!=Status::applied){issue=status;rejected=entry;}
  return this->valid();
 }

 bool selectProgram()noexcept {
  using Context=canonical_program_context::Status;
  const auto status=canonical_program_context::process(canonical_program_context::Entry::select113,r,io.original,io.writes);
  if(status!=Context::applied)issue=status==Context::missingWord?Status::missingWord:
     status==Context::invalidAddress?Status::invalidAddress:status==Context::capacity?Status::capacity:
     status==Context::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;
  return good();
 }

 bool releaseKey()noexcept {
  r.n[1]=0xa1;r.r[2]=at(1,int(r.n[1]));if(!this->primitive(0x1df))return false;
  for(;;){
   if(!spend())return false;
   r.x0=py(0x97);r.b=I(word(r.r[2]))*q;
   if(r.b>=I(r.x0)*q)return good();
   for(;;){
    if(!spend())return false;
    r.a=I(get(Space::x,r.r[2]))*q;r.b=I(word(r.r[2]))*q;
    if(r.a==I(r.y1)*q)break;
    step(2);
    if(r.b>=I(r.x0)*q)return good();
   }
   r.b=I(heldVelocity())*q;step(2);if(r.b<0)continue;
   step(2,-1);r.a=I(py(0x95))*q;r.x0=-0x10000;
   if(!r.a)r.a=I(py(0x99))*q;
   if(!r.a){
    r.a=wrap((I(px(0x9a))-1)*q);if(r.a<0)r.a=0;
    heldVelocity(r.x0);sx(0x9a,transfer(r.a));return good();
   }
   r.x0=word(bits(heldVelocity())|1u);heldVelocity(r.x0);step(2);
  }
 }

 bool releaseLatchedKeys()noexcept {
  r.n[1]=0xa1;saveEvent(0xe);r.r[2]=at(1,int(r.n[1]));
  put(Space::x,0x46eae,word(r.r[2]));r.b=I(word(r.r[2]))*q;
  r.a=wrap((I(py(0x97))-1)*q);r.r[2]=bits(transfer(r.b));
  if(r.b<=r.a){
   r.y0=transfer(r.a);if(!this->primitive(0x1df))return false;
   r.a=0;r.n[5]=r.n[2];
   do {
    if(!spend())return false;
    r.y1=heldVelocity();if(!(bits(r.y1)&1u))r.a=I(r.y0)*q;
    r.b=I(word(r.r[2]))*q;step(2);
   }while(r.b<I(r.y0)*q);
   r.n[1]=0xa1;
   if(!r.a){
    if(!this->primitive(0x517a6))return false;
    r.a=I(py(0x99))*q;put(Space::x,0x46eb2,transfer(r.a));
   }
  }
  r.r[2]=bits(get(Space::x,0x46eae));loadEvent(0xe);return good();
 }

 bool press()noexcept {
  put(Space::x,1,word(r.r[1]));put(Space::y,1,word(r.r[4]));r.r[1]=bits(px(0x126));
  if(!selectProgram()||!this->admit())return false;
  r.r[4]=bits(get(Space::y,1));r.r[1]=bits(get(Space::x,1));loadEvent();
  r.x0=0;put(Space::x,0x46eb2,r.x0);r.a=I(py(0x99))*q;
  if(r.a&&!releaseLatchedKeys())return false;
  r.n[1]=0xb1;r.x0=0x7f0000;sx(0x115,r.x0);r.r[2]=at(1,int(r.n[1]));
  if(!this->primitive(0x1df))return false;
  r.a=I(py(0x97))*q;r.x0=word(r.r[2]);r.r[2]=bits(transfer(r.a));
  if(r.a>=I(r.x0)*q||!good())return good();
  heldVelocity(r.y0);put(Space::x,r.r[2],r.y1);step(2);sy(0x97,word(r.r[2]));
  r.a=I(px(0x9a))*q;r.n[1]=0xa1;r.b=r.a;r.a=wrap(r.a+q);sx(0x9a,transfer(r.a));
  if(r.b)return addWhileHeld();
  r.a=I(get(Space::x,0x46eb2))*q;
  return r.a?addWhileHeld():startFirst();
 }

 bool addWhileHeld()noexcept {
  r.r[5]=bits(px(0x9d));r.a=I(px(0x95))*q;
  if(r.a!=I(0x51600)*q)return good();
  r.a=I(this->take(5))*q;r.x0=-0x10000;
  return r.a==I(r.x0)*q||r.a>0?good():within(0x51726,[&]{return this->on(true);});
 }

 void readSongPhase()noexcept {
  r.a=I(get(Space::y,0x53eb7))*q;
  r.b=wrap(2*I(r.x1)*r.x0);
  r.a=wrap(I(std::uint64_t(r.a)|bits(get(Space::y,0x53eb8))));
  r.b=this->template right<7>(r.b);r.a=wrap(r.a+r.b);
 }

 bool startFirst()noexcept {
  r.r[5]=bits(px(0x9d));r.a=I(py(0x97))*q;r.r[2]=at(1,int(r.n[1]));r.x0=word(r.r[2]);
  r.a=wrap(r.a-I(r.x0)*q-q);put(Space::x,0x46eae,word(r.r[2]));
  if(r.a){
   r.a=I(get(Space::x,r.r[5]))*q;r.x0=-0x10000;
   if(r.a!=I(r.x0)*q&&r.a<=0&&!within(0x516ee,[&]{return this->release();}))return false;
  }
  if(!this->compact())return false;
  loadEvent();r.a=I(get(Space::y,0x54145))*q;r.x0=get(Space::y,0x55865);
  r.a=I(word(I(std::uint64_t(wrap(r.a-I(r.x0)*q))>>24)))*q;
  r.a=this->template right<10>(r.a);if(r.a<0)r.a=0;
  r.x1=get(Space::y,0x53ec0);r.x0=transfer(r.a);sy(0x9b,r.x0);readSongPhase();
  r.a=this->left(wrap(I(std::uint64_t(r.a)&~(std::uint64_t(1)<<46))));sx(0x9b,transfer(r.a));
  r.a=I(get(Space::x,0x53eba))*q;
  if(r.a>0)return startAtSongPhase();
  r.x0=-0x10000;sx(0x99,r.x0);r.a=wrap((I(px(0x9b))-1)*q);sx(0x9b,transfer(r.a));
  return good();
 }

 bool startAtSongPhase()noexcept {
  r.x1=get(Space::y,0x53ec0);r.x0=py(0x9b);readSongPhase();r.a=this->left(r.a);
  r.x0=0xaaaaa;r.x1=transfer(r.a);r.a=wrap(2*I(r.x1)*r.x0);r.x0=12;
  r.x1=low(r.a);r.a=this->rounded(wrap(2*I(r.x1)*r.x0));r.x0=6;
  r.a=this->template right<1>(r.a);if(r.a==I(r.x0)*q)r.a=wrap(-r.a);
  sy(0x9d,transfer(r.a));r.x0=0;sy(0x96,0);sx(0x98,0);r.x1=0x51608;sy(0x98,r.x1);
  r.a=I(py(0x9d))*q;
  if(r.a>=0){
   r.r[5]=bits(py(0x9e));r.r[2]=bits(px(0x95));put(Space::x,1,word(r.r[1]));put(Space::y,1,word(r.r[4]));
   r.x0=get(Space::x,r.r[5]);put(Space::x,0x46eb0,r.x0);r.a=I(word(r.r[2]))*q;
   if(r.a!=I(0x51600)*q&&(!this->choose(r.r[2])||!this->noteWords()))return false;
   if(!within(0x51760,[&]{return this->on(true);}))return false;
   r.r[1]=bits(get(Space::x,1));r.r[4]=bits(get(Space::y,1));
  }
  r.y1=px(0x9f);return this->compile();
 }
};
} // namespace detail

template<class Read,class Calls,class Writes=Journal>
Result process(Entry entry,Registers& registers,const Read& read,Writes& writes,Calls& calls,
               const ReturnStack& stack,unsigned loopAddress,unsigned maximumVisits=4096)noexcept {
 if((entry!=Entry::on516A4&&entry!=Entry::off51768)||!stack.valid()||!stack.size||loopAddress>0xffffffu)
  return {Status::invalidInput,unsigned(entry)};
 auto next=registers;
 auto pending=writes;
 auto nextCalls=calls;
 detail::Keys<Read,Writes,Calls> keys(next,read,pending,nextCalls,stack,loopAddress,maximumVisits);
 if(!keys.valid()||!keys.run(entry))return {keys.outcome(),keys.rejected?keys.rejected:unsigned(entry)};
 registers=next;
 writes=pending;
 calls=nextCalls;
 return {};
}
} // namespace virion::ti2::canonical_arpeggiator_keys

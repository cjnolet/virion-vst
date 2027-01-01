#pragma once
#include <virion/ti2_canonical_arpeggiator.hpp>
namespace virion::ti2::canonical_arpeggiator_input {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_arpeggiator::Status;using Result=canonical_arpeggiator::Result;
enum class Entry:unsigned {on516A4=0x516a4,pressed516AE=0x516ae,released51772=0x51772,hold5179C=0x5179c,clearLatched517A6=0x517a6,clearHeld517BC=0x517bc};
namespace detail {
struct Reject {template<class Read,class Writes>Status operator()(unsigned,Registers&,const Read&,Writes&)noexcept{return Status::unsupportedCall;}};
template<class Read,class Writes>struct Machine:canonical_arpeggiator::detail::Machine<Read,Writes,Reject> {
 using Base=canonical_arpeggiator::detail::Machine<Read,Writes,Reject>;using Base::r;using Base::io;using Base::q;using Base::result;using Base::issue;using Base::good;using Base::get;using Base::put;using Base::at;using Base::step;using Base::px;using Base::py;using Base::sx;using Base::sy;using Base::word;using Base::bits;using Base::wrap;using Base::left;using Base::low;using Base::transfer;using Base::spend;using Base::primitive;using Base::within;
 Machine(Registers&r,const Read&read,Writes&w,Reject&calls,unsigned budget)noexcept:Base{r,{read,w},calls,budget}{}
 static I half(I a)noexcept{return canonical_clock::detail::half(a);}static I high(I a)noexcept{return canonical_clock::detail::high(a);}
 void save(unsigned at)noexcept{put(Space::x,at,r.y1);put(Space::y,at,r.y0);}void restore(unsigned at)noexcept{r.y1=get(Space::x,at);r.y0=get(Space::y,at);}
 bool select()noexcept{const auto s=canonical_program_context::process(canonical_program_context::Entry::select113,r,io.original,io.writes);using S=canonical_program_context::Status;if(s!=S::applied)issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return good();}
 bool note(canonical_note_on::Entry entry)noexcept {
  canonical_receiver_services::detail::VoiceCalls<Read> sources{{&io.original,0}};canonical_note_on::Statistics onset;if(!spend())return false;
  const auto applied=canonical_note_on::process(entry,r,io.original,io.writes,sources,onset,this->stackKnown?&this->actualStack:nullptr,this->actualLoopAddress,this->remaining);using S=canonical_note_on::Status;
  if(!applied){issue=applied.status==S::missingWord?Status::missingWord:applied.status==S::capacity?Status::capacity:applied.status==S::invalidAddress?Status::invalidAddress:applied.status==S::unsupportedAddressing?Status::unsupportedAddressing:applied.status==S::missingContext?Status::missingContext:applied.status==S::invalidInput?Status::invalidInput:Status::unsupportedCall;return false;}
  if(!onset.returned||onset.continuation){issue=Status::invalidInput;return false;}++result.noteOns;result.onset.entry=onset.entry;result.onset.entryStack=onset.entryStack;result.onset.entryStackKnown=onset.entryStackKnown;result.onset.entryLoopAddress=onset.entryLoopAddress;result.onset.allocations+=onset.allocations;result.onset.initialized+=onset.initialized;result.onset.queued+=onset.queued;result.onset.skippedAllocations+=onset.skippedAllocations;return good();
 }
 bool onsetPrefix()noexcept {r.a=I(py(0x118))*q;r.x0=0x50000;return note(!r.a||r.a==I(r.x0)*q?canonical_note_on::Entry::on53379:canonical_note_on::Entry::retained5347D);}
 bool clearLatched()noexcept {
  r.y1=-0x10000;r.r[2]=at(1,int(r.n[1]));if(!primitive(0x1df))return false;r.y0=py(0x97);r.b=I(word(r.r[2]))*q;if(r.b>=I(r.y0)*q)return good();
  do {if(!spend())return false;r.x0=get(Space::y,at(2,int(r.n[2])));if(bits(r.x0)&1u){r.a=wrap(I(px(0x9a))*q-q);if(r.a<0)r.a=0;put(Space::y,at(2,int(r.n[2])),r.y1);sx(0x9a,transfer(r.a));}r.b=I(word(r.r[2]))*q;const bool next=r.b<I(r.y0)*q;step(2);if(!next)return good();}while(good());return false;
 }
 bool hold()noexcept {r.b=I(px(0x95))*q;if(r.b==I(0x51607)*q)return primitive(0x535af);sy(0x95,transfer(r.a));r.n[1]=0xa1;return r.a?good():clearLatched();}
 bool clearHeld()noexcept {
  r.n[1]=0xa1;save(0xe);r.r[2]=at(1,int(r.n[1]));put(Space::x,0x46eae,word(r.r[2]));r.b=I(word(r.r[2]))*q;r.a=wrap(I(py(0x97))*q-q);r.r[2]=bits(transfer(r.b));
  if(r.b<=r.a){r.y0=transfer(r.a);if(!primitive(0x1df))return false;r.a=0;r.n[5]=r.n[2];do{if(!spend())return false;r.y1=get(Space::y,at(2,int(r.n[2])));if(!(bits(r.y1)&1u))r.a=I(r.y0)*q;r.b=I(word(r.r[2]))*q;const bool next=r.b<I(r.y0)*q;step(2);if(!next)break;}while(good());r.n[1]=0xa1;if(!r.a){if(!within(0x517d5,[&](){return clearLatched();}))return false;r.a=I(py(0x99))*q;put(Space::x,0x46eb2,transfer(r.a));}}
  r.r[2]=bits(get(Space::x,0x46eae));restore(0xe);return good();
 }
 bool released()noexcept {
  r.n[1]=0xa1;r.r[2]=at(1,int(r.n[1]));if(!primitive(0x1df))return false;
  for(;;){if(!spend())return false;r.x0=py(0x97);r.b=I(word(r.r[2]))*q;if(r.b>=I(r.x0)*q)return good();
   for(;;){if(!spend())return false;r.a=I(get(Space::x,r.r[2]))*q;r.b=I(word(r.r[2]))*q;if(r.a==I(r.y1)*q)break;const bool next=r.b<I(r.x0)*q;step(2);if(!next)return good();}
   r.b=I(get(Space::y,at(2,int(r.n[2]))))*q;step(2);if(r.b<0)continue;step(2,-1);r.a=I(py(0x95))*q;r.x0=-0x10000;
   if(!r.a){r.a=I(py(0x99))*q;if(!r.a){r.a=wrap(I(px(0x9a))*q-q);if(r.a<0)r.a=0;put(Space::y,at(2,int(r.n[2])),r.x0);sx(0x9a,transfer(r.a));return good();}}
   r.x0=get(Space::y,at(2,int(r.n[2])));r.x0=word(bits(r.x0)|1u);put(Space::y,at(2,int(r.n[2])),r.x0);step(2);
  }
 }
 bool pressed()noexcept {
  put(Space::x,1,word(r.r[1]));put(Space::y,1,word(r.r[4]));r.r[1]=bits(px(0x126));if(!select()||!this->admit())return false;r.r[4]=bits(get(Space::y,1));r.r[1]=bits(get(Space::x,1));restore(3);r.x0=0;put(Space::x,0x46eb2,r.x0);r.a=I(py(0x99))*q;if(r.a&&!within(0x516bf,[&](){return clearHeld();}))return false;
  r.n[1]=0xb1;r.x0=0x7f0000;sx(0x115,r.x0);r.r[2]=at(1,int(r.n[1]));if(!primitive(0x1df))return false;r.a=I(py(0x97))*q;r.x0=word(r.r[2]);r.r[2]=bits(transfer(r.a));if(r.a>=I(r.x0)*q)return good();put(Space::y,at(2,int(r.n[2])),r.y0);put(Space::x,r.r[2],r.y1);step(2);sy(0x97,word(r.r[2]));
  r.a=I(px(0x9a))*q;r.n[1]=0xa1;r.b=r.a;r.a=wrap(r.a+q);const bool hadKeys=r.b!=0;sx(0x9a,transfer(r.a));
  bool continuation=hadKeys;if(!continuation){r.a=I(get(Space::x,0x46eb2))*q;continuation=r.a!=0;}
  if(continuation){r.r[5]=bits(px(0x9d));r.a=I(px(0x95))*q;if(r.a!=I(0x51600)*q)return good();r.a=I(get(Space::x,r.r[5]))*q;step(5);r.x0=-0x10000;if(r.a==I(r.x0)*q)return good();return r.a<=0?within(0x51726,[&](){return this->on(true);}):good();}
  r.r[5]=bits(px(0x9d));r.a=I(py(0x97))*q;r.r[2]=at(1,int(r.n[1]));r.x0=word(r.r[2]);r.a=wrap(r.a-I(r.x0)*q);put(Space::x,0x46eae,word(r.r[2]));r.a=wrap(r.a-q);
  if(r.a){r.a=I(get(Space::x,r.r[5]))*q;r.x0=-0x10000;if(r.a!=I(r.x0)*q&&r.a<=0&&!within(0x516ee,[&](){return this->release();}))return false;}
  if(!this->compact())return false;restore(3);r.a=wrap(I(get(Space::y,0x54145))*q-I(get(Space::y,0x55865))*q);r.a=dsp_lab::runtime::detail::floorShiftI64<10>(I(high(r.a))*q);if(r.a<0)r.a=0;r.x1=get(Space::y,0x53ec0);r.x0=transfer(r.a);sy(0x9b,transfer(r.a));r.a=I(get(Space::y,0x53eb7))*q;r.b=dsp_lab::runtime::detail::floorShiftI64<7>(wrap(2*I(r.x1)*r.x0));r.a=wrap(I((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(get(Space::y,0x53eb8))));r.a=wrap(r.a+r.b);r.a=left(I(std::uint64_t(r.a)&~(std::uint64_t(1)<<46)),1);sx(0x9b,transfer(r.a));
  r.a=I(get(Space::x,0x53eba))*q;if(r.a<=0){r.x0=-0x10000;sx(0x99,r.x0);r.a=wrap(I(px(0x9b))*q-q);sx(0x9b,transfer(r.a));return good();}
  r.x1=get(Space::y,0x53ec0);r.x0=py(0x9b);r.a=I(get(Space::y,0x53eb7))*q;r.b=dsp_lab::runtime::detail::floorShiftI64<7>(wrap(2*I(r.x1)*r.x0));r.a=wrap(I((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(get(Space::y,0x53eb8))));r.a=left(wrap(r.a+r.b),1);r.x0=0xaaaaa;r.x1=transfer(r.a);r.a=wrap(2*I(r.x1)*r.x0);r.x0=12;r.x1=low(r.a);r.a=half(Base::rounded(wrap(2*I(r.x1)*r.x0)));r.x0=6;if(r.a==I(r.x0)*q)r.a=wrap(-r.a);sy(0x9d,transfer(r.a));r.x0=0;sy(0x96,r.x0);sx(0x98,r.x0);r.x1=0x51608;sy(0x98,r.x1);r.a=I(py(0x9d))*q;
  if(r.a>=0){r.r[5]=bits(py(0x9e));r.r[2]=bits(px(0x95));put(Space::x,1,word(r.r[1]));put(Space::y,1,word(r.r[4]));r.x0=get(Space::x,r.r[5]);put(Space::x,0x46eb0,r.x0);r.a=I(word(r.r[2]))*q;if(r.a!=I(0x51600)*q&&(!this->choose(r.r[2])||!this->noteWords()))return false;if(!within(0x51760,[&](){return this->on(true);}))return false;r.r[1]=bits(get(Space::x,1));r.r[4]=bits(get(Space::y,1));}
  r.y1=px(0x9f);return this->compile();
 }
 bool run(Entry entry)noexcept{switch(entry){case Entry::pressed516AE:return pressed();case Entry::on516A4:save(3);r.b=I(px(0x95))*q;if(r.b!=I(0x51607)*q)return pressed();if(!within(0x516ab,[&](){return pressed();}))return false;restore(3);return onsetPrefix();case Entry::released51772:return released();case Entry::hold5179C:return hold();case Entry::clearLatched517A6:return clearLatched();case Entry::clearHeld517BC:return clearHeld();}issue=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes,Result&result,unsigned maximumVisits=4096,const ReturnStack*stack=nullptr,std::optional<unsigned>loopAddress=std::nullopt)noexcept {if((stack&&!stack->valid())||(loopAddress&&*loopAddress>0xffffffu))return Status::invalidInput;auto next=registers;auto pending=writes;detail::Reject calls;detail::Machine<Read,Writes> machine{next,read,pending,calls,maximumVisits};if(stack){machine.actualStack=*stack;machine.stackKnown=true;}machine.actualLoopAddress=loopAddress;if(!machine.valid()||!machine.run(entry))return machine.outcome();registers=next;writes=pending;result=machine.result;return Status::applied;}
}

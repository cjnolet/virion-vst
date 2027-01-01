#pragma once
#include <virion/ti2_canonical_note_release.hpp>
#include <virion/ti2_canonical_note_preparation.hpp>
namespace virion::ti2::canonical_program_note {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_note_release::Status;
enum class Entry:unsigned {on547DA=0x547da,body547E5=0x547e5,off5483D=0x5483d,body5483F=0x5483f};
struct Result {unsigned created=0,retargeted=0,released=0,retained=0,restored=0,removed=0;bool queued=false;};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_note_release::detail::Machine<Read,Writes> {
 using Base=canonical_note_release::detail::Machine<Read,Writes>;using Base::r;using Base::io;using Base::issue;using Base::good;using Base::x;using Base::y;using Base::put;using Base::sy;using Base::px;using Base::at;using Base::step;using Base::q;using Base::wrap;using Base::word;using Base::bits;using Base::transfer;
 Result output{};unsigned remaining;
 Machine(Registers&r,const Read&read,Writes&w,unsigned budget)noexcept:Base{r,{read,w},Status::applied,{},budget},remaining(budget){}
 bool spend()noexcept {if(!good())return false;if(!remaining){issue=Status::budgetExceeded;return false;}--remaining;return true;}
 template<class S>bool accept(S s)noexcept {if(s==S::applied)return good();issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return false;}
 bool retirement(canonical_retirement::Entry e)noexcept{return good()&&accept(canonical_retirement::process(e,r,io.original,io.writes));}
 bool create()noexcept {canonical_note_preparation::Result out;if(!good()||!accept(canonical_note_preparation::process(canonical_note_preparation::Entry::create54484,r,io.original,io.writes,out)))return false;++output.created;return true;}
 bool allocate()noexcept{return good()&&accept(canonical_allocation::process(canonical_allocation::Entry::low53B0F,r,io.original,io.writes));}
 bool release()noexcept{return good()&&accept(canonical_release::process(canonical_release::Entry::free53BDC,r,io.original,io.writes));}
 bool bodyOn()noexcept {
  put(0x547d8,r.y1);put(0x547d9,r.y0);r.a=I(x(0x55c5d))*q;
  if(r.a){r.a=I(px(6))*q;if(r.a){
   r.x0=px(0xb);put(0x1f79,r.x0);if(!retirement(canonical_retirement::Entry::load54416))return false;
   r.a=I(x(0x1f7e))*q;r.x0=0x30000;
   if(r.a>I(r.x0)*q){r.y0=3;if(!allocate())return false;r.r[2]=bits(r.y1);r.x0=px(0x1b);put(at(1,0x1b),word(r.r[2]));r.y1=x(0x1f80);r.y0=x(0x1f81);put(at(2),r.x0);put(at(2,1),r.y1);put(at(2,2),r.y0);++output.retained;}
   else{r.a=wrap(I(px(0x39))*q+q);put(at(1,0x39),transfer(r.b));}
   r.x0=y(0x16);put(at(1,4),r.x0);r.y1=x(0x547d8);r.y0=x(0x547d9);r.x1=0x40000;
   do {if(!spend())return false;put(0x1f80,r.y1);put(0x1f81,r.y0);put(0x1f7e,r.x1);r.a=wrap(I(x(0x1f83))*q+q);put(0x1f83,transfer(r.a));if(!retirement(canonical_retirement::Entry::save54426)||!retirement(canonical_retirement::Entry::load54416))return false;++output.retargeted;}while(r.a);return good();
  }}
  r.b=I(px(0x39))*q;r.a=I(px(4))*q;r.x0=y(0x16);if(!r.a)r.b=wrap(r.b+I(r.x0)*q);r.a=dsp_lab::runtime::detail::floorShiftI64<16>(I(x(0x55c5c))*q);put(at(1,0x39),transfer(r.b));put(0x547d7,transfer(r.a));
  do {if(!spend()||!create())return false;r.b=wrap(I(x(0x547d7))*q-q);put(0x547d7,transfer(r.b));}while(r.b>=0);return good();
 }
 bool queueOn()noexcept {
  r.x0=-0x10000;put(0x53c5f,r.x0);r.r[0]=bits(x(0x53c55));r.n[0]=0x20;put(0x547d8,r.y1);put(0x547d9,r.y0);r.x0=0x123456;sy(r.r[0],r.x0);step(0,int(r.n[0]));r.x0=x(0x54136);sy(r.r[0],r.x0);step(0,int(r.n[0]));sy(r.r[0],r.y1);step(0,int(r.n[0]));sy(r.r[0],r.y0);step(0,int(r.n[0]));r.x1=x(0x54145);sy(r.r[0],r.x1);step(0,int(r.n[0]));
  if(!good())return false;const auto s=canonical_frame_service::process(0x53dab,r,io.original,io.writes);using S=canonical_clock::Status;if(s!=S::applied){issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return false;}
  if(!accept(canonical_activation::process(canonical_activation::Entry::admit5419E,r,io.original,io.writes)))return false;r.y1=x(0x547d8);r.y0=x(0x547d9);output.queued=true;return good();
 }
 bool on()noexcept {
  put(0x54137,word(r.r[1]));r.x0=x(0x55868);put(0x54145,r.x0);r.a=I(px(0x37))*q;if(r.a||!good())return good();r.r[5]=0x547e5;r.a=I(x(0x54136))*q;r.x1=y(0x16);r.a=wrap(I((std::uint64_t(r.a)&0xff000000ffffffULL)|(std::uint64_t(bits(canonical_clock::detail::high(r.a))&bits(r.x1))<<24)));r.b=I(x(0x48293))*q;if(r.b)r.a=wrap(r.a-I(r.x1)*q);if(r.a||!good())return good();r.a=I(px(0x38))*q;if(r.a)return bodyOn();r.a=I(x(0x548d4))*q;r.x0=0x280000;const bool low=r.a<=I(r.x0)*q;r.x0=x(0x53c58);if(low||r.a<=I(r.x0)*q)return bodyOn();r.a=I(x(0x53c60))*q;if(r.a)return bodyOn();r.a=I(x(0x53c5c))*q;r.x1=x(0x54132);if(r.a==I(r.x1)*q)return queueOn();if(r.a)return bodyOn();r.a=I(px(6))*q;if(!r.a)return bodyOn();put(0x53c5c,r.x1);return queueOn();
 }
 bool freeNode()noexcept {r.y1=word(r.r[2]);r.y0=3;return release();}
 bool bodyOff()noexcept {
  r.r[0]=0x1f77;r.x0=px(0xb);put(0x1f79,r.x0);r.a=I(x(0x55c5d))*q;
  bool atCandidate=false;
  if(r.a){
   r.a=I(px(0x1b))*q;r.r[0]=bits(x(at(0,2)));r.r[2]=bits(transfer(r.a));
   if(r.a){r.a=I(x(at(0,9)))*q;r.r[4]=at(1,0x1b);
    if(r.a==I(r.y1)*q){r.y1=x(at(2,1));r.y0=x(at(2,2));do{if(!spend())return false;put(at(0,9),r.y1);put(at(0,0xa),r.y0);r.r[0]=bits(x(at(0,2)));r.a=I(word(r.r[0]))*q;++output.restored;}while(r.a);r.x0=x(at(2));put(at(1,0x1b),r.x0);return freeNode();}
    for(;;){if(!spend())return false;r.a=I(x(at(2,1)))*q;if(r.a==I(r.y1)*q){r.x0=x(at(2));put(at(4),r.x0);++output.removed;return freeNode();}r.b=I(x(at(2)))*q;r.r[4]=r.r[2];r.r[2]=bits(transfer(r.b));if(!r.b)break;}
   }atCandidate=true;
  }
  for(;;){
   if(!spend())return false;
   if(!atCandidate){r.a=I(x(at(0,2)))*q;r.r[0]=bits(transfer(r.a));if(!r.a)return good();}atCandidate=false;
   r.a=I(x(at(0,9)))*q;r.x0=0x40000;if(r.a!=I(r.y1)*q)continue;r.a=I(x(at(0,7)))*q;if(r.a<I(r.x0)*q)continue;
   r.a=I(x(0x55c62))*q;r.x0=0x30000;const I mode=r.a;r.a=I(0x20000)*q;if(mode>0)r.a=I(r.x0)*q;r.x0=0;r.x1=transfer(r.a);
   if(!mode){r.a=wrap(I(px(4))*q-q);if(r.a<0)r.a=0;r.x0=y(0x16);put(at(1,4),transfer(r.a));}
   do {if(!spend())return false;r.b=wrap(I(x(at(0,0xd)))*q+I(r.x0)*q);put(at(0,0xb),r.y0);put(at(0,7),r.x1);put(at(0,0xd),transfer(r.b));++output.released;r.a=I(x(at(0,2)))*q;r.r[0]=bits(transfer(r.a));if(!r.a)return good();r.a=I(x(at(0,9)))*q;}while(r.a==I(r.y1)*q);atCandidate=false;
   // Original 5486A fallthrough returns on the first nonmatching follower.
   return good();
  }
 }
 bool off()noexcept {r.r[5]=0x5483f;r.a=I(x(0x53c60))*q;if(r.a)return bodyOff();r.a=I(x(0x53c5c))*q;r.x1=x(0x54132);const bool queued=r.a==I(r.x1)*q;r.a=I(x(0x53c5d))*q;if(queued){if(!Base::enqueue())return false;output.queued=true;}return r.a==I(r.x1)*q?good():bodyOff();}
 bool run(Entry e)noexcept{switch(e){case Entry::on547DA:return on();case Entry::body547E5:return bodyOn();case Entry::off5483D:return off();case Entry::body5483F:return bodyOff();}issue=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry e,Registers&registers,const Read&read,Writes&writes,Result&result,unsigned budget=4096)noexcept {auto next=registers;auto pending=writes;if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)return Status::invalidInput;detail::Machine<Read,Writes>m{next,read,pending,budget};if(!m.run(e))return m.outcome();registers=next;writes=pending;result=m.output;return Status::applied;}
}

#pragma once
#include <virion/ti2_canonical_clock.hpp>
namespace virion::ti2::canonical_global_reset {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedCall,budgetExceeded};
enum class Entry:unsigned {service52F9D=0x52f9d,activity52FB4=0x52fb4,replay52FCE=0x52fce,output52E06=0x52e06,frontpanel52E95=0x52e95,clear52E17=0x52e17};
struct Result {unsigned resetMessages=0,outputMessages=0;};
namespace detail {
template<class Read,class Writes,class Calls>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes> io;Calls&calls;unsigned remaining;Result result{};Status issue=Status::applied;
 static constexpr I q=0x1000000;
 bool good()const noexcept{return io.status==canonical_clock::Status::applied&&issue==Status::applied;}
 Status outcome()const noexcept {
  using S=canonical_clock::Status;switch(io.status){case S::applied:return issue;case S::missingWord:return Status::missingWord;case S::invalidAddress:return Status::invalidAddress;case S::capacity:return Status::capacity;case S::invalidInput:return Status::invalidInput;default:return Status::unsupportedCall;}
 }
 Word x(unsigned at)noexcept{return io.get(Space::x,at);}
 void put(unsigned at,Word value)noexcept{io.put(Space::x,at,value);}
 static Word transfer(I value)noexcept{return wave_cache::transfer(value);}
 static Word word(unsigned value)noexcept{return canonical_clock::detail::raw(value);}
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 bool call(unsigned entry)noexcept {
  if(!good())return false;const auto read=[&](Space space,unsigned at){return io.read(space,at);};
  const auto status=calls(entry,r,read,io.writes);if(status!=Status::applied)issue=status;
  for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu)issue=Status::invalidInput;
  for(auto v:{r.x0,r.x1,r.y0,r.y1})if(!wave_cache::word(v))issue=Status::invalidInput;
  if(r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))issue=Status::invalidInput;
  return good();
 }
 void step(unsigned index)noexcept {
  if(!good())return;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],1,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!next)io.status=canonical_clock::Status::invalidAddress;else r.r[index]=*next;
 }
 Word take(unsigned index)noexcept{const auto value=x(r.r[index]);step(index);return value;}
 bool clear()noexcept{r.a=0;r.r[2]=0x49a31;for(unsigned i=0;i<48&&good();++i){put(r.r[2],0);step(2);}return good();}
 bool frontpanel()noexcept {
  r.r[0]=0x48384;put(0x483d8,word(r.r[0]));r.x0=0x3f;put(0x483d0,r.x0);
  r.x0=-0x80000;put(0x483da,r.x0);put(0x483e2,r.x0);r.x0=0;
  for(unsigned at:{0x483c1u,0x483d2u,0x483c2u,0x483d3u,0x483dbu,0x483ddu,0x483e3u})put(at,r.x0);
  r.x0=0x600000;put(0x483dc,r.x0);put(0x483de,r.x0);r.x0=0x400000;put(0x483e4,r.x0);
  r.x0=-0x10000;for(unsigned at:{0x483ebu,0x483efu,0x483d4u})put(at,r.x0);
  r.x0=0x52a89;put(0x483f3,r.x0);return clear();
 }
 bool output()noexcept {
  r.b=I(x(0x483d7))*q;if(!good()||!r.b)return good();r.b=-I(0x500000)*q;
  for(unsigned i=0;i<16&&good();++i){put(0xe,transfer(r.b));r.y1=0x7b0000;r.y0=0;if(!call(0x52430))return false;r.b=I(x(0xe))*q;r.x0=0x10000;r.b=canonical_clock::detail::wrap(r.b+I(r.x0)*q);++result.outputMessages;}return good();
 }
 bool replay()noexcept {
  r.x0=0;put(0x4847b,r.x0);
  do {
   r.r[2]=0x484a1;put(0x4847c,word(r.r[2]));
   do {
    if(!remaining){issue=Status::budgetExceeded;return false;}--remaining;
    r.r[2]=bits(x(0x4847c));r.x0=x(0x4847b);r.b=I(take(2))*q;r.b=canonical_clock::detail::wrap(r.b+I(r.x0)*q);r.y1=take(2);r.y0=take(2);put(0x4847c,word(r.r[2]));
    if(!call(0x5231d))return false;++result.resetMessages;r.a=I(x(0x4847c))*q;
   }while(good()&&r.a<I(0x484b3)*q);
   r.a=I(x(0x4847b))*q;r.x0=0x10000;r.a=canonical_clock::detail::wrap(r.a+I(r.x0)*q);r.x0=0x100000;put(0x4847b,transfer(r.a));
  }while(good()&&r.a<I(r.x0)*q);return good();
 }
 bool run(Entry entry)noexcept {
  switch(entry){
  case Entry::clear52E17:return clear();case Entry::frontpanel52E95:return frontpanel();case Entry::output52E06:return output();case Entry::replay52FCE:return replay();
  case Entry::activity52FB4:{r.a=I(x(0x484a0))*q;r.x1=transfer(r.a);const bool timeout=r.a==750*q;if(timeout)r.a=0;put(0x484a0,transfer(r.a));if(!good())return false;if(!timeout){r.x0=-0x10000;put(0x484a0,r.x0);return good();}return call(0x5360a)&&output();}
  case Entry::service52F9D:{r.a=I(x(0x484a0))*q;r.x0=750;r.a=canonical_clock::detail::wrap(r.a+q);if(r.a<0){put(0x484a0,r.x0);return replay()&&call(0x5362b)&&frontpanel();}if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;put(0x484a0,transfer(r.a));r.a=I(x(0x484b3))*q;if(!good()||r.a<0)return good();r.a-=q;if(r.a<0)r.a=0;put(0x484b3,transfer(r.a));return good();}
  }issue=Status::invalidInput;return false;
 }
};
}
// Original reset service, controller replay, output and state-reset entries.
// Calls supplies actual5231D/5362B/5360A/52430 owners in this journal epoch.
template<class Read,class Writes,class Calls>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes,Calls&calls,Result&result,unsigned maximumResetMessages=96)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 for(auto v:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(v))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;auto dependency=calls;detail::Machine<Read,Writes,Calls> machine{next,{read,pending},dependency,maximumResetMessages};if(!machine.run(entry))return machine.outcome();
 registers=next;writes=pending;calls=std::move(dependency);result=machine.result;return Status::applied;
}
}

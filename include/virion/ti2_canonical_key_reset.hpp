#pragma once
#include "ti2_canonical_retirement.hpp"
#include "ti2_canonical_frame_service.hpp"
namespace virion::ti2::canonical_key_reset {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_release::Status;
enum class Entry:unsigned {keys51974=0x51974,clear5332B=0x5332b,allStop5360A=0x5360a,programSteal5361E=0x5361e,all536E1=0x536e1,heads536F1=0x536f1};
namespace detail {
template<class Read,class Writes>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::get;using Base::put;using Base::store;using Base::at;using Base::step;using Base::give;using Base::bits;using Base::word;using Base::transfer;using Base::part;
 Visit(const Read& read,Writes& output,Registers& registers)noexcept:Base{read,output,registers}{}
 bool keys()noexcept{r.a=I(word(r.r[1]))*q+0xa1*q;r.b=0;put(at(1,0x97),transfer(r.a));store(Space::y,at(4,0x97),transfer(r.a));put(at(1,0x9a),0);return status==Status::applied;}
 bool heads()noexcept{r.a=I(word(r.r[1]))*q+0x11c*q;put(at(1,0x11b),transfer(r.a));store(Space::y,at(4,0x11b),transfer(r.a));return keys();}
 bool all()noexcept{
  r.r[1]=0;
  for(unsigned visits=0;visits<1024&&status==Status::applied;++visits){
   const auto result=canonical_frame_service::process(0x102,r,original,writes);if(result!=canonical_clock::Status::applied){status=result==canonical_clock::Status::missingWord?Status::missingWord:result==canonical_clock::Status::capacity?Status::capacity:result==canonical_clock::Status::invalidAddress?Status::invalidAddress:Status::invalidInput;return false;}
   put(0x55fdb,word(r.r[1]));if(!r.a)return status==Status::applied;r.a=I(x(at(1,2)))*q;if(r.a<0x100000*q)continue;
   if(!part(canonical_part_context::Entry::part257)||!heads())return false;r.r[1]=bits(x(0x55fdb));
  }
  if(status==Status::applied)status=Status::invalidChain;return false;
 }
 bool clear()noexcept{r.a=0;r.r[0]=0x49b3e;for(unsigned i=0;i<12&&status==Status::applied;++i)give(0,0);r.a=0;r.r[0]=0x49b50;for(unsigned i=0;i<12&&status==Status::applied;++i)give(0,0);put(0x485a6,0);return status==Status::applied;}
 bool allStop()noexcept{
  r.r[0]=0x50;r.n[0]=0x32;r.x0=-0x10000;r.x1=x(0x49236);if(status!=Status::applied)return false;if(r.x1<1||r.x1>55){status=Status::invalidInput;return false;}
  for(unsigned i=0;i<unsigned(r.x1)&&status==Status::applied;++i){r.b=I(get(Space::y,at(0,0x2c)))*q;if(r.b!=0x50000*q){if(r.b>I(r.x0)*q)r.b=I(r.x0)*q;store(Space::y,at(0,0x2c),transfer(r.b));}step(0,int(r.n[0]));}
  return all()&&clear();
 }
 bool programSteal()noexcept{
  store(Space::y,0xf,word(r.m[6]));r.m[6]=r.m[0];put(1,word(r.r[1]));store(Space::y,1,word(r.r[4]));if(!part(canonical_part_context::Entry::select24C))return false;
  const auto result=canonical_retirement::process(canonical_retirement::Entry::stealProgram54522,r,original,writes);if(result!=Status::applied){status=result;return false;}r.r[1]=bits(x(1));r.r[4]=bits(get(Space::y,1));r.m[6]=bits(get(Space::y,0xf));return status==Status::applied;
 }
 bool run(Entry entry)noexcept{
  switch(entry){case Entry::keys51974:return keys();case Entry::heads536F1:return heads();case Entry::all536E1:return all();case Entry::clear5332B:return clear();case Entry::allStop5360A:return allStop();case Entry::programSteal5361E:return programSteal();}status=Status::invalidInput;return false;
 }
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept{
 auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next};if(!visit.valid()||!visit.run(entry))return visit.status;registers=next;writes=pending;return Status::applied;
}
}

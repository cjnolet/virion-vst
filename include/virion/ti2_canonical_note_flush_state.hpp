#pragma once
#include "ti2_canonical_retirement.hpp"
#include <type_traits>
namespace virion::ti2::canonical_note_flush_state {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using ReturnStack=canonical_registers::ReturnStack;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedCall};
struct RejectCalls{template<class Read,class Writes>bool operator()(unsigned,Registers&,const Read&,Writes&)const noexcept{return false;}};
namespace detail {
template<class Read,class Writes,class Calls>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::get;using Base::put;using Base::store;using Base::step;using Base::take;using Base::give;using Base::bits;using Base::word;using Base::transfer;using Base::part;const Calls& calls;bool unsupported=false;const ReturnStack* entryStack=nullptr;std::optional<unsigned> previousLoopAddress;
 Visit(const Read& read,Writes& output,Registers& registers,const Calls& actualCalls,const ReturnStack* actualEntryStack,std::optional<unsigned> actualPreviousLoopAddress)noexcept:Base{read,output,registers},calls(actualCalls),entryStack(actualEntryStack),previousLoopAddress(actualPreviousLoopAddress){}
 bool callback()noexcept{
  if(entryStack&&entryStack->size>60){status=canonical_release::Status::invalidInput;return false;}
  if constexpr(std::is_invocable_r_v<bool,const Calls&,unsigned,Registers&,const Read&,Writes&,const ReturnStack*>){
   ReturnStack reached;const ReturnStack* supplied=nullptr;
   if(entryStack&&previousLoopAddress){reached.size=entryStack->size+3;reached.top[0]=0x51ac0;reached.top[1]=0x51ab0;reached.top[2]=*previousLoopAddress;for(unsigned i=0;i<entryStack->size;++i)reached.top[i+3]=entryStack->top[i];supplied=&reached;}
   if(!calls(0xcb4,r,original,writes,supplied)){unsupported=true;return false;}
  }else if(!calls(0xcb4,r,original,writes)){unsupported=true;return false;}
  return true;
 }
 bool run()noexcept{
  if(entryStack&&entryStack->size>61){status=canonical_release::Status::invalidInput;return false;}

  r.r[5]=0x49951;r.n[5]=2;put(0,word(r.r[1]));put(3,r.y1);store(Space::y,3,r.y0);
  for(unsigned i=0;i<16&&status==canonical_release::Status::applied;++i){
   r.a=I(x(r.r[5]))*q;step(5,int(r.n[5]));r.x0=take(5);
   if(r.a){r.a=I(x(0))*q;if(r.a==I(r.x0)*q){
    if(!part(canonical_part_context::Entry::part1D6))return false;r.r[2]=bits(x(r.r[5]));step(5,int(r.n[5]));r.y0=x(r.r[5]);step(5,-1);r.b=0;put(r.r[5],r.y0);step(5,-int(r.n[5]));step(5,-int(r.n[5]));r.a=I(r.y0)*q;give(5,0);store(Space::y,0x481a2,word(r.r[5]));
    if(status!=canonical_release::Status::applied)return false;if(!callback())return false;r.r[5]=bits(get(Space::y,0x481a2));r.n[5]=2;step(5,int(r.n[5]));
   }}
   step(5,int(r.n[5]));step(5,int(r.n[5]));
  }
  r.r[1]=bits(x(0));r.y1=x(3);r.y0=get(Space::y,3);return part(canonical_part_context::Entry::part1D6);
 }
};
inline Status convert(canonical_release::Status status)noexcept{
 switch(status){case canonical_release::Status::applied:return Status::applied;case canonical_release::Status::missingWord:return Status::missingWord;case canonical_release::Status::invalidAddress:return Status::invalidAddress;case canonical_release::Status::unsupportedAddressing:return Status::unsupportedAddressing;case canonical_release::Status::capacity:return Status::capacity;default:return Status::invalidInput;}
}
}
// Calls executes the actual synchronous CB4 with full current State. A missing
// callback fails transactionally; no callback-owned registers are inferred.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualEntryStack=nullptr,std::optional<unsigned> actualPreviousLoopAddress=std::nullopt)noexcept{
 if((actualEntryStack&&!actualEntryStack->valid())||(actualPreviousLoopAddress&&*actualPreviousLoopAddress>0xffffffu))return Status::invalidInput;auto next=registers;auto pending=writes;detail::Visit<Read,Writes,Calls> visit{read,pending,next,calls,actualEntryStack,actualPreviousLoopAddress};if(!visit.valid()||!visit.run())return visit.unsupported?Status::unsupportedCall:detail::convert(visit.status);registers=next;writes=pending;return Status::applied;
}
}

#pragma once
#include "ti2_canonical_program_lifecycle.hpp"

namespace virion::ti2::canonical_character_control {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;
using Status=canonical_program_lifecycle::Status;using Result=canonical_program_lifecycle::Result;using ReturnStack=canonical_program_lifecycle::ReturnStack;using RejectCalls=canonical_program_lifecycle::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x56e3c||entry==0x57cc3||entry==0x57cce||entry==0x57cd3||entry==0x541f6||entry==0x124;}
namespace detail {
template<class Read,class Writes,class Calls>struct Visit:canonical_program_lifecycle::detail::Visit<Read,Writes,Calls> {
 using Base=canonical_program_lifecycle::detail::Visit<Read,Writes,Calls>;using Base::r;using Base::q;using Base::status;using Base::x;using Base::get;using Base::at;using Base::put;using Base::bits;using Base::word;using Base::transfer;using Base::part;
 Visit(const Read& read,Writes& writes,Registers& r,const Calls& calls,const ReturnStack* stack)noexcept:Base{read,writes,r,calls,stack}{}
 void offset()noexcept {
  r.x0=x(0x54132);r.a=I(x(0x54133))*q;const bool loaded=r.a==I(r.x0)*q;r.r[5]=0;r.r[2]=bits(x(at(1,0x27)));if(loaded)r.r[2]=r.r[5];
 }
 bool rebuild()noexcept {
  r.a=I(x(0x54148))*q;r.x0=x(at(1,2));const bool same=r.a==I(r.x0)*q;put(0x54137,word(r.r[1]));
  return same?status==canonical_release::Status::applied:Base::stop();
 }
 // Shared literal24C/124/store/21E/541F6 receiver shape. The composing
 // owner supplies its authenticated parameter offset and actual return PC.
 bool receiveAndRebuild(unsigned parameterOffset,unsigned actualBulkReturnPC)noexcept {
  if(parameterOffset>0xbffffu||actualBulkReturnPC>0xffffffu){status=canonical_release::Status::invalidInput;return false;}
  if(!part(canonical_part_context::Entry::select24C))return false;offset();put(at(2,int(parameterOffset)),r.y0);
  r.b=I(get(Space::y,0x481a6))*q;if(r.b){r.b=I(word(actualBulkReturnPC))*q;return status==canonical_release::Status::applied;}
  r.a=I(word(r.r[1]))*q;return r.a?rebuild():status==canonical_release::Status::applied;
 }
 bool run(unsigned entry)noexcept {
  if(entry==0x124){offset();return status==canonical_release::Status::applied;}
  if(entry==0x541f6)return rebuild();
  if(entry==0x57cc3||entry==0x56e3c)return receiveAndRebuild(entry==0x57cc3?0x566a6:0x566a9,entry==0x57cc3?0x57cc9:0x56e42);
  if(!part(canonical_part_context::Entry::select24C))return false;offset();put(at(2,int(entry==0x57cce?0x566a7:0x566a8)),r.y0);return status==canonical_release::Status::applied;
 }
};
}
// Actual return-stack input is required only if the reached rebuild performs
// the higher Single part snapshot. No returned scratch or stack is inferred.
template<class Read,class Writes=Journal,class Calls=RejectCalls>
Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept {
 if(!supports(entry)||(actualStack&&!actualStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return {Status::invalidInput,entry};
 auto next=registers;auto pending=writes;detail::Visit<Read,Writes,Calls> visit{read,pending,next,calls,actualStack};visit.actualLoopAddress=actualLoopAddress;
 if(!visit.valid()||!visit.run(entry))return {visit.missingStack?Status::missingStack:visit.missingEntry?Status::unsupportedCall:canonical_program_lifecycle::detail::convert(visit.status),visit.missingEntry};
 registers=next;writes=pending;return {};
}
} // namespace virion::ti2::canonical_character_control

#pragma once
#include "ti2_canonical_character_control.hpp"
namespace virion::ti2::canonical_mode_controls {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_program_lifecycle::Status;using Result=canonical_program_lifecycle::Result;using ReturnStack=canonical_program_lifecycle::ReturnStack;using RejectCalls=canonical_program_lifecycle::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x576ec||entry==0x56634||entry==0x56648;}
namespace detail {
template<class Read,class Writes,class Calls>struct Visit:canonical_character_control::detail::Visit<Read,Writes,Calls>{
 using Base=canonical_character_control::detail::Visit<Read,Writes,Calls>;using Base::r;using Base::q;using Base::status;using Base::get;using Base::x;using Base::put;using Base::at;using Base::part;using Base::word;using Base::stack;
 Visit(const Read& read,Writes& writes,Registers& r,const Calls& calls,const ReturnStack* stack)noexcept:Base{read,writes,r,calls,stack}{}
 bool good()const noexcept{return status==canonical_release::Status::applied;}
 bool run(unsigned entry)noexcept {
  if(entry==0x576ec)return Base::receiveAndRebuild(0x56698,0x576f2);
  if(!part(canonical_part_context::Entry::select24C))return false;Base::offset();put(at(2,entry==0x56634?0x56684:0x56689),r.y0);r.a=I(word(r.r[1]))*q;put(0x482bc,r.y0);if(!r.a)return good();r.b=I(get(Space::y,0x481a6))*q;
  if(!r.b){ReturnStack nested;const auto* saved=stack;if(stack){if(stack->size+1>63){status=canonical_release::Status::invalidInput;return false;}nested.size=stack->size+1;nested.top[0]=entry==0x56634?0x56642:0x56656;for(unsigned i=0;i<stack->size;++i)nested.top[i+1]=stack->top[i];stack=&nested;}const bool done=Base::rebuild();stack=saved;if(!done)return false;}
  if(!part(canonical_part_context::Entry::part257))return false;r.y0=x(0x482bc);if(entry==0x56634)put(at(1,0x127),r.y0);else Base::store(Space::y,at(4,0x127),r.y0);return good();
 }
};
}
// Actual raw275/286/291 full-State receivers. The caller supplies current RAM,
// ordinary arithmetic/convergent rounding and optional actual top-first SSH at
// this receiver entry. Higher Single snapshots reject with missingStack when
// reached without it. Internal rebuilding appends only actual56642/56656.
// No allocation, successful missing callbacks, inferred scratch or event time.
// Registers/journal publish atomically; backing memory remains caller-owned.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualReceiverStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept {
 if(!supports(entry)||(actualReceiverStack&&!actualReceiverStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return {Status::invalidInput,entry};auto next=registers;auto pending=writes;detail::Visit<Read,Writes,Calls> visit{read,pending,next,calls,actualReceiverStack};visit.actualLoopAddress=actualLoopAddress;if(!visit.valid()||!visit.run(entry))return {visit.missingStack?Status::missingStack:visit.missingEntry?Status::unsupportedCall:canonical_program_lifecycle::detail::convert(visit.status),visit.missingEntry};registers=next;writes=pending;return {};
}
}

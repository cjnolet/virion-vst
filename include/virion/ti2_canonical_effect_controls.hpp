#pragma once
#include "ti2_canonical_character_control.hpp"
#include "ti2_canonical_clock.hpp"
namespace virion::ti2::canonical_effect_controls {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_program_lifecycle::Status;using Result=canonical_program_lifecycle::Result;using ReturnStack=canonical_program_lifecycle::ReturnStack;using RejectCalls=canonical_program_lifecycle::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x506d6||entry==0x50751||entry==0x5734c||entry==0x504b8||entry==0x233||entry==0x244||entry==0x56c70;}
namespace detail {
template<class Read,class Writes,class Calls>struct Visit:canonical_character_control::detail::Visit<Read,Writes,Calls>{
 using Base=canonical_character_control::detail::Visit<Read,Writes,Calls>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::get;using Base::put;using Base::at;using Base::bits;using Base::word;using Base::transfer;using Base::part;using Base::stack;using Base::missingStack;
 Visit(const Read& read,Writes& writes,Registers& r,const Calls& calls,const ReturnStack* stack)noexcept:Base{read,writes,r,calls,stack}{}
 static I wrap(I a)noexcept{return dsp_lab::sign_extend(std::uint64_t(a)&0xffffffffffffffULL,56);}
 bool good()const noexcept{return status==canonical_release::Status::applied;}
 bool primitive(unsigned entry)noexcept {if(!good())return false;const auto result=canonical_clock::process(entry,r,original,writes);switch(result){case canonical_clock::Status::applied:return true;case canonical_clock::Status::missingWord:status=canonical_release::Status::missingWord;break;case canonical_clock::Status::capacity:status=canonical_release::Status::capacity;break;case canonical_clock::Status::invalidAddress:status=canonical_release::Status::invalidAddress;break;default:status=canonical_release::Status::invalidInput;break;}return false;}
 bool curve(bool centered)noexcept{if(!primitive(0x1b9))return false;r.y0=transfer(r.a);r.a=wrap(0x46d05*q+64*I(r.y0));if(!primitive(0x1a8))return false;if(centered){r.a=dsp_lab::runtime::detail::floorShiftI64<1>(r.a);r.a=wrap(r.a+I(r.y0)*0x800000);}return good();}
 bool coefficients()noexcept{
  r.a=I(x(at(1,0x28)))*q;if(!curve(false))return false;r.y1=transfer(r.a);r.a=I(get(Space::y,at(4,0x28)))*q;if(!curve(false))return false;r.x0=transfer(r.a);r.a=2*I(r.x0)*r.y1;r.y1=transfer(r.a);r.a=I(x(at(1,0x2a)))*q;if(!curve(true))return false;r.x0=transfer(r.a);r.a=2*I(r.x0)*r.y1;r.y1=transfer(r.a);r.a=I(x(at(1,0x29)))*q;if(!curve(true))return false;r.x0=transfer(r.a);r.a=2*I(r.x0)*r.y1;r.x0=0x5a7efa;r.y1=transfer(r.a);r.x1=x(at(1,0x2e));if(!(bits(r.x1)&0x400000u))r.a=2*I(r.x0)*r.y1;r.x0=0x5a7efa;r.y1=transfer(r.a);r.a=2*I(r.x0)*r.y1;Base::store(Space::y,at(4,0x29),transfer(r.a));r.x0=0x200000;put(at(1,0x2b),r.x0);put(at(1,0x34),r.x0);return good();
 }
 bool select(bool receiver)noexcept{
  r.b=I(x(at(1,0x126)))*q;put(0,word(r.r[1]));Base::store(Space::y,0,word(r.r[4]));if(!r.b)return good();if(!part(canonical_part_context::Entry::select24C))return false;Base::offset();put(0x482bc,r.y0);put(at(2,0x5669f),r.y0);r.b=I(get(Space::y,0x481a6))*q;
  if(!r.b){ReturnStack nested;const auto* saved=stack;if(stack){const unsigned extra=receiver?2u:1u;if(stack->size+extra>63){status=canonical_release::Status::invalidInput;return false;}nested.size=stack->size+extra;nested.top[0]=0x56c80;if(receiver)nested.top[1]=0x50754;for(unsigned i=0;i<stack->size;++i)nested.top[extra+i]=stack->top[i];stack=&nested;}const bool done=Base::rebuild();stack=saved;if(!done)return false;}
  if(!part(canonical_part_context::Entry::part257))return false;r.b=I(get(Space::y,0x481a6))*q;r.r[2]=bits(x(0));if(r.b)r.r[1]=r.r[2];if(!part(canonical_part_context::Entry::part1D6))return false;r.y0=x(0x482bc);return good();
 }
 bool run(unsigned entry)noexcept{
  switch(entry){
  case 0x233:return curve(false);case 0x244:return curve(true);case 0x504b8:return coefficients();case 0x56c70:return select(false);
  case 0x506d6:if(!primitive(0x1bd))return false;put(at(1,0x32),transfer(r.a));r.x0=0x400000;if(r.a>I(r.x0)*q)put(at(1,0x115),word(r.r[1]));return good();
  case 0x50751:if(!select(true))return false;r.a=wrap(0x46d2c*q+256*I(r.y0));r.x0=0x46d37;r.r[2]=bits(transfer(r.a));if(r.a>I(r.x0)*q)return good();r.x1=x(r.r[2]);r.a=I(x(at(1,0x33)))*q;r.x0=0;{const bool same=r.a==I(r.x1)*q;put(at(1,0x33),r.x1);if(!same)for(int field:{0x35,0x36}){put(at(1,field),0);Base::store(Space::y,at(4,field),0);}}return coefficients();
  case 0x5734c:return Base::receiveAndRebuild(0x5668e,0x57352);
  default:return false;}
 }
};
}
// Actual227/228/266 receiver bodies and reached curve/coefficient/selection
// leaves. All inputs/outputs retain full canonical State. Ordinary arithmetic
// and convergent rounding are caller requirements; no flags/timing are inferred.
// Reads use the staged journal; memory, registers and caller stack are external.
// The optional stack is top-first actual SSH at THIS entry (receiver or helper).
// Internal56C70 rebuild calls append only authenticated56C80/50754 returns.
// Missing higher-Single stack or concrete callback rejects atomically, retaining
// Result::missingStack/unsupportedCall rather than simulating successful work.
// Caller-owned fixed storage; no allocation; returned journal publishes only
// after complete success. Root character/lifecycle own the shared rebuild body.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualReceiverStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept {
 if(!supports(entry)||(actualReceiverStack&&!actualReceiverStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return {Status::invalidInput,entry};auto next=registers;auto pending=writes;detail::Visit<Read,Writes,Calls> visit{read,pending,next,calls,actualReceiverStack};visit.actualLoopAddress=actualLoopAddress;if(!visit.valid()||!visit.run(entry))return {visit.missingStack?Status::missingStack:visit.missingEntry?Status::unsupportedCall:canonical_program_lifecycle::detail::convert(visit.status),visit.missingEntry};registers=next;writes=pending;return {};
}
}

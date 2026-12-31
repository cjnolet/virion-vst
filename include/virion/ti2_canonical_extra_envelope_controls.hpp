#pragma once
#include "ti2_canonical_ordinary32_controls.hpp"

namespace virion::ti2::canonical_extra_envelope_controls {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;
using Registers=canonical_registers::State;using Status=canonical_clock::Status;
inline constexpr std::array<unsigned,10> targets{{0x4f41d,0x4f4bf,0x4f4c2,0x4f4ce,0x4f4d0,0x4f42e,0x4f4d5,0x4f4d8,0x4f4e4,0x4f4e6}};
inline constexpr bool supports(unsigned entry)noexcept{for(auto target:targets)if(entry==target)return true;return false;}
namespace detail {
using namespace canonical_clock::detail;
template<class Read,class Journal>struct Machine:canonical_ordinary32_controls::detail::Machine<Read,Journal>{
 using Base=canonical_ordinary32_controls::detail::Machine<Read,Journal>;
 using Base::r;using Base::io;using Base::good;using Base::at;using Base::step;using Base::put;using Base::sy;
 Machine(Registers& state,IO<Read,Journal>& input):Base{state,input}{}
 bool coefficient(int offset)noexcept{
  r.x0=0x7fffff;const bool zero=r.a==0;if(zero)r.a=I(r.x0)*unit;
  if(!zero){if(!Base::call(0x2e7))return false;r.a=half(r.a);r.x0=transfer(r.a);r.b=half(wrap(-2*I(r.y0)*r.x0));r.a=wrap(r.a-r.b);}
  put(at(1,offset),transfer(r.a));put(0x481aa,transfer(r.a));return good();
 }
 bool timed(unsigned offset,unsigned physicalOffset,int field)noexcept{
  r.a=wrap(r.a+132096*I(r.y0));r.x0=0x100;r.a=wrap(r.a+I(r.x0)*unit);put(0x481aa,r.x0);r.y1=raw(r.r[1]);sy(at(4,field),transfer(r.a));step(1,int(offset));step(4,int(offset));r.r[0]=physicalOffset;r.r[5]=0x50;return Base::call(0x4f469);
 }
 bool call(unsigned entry)noexcept{
  if(!good())return false;
  switch(entry){
  case 0x4f41d:return coefficient(-0x34);case 0x4f42e:return coefficient(-0x2e);
  case 0x4f4bf:step(1,12);step(4,12);return Base::call(0x4f43f);
  case 0x4f4c2:return timed(12,0x56,-0x33);
  case 0x4f4ce:step(1,12);step(4,12);return Base::call(0x4f451);
  case 0x4f4d0:step(1,12);step(4,12);return Base::call(0x4f49d);
  case 0x4f4d5:step(1,18);step(4,18);return Base::call(0x4f43f);
  case 0x4f4d8:return timed(18,0x59,-0x2d);
  case 0x4f4e4:step(1,18);step(4,18);return Base::call(0x4f451);
  case 0x4f4e6:step(1,18);step(4,18);return Base::call(0x4f49d);
  default:io.status=Status::unsupportedCall;return false;
  }
 }
};
}
// Full-State extra envelope controls, including physical voice/head updates.
// Actual shared curve words, part state and voice records come from Read and
// pending stores. No envelope, voice count or owner history is synthesized.
template<class Read,class Journal>Status process(unsigned entry,Registers& registers,const Read& read,Journal& writes)noexcept{
 if(!supports(entry))return Status::unsupportedCall;auto next=registers;auto pending=writes;
 const auto admitted=canonical_clock::process(0x101,next,read,pending);if(admitted!=Status::applied)return admitted;
 canonical_clock::detail::IO<Read,Journal> io{read,pending};detail::Machine<Read,Journal> machine{next,io};
 if(!machine.call(entry)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;
 registers=next;writes=pending;return Status::applied;
}
struct ReceiverCalls{template<class Read,class Journal>bool operator()(unsigned entry,Registers& registers,const Read& read,Journal& writes)const noexcept{return supports(entry)&&process(entry,registers,read,writes)==Status::applied;}};
} // namespace virion::ti2::canonical_extra_envelope_controls

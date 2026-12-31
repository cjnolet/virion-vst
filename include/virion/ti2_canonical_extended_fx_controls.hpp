#pragma once
#include "ti2_canonical_ordinary96_controls.hpp"
#include "ti2_canonical_control_modes.hpp"

namespace virion::ti2::canonical_extended_fx_controls {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;
using Registers=canonical_registers::State;using Status=canonical_clock::Status;
inline constexpr std::array<unsigned,30> targets{{0x50de3,0x50ea7,0x50eaf,0x50ebe,0x50e6a,0x50e3d,0x50e9f,0x57384,0x5738a,0x57390,0x5739d,0x576f7,0x57702,0x57707,0x5770c,0x57717,0x57722,0x5665c,0x56666,0x56670,0x5667a,0x56661,0x5666b,0x56675,0x5667f,0x56c9b,0x56ca0,0x56c90,0x56ca5,0x56cb0}};
inline constexpr bool supports(unsigned entry)noexcept{for(auto target:targets)if(entry==target)return true;return false;}
namespace detail {
using namespace canonical_clock::detail;
template<class Read,class Journal>struct Machine:canonical_ordinary96_controls::detail::Machine<Read,Journal,canonical_clock::RejectCalls>{
 using Base=canonical_ordinary96_controls::detail::Machine<Read,Journal,canonical_clock::RejectCalls>;
 using Base::r;using Base::io;using Base::good;using Base::at;using Base::step;using Base::put;using Base::sy;using Base::y;using Base::primitive;using Base::owner;using Base::modern;
 Machine(Registers& state,IO<Read,Journal>& input,const canonical_clock::RejectCalls& calls):Base{state,input,calls,nullptr}{}
 bool bipolar(unsigned parameter)noexcept{
  if(!primitive(0x24c)||!owner(0x124))return false;
  r.a=I(r.y0)*unit;if(!primitive(0x1bd))return false;
  r.r[1]=bits(y(0x34));put(at(2,int(parameter)),transfer(r.a));r.y0=transfer(r.a);return good();
 }
 bool call(unsigned entry)noexcept{
  if(!good())return false;
  switch(entry){
  case 0x57384:return modern(0x56691,false);case 0x5738a:return modern(0x56692,false);case 0x57390:return modern(0x56693,false);case 0x5739d:return modern(0x56696,false);
  case 0x576f7:return bipolar(0x56699);case 0x57702:return modern(0x5669a,false);case 0x57707:return modern(0x5669b,false);case 0x5770c:return bipolar(0x5669c);case 0x57717:return bipolar(0x5669d);case 0x57722:return modern(0x5669e,false);
  case 0x5665c:return modern(0x56685,false);case 0x56666:return modern(0x56686,false);case 0x56670:return modern(0x56687,false);case 0x5667a:return modern(0x56688,false);
  case 0x56661:return modern(0x5668a,false);case 0x5666b:return modern(0x5668b,false);case 0x56675:return modern(0x5668c,false);case 0x5667f:return modern(0x5668d,false);
  case 0x56c9b:return modern(0x566a2,false);case 0x56ca0:return modern(0x566a3,false);case 0x56c90:return bipolar(0x566a1);case 0x56ca5:return bipolar(0x566a4);case 0x56cb0:return modern(0x566a5,false);
  case 0x50de3:step(1,0x1b);step(4,0x1b);return Base::call(0x50de5);
  case 0x50ea7:step(1,0x1b);step(4,0x1b);return Base::call(0x50ea9);
  case 0x50eaf:step(1,0x1b);step(4,0x1b);return Base::call(0x50eb2);
  case 0x50e6a:step(1,0x1b);step(4,0x1b);return Base::call(0x50e6c);
  case 0x50e9f:sy(at(4,0x85),transfer(r.a));return good();
  case 0x50e3d:{step(1,0x1b);step(4,0x1b);const auto read=[&](Space space,unsigned address){return io.read(space,address);};const auto result=canonical_control_modes::process(0x53217,r,read,io.writes);if(result!=Status::applied){io.status=result;return false;}put(at(1,0x6a),transfer(r.a));sy(at(4,0x6f),raw(r.r[1]));return good();}
  case 0x50ebe:{
   step(1,0x1b);step(4,0x1b);r.x0=0x600000;r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x300000;r.a=wrap(r.a-I(r.x0)*unit);r.x0=-0x800000;r.a=shift(r.a,1);r.x1=0xc0000;
   const bool highpass=r.a>0;if(highpass)r.a=wrap(r.a+I(r.x1)*unit);
   else{r.a=wrap(r.a-I(r.x0)*unit);r.a=wrap(r.a+I(r.x1)*unit);}
   if(!Base::call(0x503b0))return false;
   if(highpass){r.a=shift(r.a,1);r.b=shift(r.b,1);sy(at(4,0x6e),transfer(r.a));r.a=wrap(-r.a);r.b=wrap(r.b+r.a);r.b=wrap(-r.b);sy(at(4,0x6d),transfer(r.a));sy(at(4,0x6c),transfer(r.b));}
   else{r.b=shift(r.b,1);r.a=shift(r.a,1);sy(at(4,0x6e),transfer(r.b));r.a=wrap(r.a-r.b);sy(at(4,0x6d),transfer(r.b));sy(at(4,0x6c),transfer(r.a));}
   return good();
  }
  default:io.status=Status::unsupportedCall;return false;
  }
 }
};
}
// Full register-state control laws and current classic/modern context stores.
// Missing resources reject atomically. Audio processing and graph ownership
// remain with their concrete owners; no substitute effect is selected here.
template<class Read,class Journal>Status process(unsigned entry,Registers& registers,const Read& read,Journal& writes)noexcept{
 if(!supports(entry))return Status::unsupportedCall;
 auto next=registers;auto pending=writes;const auto admitted=canonical_clock::process(0x101,next,read,pending);if(admitted!=Status::applied)return admitted;
 canonical_clock::detail::IO<Read,Journal> io{read,pending};canonical_clock::RejectCalls calls;detail::Machine<Read,Journal> machine{next,io,calls};
 if(!machine.call(entry)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;
 registers=next;writes=pending;return Status::applied;
}
struct ReceiverCalls{template<class Read,class Journal>bool operator()(unsigned entry,Registers& registers,const Read& read,Journal& writes)const noexcept{return supports(entry)&&process(entry,registers,read,writes)==Status::applied;}};
} // namespace virion::ti2::canonical_extended_fx_controls

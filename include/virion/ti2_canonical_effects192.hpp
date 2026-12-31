#pragma once
#include "ti2_canonical_ordinary96_controls.hpp"
namespace virion::ti2::canonical_effects192 {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Status=canonical_clock::Status;using RejectCalls=canonical_clock::RejectCalls;using ReturnStack=canonical_character_control::ReturnStack;
inline constexpr std::array<unsigned,14> targets{{0x50b3d,0x50b64,0x50b9c,0x50b7e,0x50b79,0x50b8b,0x50b95,0x50982,0x5097f,0x50978,0x5097a,0x50992,0x50995,0x50766}};
inline constexpr bool supports(unsigned entry)noexcept{for(unsigned target:targets)if(target==entry)return true;return entry==0x56c89;}
namespace detail{
using namespace canonical_clock::detail;
template<class Read,class Journal,class Calls>struct Machine:canonical_ordinary96_controls::detail::Machine<Read,Journal,Calls>{
 using Base=canonical_ordinary96_controls::detail::Machine<Read,Journal,Calls>;using Base::r;using Base::io;using Base::good;using Base::at;using Base::step;using Base::x;using Base::y;using Base::put;using Base::sy;using Base::primitive;
 Machine(Registers&r,IO<Read,Journal>&io,const Calls&calls,const ReturnStack*stack):Base{r,io,calls,stack}{}
 bool call(unsigned entry)noexcept{
  if(!good())return false;switch(entry){
  case 0x50b3d:r.x0=0x50000;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;sy(at(4,0x49),transfer(r.a));r.a=I(x(at(1,0x4a)))*unit;if(!r.a)return good();r.r[5]=bits(transfer(r.a));r.a=0;for(unsigned i=0;i<48&&good();++i){put(r.r[5],transfer(r.a));step(5,1);}break;
  case 0x50b64:if(!primitive(0x1b4))return false;r.r[2]=0xb4b;r.y0=transfer(r.a);{const bool negative=r.a<0;r.a=I(x(r.r[2]))*unit;r.b=I(y(r.r[2]))*unit;step(2,1);r.x1=x(r.r[2]);r.x0=y(r.r[2]);step(2,1);if(!negative){r.x1=x(r.r[2]);r.x0=y(r.r[2]);}r.a=wrap(r.a+2*I(r.x1)*r.y0);r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.b=wrap(r.b+2*I(r.y0)*r.x0);}put(at(1,0x4d),transfer(r.a));sy(at(4,0x4d),transfer(r.b));r.b=I(x(at(1,0x115)))*unit;if(r.b){if(x(0x50b3c)==0xc)return good();const auto read=[&](Space s,unsigned at){return io.read(s,at);};const auto result=this->calls(0x50b3c,r,read,io.writes);if(result!=Status::applied)io.status=result;}break;
  case 0x50b9c:r.n[1]=0x6d;r.n[4]=r.n[1];return Base::call(0x4f669);
  case 0x50b79:r.y0=y(at(4,0x4c));put(at(1,0x4b),transfer(r.a));[[fallthrough]];
  case 0x50b7e:r.x0=x(at(1,0x4b));r.a=wrap(I(0x7fffff)*unit-I(r.x0)*unit);sy(at(4,0x4c),r.y0);r.x0=transfer(r.a);r.a=wrap(2*I(r.y0)*r.x0);put(at(1,0x4c),transfer(r.a));break;
  case 0x50b8b:r.x0=0x400000;r.a=shift(wrap(r.a-I(r.x0)*unit),1);r.y0=transfer(r.a);r.x0=0x780000;r.a=wrap(2*I(r.y0)*r.x0);put(at(1,0x4e),transfer(r.a));sy(at(4,0x4e),transfer(r.a));break;
  case 0x50b95:r.x0=0x500000;r.a=wrap(-2*I(r.y0)*r.x0);r.y0=-0x800000;r.a=wrap(r.a-2*I(r.y0)*r.x0);sy(at(4,0x4b),transfer(r.a));break;
  case 0x50982:r.a=wrap(I(0x46d38)*unit+256*I(r.y0));r.x0=0x46d43;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.r[2]=bits(transfer(r.a));r.x0=y(r.r[2]);put(at(1,0x3d),r.x0);break;
  case 0x5097f:if(!primitive(0x1bd))return false;sy(at(4,0x3d),transfer(r.a));break;
  case 0x50978:put(at(1,0x3e),transfer(r.a));break;
  case 0x5097a:r.x0=0x500000;r.a=wrap(2*I(r.y0)*r.x0);sy(at(4,0x3e),transfer(r.a));break;
  case 0x50992:case 0x50995:if(!primitive(0x1bd))return false;io.put(entry==0x50992?Space::x:Space::y,at(entry==0x50992?1:4,0x37),transfer(r.a));break;
  case 0x56c89:return Base::modern(0x566a0,true);
  case 0x50766:if(!call(0x56c89))return false;r.a=half(r.a);r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*unit);sy(at(4,0x34),transfer(r.a));break;
  default:io.status=Status::unsupportedCall;return false;
  }return good();
 }
};
}
// Actual non-matrix effect callbacks in raw192..255. Current RAM, live curves,
// buffer handles and executing modifiers are required. Unknown changed50B3C
// code needs its concrete callback service and never becomes a successful RTS.
// Caller-owned fixed storage, no allocation; State and journal publish together.
template<class Read,class Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers&registers,const Read&read,Journal&writes,const Calls&calls={})noexcept{
 if(!supports(entry))return Status::unsupportedCall;for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;auto next=registers;auto pending=writes;canonical_clock::detail::IO<Read,Journal>io{read,pending};detail::Machine<Read,Journal,Calls>machine{next,io,calls,nullptr};if(!machine.call(entry)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;registers=next;writes=pending;return Status::applied;
}
namespace adapter{struct Bank{template<class Read,class Journal>bool operator()(unsigned entry,Registers&r,const Read&read,Journal&writes)const noexcept{return supports(entry)&&canonical_effects192::process(entry,r,read,writes)==Status::applied;}};}
using ReceiverCalls=adapter::Bank;
}

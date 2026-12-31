#pragma once
#include "ti2_canonical_ordinary32_controls.hpp"
namespace virion::ti2::canonical_ordinary96_controls {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Status=canonical_clock::Status;using ReturnStack=canonical_character_control::ReturnStack;using RejectCalls=canonical_clock::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept {switch(entry){case 0x519b0:case 0x56e3c:case 0x56e47:case 0x56e5a:case 0x50c66:case 0x50c7a:case 0x50c4d:case 0x50c43:case 0x50c5c:case 0x50c80:case 0x50e06:case 0x50ddf:case 0x50e66:case 0x50ea2:case 0x50ea9:case 0x50e9a:case 0x50eb2:case 0x50ec9:case 0x53629:case 0x52d8d:case 0x535df:case 0x56e4c:case 0x56e53:case 0x56e5f:case 0x56e66:case 0x57357:case 0x57363:case 0x57376:case 0x5737d:case 0x57396:case 0x4f669:case 0x503b0:case 0x50de5:case 0x50e6c:case 0x50e76:case 0x50e88:return true;default:return false;}}
namespace detail {
using namespace canonical_clock::detail;
template<class Read,class Journal,class Calls>struct Machine:canonical_ordinary32_controls::detail::Machine<Read,Journal>{
 using Base=canonical_ordinary32_controls::detail::Machine<Read,Journal>;using Base::r;using Base::io;using Base::good;using Base::at;using Base::step;using Base::x;using Base::y;using Base::put;using Base::sy;using Base::primitive;using Base::remaining;
 const Calls& calls;const ReturnStack* stack;std::optional<unsigned> actualLoopAddress;
 Machine(Registers&r,IO<Read,Journal>&io,const Calls&calls,const ReturnStack*stack,std::optional<unsigned> loopAddress=std::nullopt):Base{r,io},calls(calls),stack(stack),actualLoopAddress(loopAddress){}
 template<class Result>bool ownerResult(const Result&result)noexcept{if(result)return good();using S=canonical_program_lifecycle::Status;io.status=result.status==S::missingStack?Status::missingStack:result.status==S::missingWord?Status::missingWord:result.status==S::capacity?Status::capacity:result.status==S::unsupportedCall?Status::unsupportedCall:result.status==S::invalidAddress||result.status==S::unsupportedAddressing?Status::invalidAddress:Status::invalidInput;return false;}
 bool owner(unsigned entry)noexcept{if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto actual=[&](unsigned target,Registers&registers,const auto&input,auto&pending,const ReturnStack* reached=nullptr,std::optional<unsigned> loopAddress=std::nullopt){return canonical_registers::callReceiver(calls,target,registers,input,pending,reached,loopAddress)==Status::applied;};if(entry==0x53629)return ownerResult(canonical_program_lifecycle::process(canonical_program_lifecycle::Entry::panic53629,r,read,io.writes,actual,stack,actualLoopAddress));return ownerResult(canonical_character_control::process(entry,r,read,io.writes,actual,stack,actualLoopAddress));}
 bool ordinary(unsigned entry)noexcept{if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto status=canonical_ordinary32_controls::process(entry,r,read,io.writes);if(status!=Status::applied)io.status=status;return good();}
 bool modern(unsigned parameter,bool restore)noexcept{if(restore)sy(0x34,raw(r.r[1]));if(!primitive(0x24c)||!owner(0x124))return false;put(at(2,int(parameter)),r.y0);if(restore){r.a=I(r.y0)*unit;r.r[1]=bits(y(0x34));}return good();}
 bool call(unsigned entry)noexcept {
  if(!good())return false;
  switch(entry){
  case 0x519b0:return true; // Authenticated NOP/RTS receiver for twelve aliases.
  case 0x56e3c:case 0x53629:return owner(entry);
  case 0x50e06:case 0x50eb2:case 0x52d8d:case 0x535df:return remaining(entry);
  case 0x56e47:return modern(0x566aa,false);case 0x56e5a:return modern(0x566ad,false);
  case 0x56e4c:return modern(0x566ab,true);case 0x56e53:return modern(0x566ac,true);case 0x56e5f:return modern(0x566ae,true);case 0x56e66:return modern(0x566af,true);
  case 0x57376:return modern(0x56697,true);case 0x5737d:return modern(0x56694,true);case 0x57396:return modern(0x56695,true);
  case 0x57357:sy(0x34,raw(r.r[1]));if(!primitive(0x24c)||!owner(0x124))return false;r.a=I(r.y0)*unit;if(!primitive(0x1bd))return false;r.r[1]=bits(y(0x34));put(at(2,0x5668f),transfer(r.a));r.y0=transfer(r.a);break;
  case 0x57363:sy(0x34,raw(r.r[1]));if(!primitive(0x24c)||!owner(0x124))return false;r.x0=0x22220;r.a=wrap(2*I(r.y0)*r.x0);r.x0=y(0x45);r.y1=transfer(r.a);r.a=wrap(2*I(r.x0)*r.y1);r.x0=0x7fc0;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.a=shift(r.a,7);put(at(2,0x56690),transfer(r.a));r.a=I(r.y0)*unit;r.r[1]=bits(y(0x34));break;
  case 0x50c43:if(!call(0x56e5f))return false;r.x0=-0x800000;r.a=wrap(r.a+I(r.x0)*unit);r.a=wrap(-r.a);r.y0=y(at(4,0x5b));put(at(1,0x5a),transfer(r.a));[[fallthrough]];
  case 0x50c4d:if(!call(0x56e53))return false;r.x0=x(at(1,0x5a));r.a=wrap(I(0x7fffff)*unit-I(r.x0)*unit);sy(at(4,0x5b),r.y0);r.x0=transfer(r.a);r.a=wrap(2*I(r.y0)*r.x0);put(at(1,0x5b),transfer(r.a));break;
  case 0x50c5c:if(!call(0x56e66))return false;r.x0=0x400000;r.a=shift(wrap(r.a-I(r.x0)*unit),1);r.y0=transfer(r.a);r.x0=0x7d0000;r.a=wrap(2*I(r.y0)*r.x0);sy(at(4,0x5a),transfer(r.a));break;
  case 0x50c66:if(!primitive(0x1b4))return false;r.r[2]=0xb4b;r.y0=transfer(r.a);{const bool negative=r.a<0;r.a=I(x(r.r[2]))*unit;r.b=I(y(r.r[2]))*unit;step(2,1);r.x1=x(r.r[2]);r.x0=y(r.r[2]);step(2,1);if(!negative){r.x1=x(r.r[2]);r.x0=y(r.r[2]);}r.a=wrap(r.a+2*I(r.x1)*r.y0);r.b=wrap(r.b+2*I(r.y0)*r.x0);}put(at(1,0x5c),transfer(r.a));sy(at(4,0x5c),transfer(r.b));r.b=I(x(at(1,0x115)))*unit;break; // P50C42 is an authenticated literal RTS.
  case 0x50c7a:if(!call(0x56e4c))return false;r.n[1]=0x7b;r.n[4]=r.n[1];return call(0x4f669);
  case 0x50c80:r.n[1]=0x7b;r.n[4]=r.n[1];return remaining(0x4f687);
  case 0x4f669:step(1,raw(r.n[1]));step(4,raw(r.n[4]));r.a=wrap(I(0x7f0000)*unit-I(r.y0)*unit);r.x1=y(at(4,-0x26));put(at(1,-0x25),r.y0);if(bits(r.x1)&0x20000u){r.y0=transfer(r.a);if(!ordinary(0x2f1))return false;r.a=shift(r.a,1);step(4,-raw(r.n[4]));}else {r.y0=transfer(r.a);r.x0=0x780000;r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x80000;r.a=wrap(r.a+I(r.x0)*unit);step(4,-raw(r.n[4]));r.y0=transfer(r.a);if(!ordinary(0x2f1))return false;r.a=shift(r.a,4);r.b=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.a=wrap(r.a+r.b);put(0x481aa,r.y0);}put(at(1,-0x27),transfer(r.a));step(1,-raw(r.n[1]));break;
  case 0x50ddf:if(!call(0x57357))return false;[[fallthrough]];
  case 0x50de5:r.y1=transfer(r.a);r.a=wrap(r.a+I(r.y1)*0x600000);if(!primitive(0x238))return false;put(at(1,0x63),transfer(r.a));r.a=shift(wrap(I(0x7f0000)*unit-I(r.y1)*unit),2);sy(at(4,0x63),transfer(r.a));break;
  case 0x50e66:if(!call(0x57363))return false;[[fallthrough]];
  case 0x50e6c:r.x0=x(0x484b6);r.a=shift(wrap(2*I(r.y0)*r.x0),2);r.b=I(x(at(1,0x6a)))*unit;put(at(1,0x65),transfer(r.a));if(r.b)return good();[[fallthrough]];
  case 0x50e76:r.x0=y(at(4,0x65));if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.b=r.a;put(at(1,0x66),transfer(r.a));r.a=I(y(at(4,0x6f)))*unit;r.x0=x(0x46d94);r.a=wrap(r.a+I(r.x0)*unit);r.y0=x(at(1,0x69));if(r.a)sy(at(4,0x66),transfer(r.b));[[fallthrough]];
  case 0x50e88:r.x0=0x19999a;r.a=wrap(2*I(r.y0)*r.x0);r.x0=x(at(1,0x66));r.y1=transfer(r.a);r.a=wrap(2*I(r.x0)*r.y1);sy(at(4,0x69),transfer(r.a));break;
  case 0x50e9a:if(!call(0x57376))return false;put(at(1,0x69),r.y0);return call(0x50e88);
  case 0x50ea2:if(!call(0x5737d))return false;sy(at(4,0x6a),transfer(r.a));break;
  case 0x50ea9:if(!remaining(0x510dc))return false;r.n[1]=0x87;r.n[4]=r.n[1];return call(0x4f669);
  case 0x50ec9:if(!call(0x57396))return false;r.x0=0x600000;r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x300000;r.a=wrap(r.a-I(r.x0)*unit);r.x0=-0x800000;r.a=shift(r.a,1);{const bool highpass=r.a>0;if(!highpass)r.a=wrap(r.a-I(r.x0)*unit);if(!call(0x503b0))return false;if(highpass){r.a=shift(r.a,1);r.b=shift(r.b,1);sy(at(4,0x6e),transfer(r.a));r.a=wrap(-r.a);r.b=wrap(r.b+r.a);r.b=wrap(-r.b);sy(at(4,0x6d),transfer(r.a));sy(at(4,0x6c),transfer(r.b));}else {r.b=shift(r.b,1);r.a=shift(r.a,1);sy(at(4,0x6e),transfer(r.b));r.a=wrap(r.a-r.b);sy(at(4,0x6d),transfer(r.b));sy(at(4,0x6c),transfer(r.a));}}break;
  case 0x503b0:r.x0=x(0x484b7);r.a=wrap(r.a+I(r.x0)*unit);if(r.a<0)r.a=0;r.y1=0x1f00;r.x0=transfer(r.a);r.a=dsp_lab::runtime::detail::floorShiftI64<8>(wrap(2*I(r.x0)*r.y1));r.y1=transfer(r.a);r.b=wrap(I(0x46cc1)*unit+2*I(r.y1)*unit);r.r[2]=bits(transfer(r.b));r.y1=Word((std::uint64_t(r.a)&0xffffffu)>>1);r.x0=y(r.r[2]);step(2,1);r.y0=y(r.r[2]);step(2,1);r.a=I(y(r.r[2]))*unit;step(2,1);r.b=I(y(r.r[2]))*unit;r.a=wrap(r.a-I(r.x0)*unit);r.b=wrap(r.b-I(r.y0)*unit);{const auto oldX=r.x0,oldY=r.y0;r.x0=transfer(r.a);r.y0=transfer(r.b);r.a=wrap(I(oldX)*unit+2*I(r.x0)*r.y1);r.b=wrap(I(oldY)*unit+2*I(r.y1)*r.y0);}break;
  default:io.status=Status::unsupportedCall;return false;
  }
  return good();
 }
};
}
// Actual raw96..127 callback composition. Calls and optional top-first stack
// retain their real receiver-entry context for Character103 and panic owners.
// Readers carry current RAM/coefficients and must forward pending stores. No
// program, stack, audio input or successful external callback is synthesized.
// Fixed storage, no allocation; register/journal publication is transactional.
template<class Read,class Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers&registers,const Read&read,Journal&writes,const Calls&calls={},const ReturnStack*actualReceiverStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept {
 if(!supports(entry))return Status::unsupportedCall;if((actualReceiverStack&&!actualReceiverStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;canonical_clock::detail::IO<Read,Journal> io{read,pending};detail::Machine<Read,Journal,Calls> machine{next,io,calls,actualReceiverStack,actualLoopAddress};if(!machine.call(entry)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;registers=next;writes=pending;return Status::applied;
}
namespace adapter{struct Calls{const ReturnStack*actualReceiverStack=nullptr;template<class Read,class Journal>bool operator()(unsigned entry,Registers&registers,const Read&read,Journal&writes)const noexcept{return supports(entry)&&canonical_ordinary96_controls::process(entry,registers,read,writes,RejectCalls{},actualReceiverStack)==Status::applied;}};}
using ReceiverCalls=adapter::Calls;
}

#pragma once
#include "ti2_canonical_ordinary32_controls.hpp"
namespace virion::ti2::canonical_extended_controls {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Status=canonical_clock::Status;using ReturnStack=canonical_character_control::ReturnStack;using RejectCalls=canonical_clock::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x521b9||entry==0x521fc||entry==0x5ee81||entry==0x565a8||entry==0x5346b;}
namespace detail {
using namespace canonical_clock::detail;
template<class Read,class Journal,class Calls>struct Machine:canonical_ordinary32_controls::detail::Machine<Read,Journal>{
 using Base=canonical_ordinary32_controls::detail::Machine<Read,Journal>;using Base::r;using Base::io;using Base::good;using Base::at;using Base::x;using Base::y;using Base::put;using Base::sy;using Base::primitive;using Base::gate;
 const Calls&calls;const ReturnStack*stack;std::optional<unsigned> actualLoopAddress;
 Machine(Registers&r,IO<Read,Journal>&io,const Calls&calls,const ReturnStack*stack,std::optional<unsigned> loopAddress=std::nullopt):Base{r,io},calls(calls),stack(stack),actualLoopAddress(loopAddress){}
 bool character(unsigned entry)noexcept {if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto actual=[&](unsigned target,Registers&registers,const auto&input,auto&pending,const ReturnStack* reached=nullptr,std::optional<unsigned> loopAddress=std::nullopt){return canonical_registers::callReceiver(calls,target,registers,input,pending,reached,loopAddress)==Status::applied;};const auto result=canonical_character_control::process(entry,r,read,io.writes,actual,stack,actualLoopAddress);if(!result){using S=canonical_character_control::Status;io.status=result.status==S::missingStack?Status::missingStack:result.status==S::missingWord?Status::missingWord:result.status==S::capacity?Status::capacity:result.status==S::unsupportedCall?Status::unsupportedCall:result.status==S::invalidAddress||result.status==S::unsupportedAddressing?Status::invalidAddress:Status::invalidInput;}return good();}
 bool rebuildContext()noexcept{if(!good())return false;ReturnStack nested;const bool overflow=stack&&stack->size==63;const ReturnStack*actual=nullptr;if(stack&&!overflow){nested.size=stack->size+1;nested.top[0]=0x521cf;for(unsigned i=0;i<stack->size;++i)nested.top[i+1]=stack->top[i];actual=&nested;}const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto status=canonical_remaining_controls::process(0x561d8,r,read,io.writes,calls,actual,actualLoopAddress);if(status!=Status::applied)io.status=overflow&&status==Status::missingStack?Status::invalidInput:status;return good();}
 bool release()noexcept{if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto status=canonical_key_reset::process(canonical_key_reset::Entry::programSteal5361E,r,read,io.writes);if(status!=canonical_key_reset::Status::applied)io.status=status==canonical_key_reset::Status::missingWord?Status::missingWord:status==canonical_key_reset::Status::capacity?Status::capacity:status==canonical_key_reset::Status::invalidAddress||status==canonical_key_reset::Status::unsupportedAddressing?Status::invalidAddress:Status::invalidInput;return good();}
 void maskA()noexcept{r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xff000000ffffffULL)|(std::uint64_t(bits(high(r.a))&bits(r.x1))<<24),56);}
 bool external(unsigned entry)noexcept{if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto status=calls(entry,r,read,io.writes);if(status!=Status::applied)io.status=status;return good();}
 bool inputMode()noexcept {
  r.x0=0x30000;if(r.a>I(r.x0)*unit)r.a=0;put(at(1,0x115),raw(r.r[1]));sy(0x521b4,transfer(r.a));r.a=I(x(at(1,0x111)))*unit;r.x0=0x20000;const bool oldTwo=r.a==I(r.x0)*unit;r.x1=0;sy(at(4,0x111),r.x1);if(oldTwo&&!release())return false;if(!rebuildContext())return false;r.a=I(y(0x521b4))*unit;put(at(1,0x111),transfer(r.a));r.b=I(y(0x481a6))*unit;if(r.b)return good();r.b=I(x(at(1,0x112)))*unit;r.x0=0x20000;if(!(bits(high(r.b))&0x400000u))r.b=0;const bool modeTwo=r.a==I(r.x0)*unit;r.a=wrap(r.a-I(r.x0)*unit);sy(at(4,0x112),transfer(r.b));r.b=I(0x7fffff)*unit;if(!modeTwo)r.b=0;r.a=I(y(at(4,0x116)))*unit;sy(at(4,0x111),transfer(r.b));if(!modeTwo)return good();r.b=I(y(0x481a6))*unit;if(r.b)return good();const bool active=r.a!=0;r.y0=0x7f0000;r.a=I(r.y0)*unit;r.y1=0x240000;put(1,raw(r.r[1]));sy(1,raw(r.r[4]));r.x0=x(0x55868);put(0x54145,r.x0);if(active)return call(0x5346b);r.r[1]=bits(x(1));r.r[4]=bits(y(1));return good(); // P50C42 and P50B3C are authenticated literal RTS.
 }
 bool call(unsigned entry)noexcept{
  if(!good())return false;
  switch(entry){
  case 0x521b9:r.x0=x(at(1,0x111));if(r.a==I(r.x0)*unit)return good();return inputMode();
  case 0x521fc:r.a=wrap(I(0x51f8c)*unit+256*I(r.y0));r.x0=0x51f8e;r.r[2]=bits(transfer(r.a));if(r.a>I(r.x0)*unit)return good();r.x0=y(r.r[2]);r.a=I(x(at(1,0x112)))*unit;if(r.a==I(r.x0)*unit)return good();put(at(1,0x112),r.x0);r.a=I(x(at(1,0x111)))*unit;if(!r.a)return good();return inputMode();
  case 0x5ee81:put(0x5f158,r.y0);r.b=I(x(at(1,0x126)))*unit;if(!r.b)return good();if(!primitive(0x24c)||!character(0x124))return false;r.a=I(x(0x54136))*unit;r.x1=y(0x16);maskA();r.b=I(x(0x48293))*unit;if(r.b)r.a=wrap(r.a-I(r.x1)*unit);if(r.a)return good();put(0x54137,raw(r.r[1]));r.x0=x(at(2,0x566b0));put(at(2,0x566b0),r.y0);r.a=wrap(2*I(r.y0)*r.x0);if(r.a)return good();if(!gate(0x5ee9c))return good();return character(0x541f6);
  case 0x565a8:if(!gate(0x565aa))return good();if(!primitive(0x24c)||!character(0x124))return false;r.x0=y(0x45);r.y1=0x6400;r.b=shift(wrap(2*I(r.x0)*r.y1),7);r.y1=transfer(r.b);put(0x565a7,transfer(r.b));r.a=wrap(2*I(r.y1)*r.y0);put(at(2,0x566b1),transfer(r.a));return good();
  case 0x5346b:put(1,raw(r.r[1]));if(!primitive(0x24c))return false;r.a=I(x(0x54136))*unit;r.x1=y(0x16);maskA();r.b=I(x(0x48293))*unit;r.r[1]=bits(x(1));if(r.b)r.a=wrap(r.a-I(r.x1)*unit);if(r.a)return good();r.a=I(y(at(4,0x112)))*unit;r.x0=-0x800000;put(0x4923e,r.x0);return external(r.a?0x533de:0x533d5);
  default:io.status=Status::unsupportedCall;return false;
  }
 }
};
}
// Actual raw508..511 control/state bodies and P5346B external-input gate.
// Readers provide live signed24 words, State contains actual registers and the
// optional stack is top-first at this receiver entry. Raw508/509 append only
// their actual521CF before invoking the maintained561D8 owner, which adds561E5.
// Missing stack rejects only when the reached owner requires a snapshot; a
// reached overflow rejects atomically. External-input note admission is an
// explicit concrete callback, never a successful missing-work substitute.
// Caller-owned fixed journal, no allocation; State/RAM publish only on success.
template<class Read,class Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers&registers,const Read&read,Journal&writes,const Calls&calls={},const ReturnStack*actualReceiverStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept{
 if(!supports(entry))return Status::unsupportedCall;if((actualReceiverStack&&!actualReceiverStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;canonical_clock::detail::IO<Read,Journal>io{read,pending};detail::Machine<Read,Journal,Calls>machine{next,io,calls,actualReceiverStack,actualLoopAddress};if(!machine.call(entry)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;registers=next;writes=pending;return Status::applied;
}
namespace adapter{struct Calls{const ReturnStack*actualReceiverStack=nullptr;template<class Read,class Journal>bool operator()(unsigned entry,Registers&registers,const Read&read,Journal&writes)const noexcept{return supports(entry)&&canonical_extended_controls::process(entry,registers,read,writes,RejectCalls{},actualReceiverStack)==Status::applied;}};}
using ReceiverCalls=adapter::Calls;
}

#pragma once
#include "ti2_canonical_effect_controls.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
namespace virion::ti2::canonical_ordinary_controls {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_program_lifecycle::Status;using Result=canonical_program_lifecycle::Result;
inline constexpr std::array<unsigned,32> targets{{0x519b0,0x519b5,0x519b5,0x519b5,0x519b5,0x4fbb0,0x519b5,0x5049a,0x519b5,0x519b5,0x504ed,0x504a5,0x519b5,0x519b5,0x519b5,0x519b5,0x519b5,0x4fc50,0x4fc5f,0x4fd06,0x4fbea,0x4fc2c,0x4fc53,0x4fc62,0x4fd21,0x4fc0b,0x4fb9b,0x4fc86,0x4fc97,0x4fc3a,0x4fc8e,0x4fc33}};
inline constexpr bool supports(unsigned entry)noexcept{if(entry==0x4fbb7)return true;for(unsigned target:targets)if(target==entry)return true;return false;}
namespace detail {
template<class Read,class Writes>struct Visit:canonical_release::Machine<Read,Writes>{
 using Base=canonical_release::Machine<Read,Writes>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::get;using Base::x;using Base::put;using Base::at;using Base::step;using Base::bits;using Base::word;
 Visit(const Read& read,Writes& writes,Registers& r)noexcept:Base{read,writes,r}{}
 static I wrap(I a)noexcept{return dsp_lab::sign_extend(std::uint64_t(a)&0xffffffffffffffULL,56);}
 static I shift(I a,unsigned n)noexcept{return dsp_lab::sign_extend((std::uint64_t(a)<<n)&0xffffffffffffffULL,56);}
 static Word transfer(I a)noexcept{return wave_cache::transfer(a);}
 static I andWord(I a,unsigned mask)noexcept{return dsp_lab::sign_extend(std::uint64_t(a)&(0xff000000ffffffULL|(std::uint64_t(mask)<<24)),56);}
 static I lslWord(I a)noexcept {const auto raw=std::uint64_t(a);return dsp_lab::sign_extend((raw&0xff000000ffffffULL)|(((((raw>>24)&0xffffffu)<<1)&0xffffffu)<<24),56);}
 bool good()const noexcept{return status==canonical_release::Status::applied;}
 void sy(unsigned at,Word value)noexcept {if(!good())return;const auto key=canonical_bus::key(Space::y,at);if(!key){status=canonical_release::Status::invalidAddress;return;}if(!writes.stage(*key,value))status=canonical_release::Status::capacity;}
 bool primitive(unsigned entry)noexcept {if(!good())return false;const auto result=canonical_clock::process(entry,r,original,writes);switch(result){case canonical_clock::Status::applied:return true;case canonical_clock::Status::missingWord:status=canonical_release::Status::missingWord;break;case canonical_clock::Status::capacity:status=canonical_release::Status::capacity;break;case canonical_clock::Status::invalidAddress:status=canonical_release::Status::invalidAddress;break;default:status=canonical_release::Status::invalidInput;break;}return false;}
 bool coefficients()noexcept {if(!good())return false;const auto result=canonical_effect_controls::process(0x504b8,r,original,writes);switch(result.status){case Status::applied:return true;case Status::missingWord:status=canonical_release::Status::missingWord;break;case Status::capacity:status=canonical_release::Status::capacity;break;case Status::invalidAddress:status=canonical_release::Status::invalidAddress;break;case Status::unsupportedAddressing:status=canonical_release::Status::unsupportedAddressing;break;default:status=canonical_release::Status::invalidInput;break;}return false;}
 void bipolarTail()noexcept {r.x0=0x400000;r.a=shift(wrap(r.a-I(r.x0)*q),1);}
 bool lookup(unsigned base,unsigned multiplier)noexcept {r.a=wrap(I(base)*q+I(r.y0)*multiplier);return primitive(0x1a8);}
 bool pitch(bool second)noexcept {
  r.x0=0x700000;r.x1=0x100000;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;if(r.a<I(r.x1)*q)r.a=I(r.x1)*q;r.x0=0x400000;r.b=0;r.a=wrap(r.a-I(r.x0)*q);r.x0=0xc0000;
  while(r.a>=I(r.x0)*q){r.a=wrap(r.a-I(r.x0)*q);r.b=wrap(r.b+I(r.x0)*q);}while(r.a<0){r.a=wrap(r.a+I(r.x0)*q);r.b=wrap(r.b-I(r.x0)*q);}r.x0=0x59280;r.a=dsp_lab::runtime::detail::floorShiftI64<16>(r.a);r.a=wrap(r.a+I(r.x0)*q);r.r[5]=bits(transfer(r.a));r.a=dsp_lab::runtime::detail::floorShiftI64<1>(lslWord(r.a));r.x0=get(Space::y,r.r[5]);step(5,1);r.x1=word(unsigned(std::uint64_t(r.a)&0xffffffu));const auto first=r.x0;r.x0=get(Space::y,r.r[5]);r.b=wrap(r.b+dsp_lab::runtime::interpolateSigned24Accumulator(first,r.x0,r.x1));r.b=shift(r.b,1);put(at(1,second?-3:-4),transfer(r.b));return good();
 }
 bool wave(bool second)noexcept {
  r.b=r.a;r.x0=0xffff;r.a=andWord(r.a,bits(r.x0));const bool fractional=((std::uint64_t(r.a)>>24)&0xffffffu)!=0;r.x0=get(second?Space::y:Space::x,at(second?4:1,0x11));if(fractional)r.b=I(r.x0)*q;r.a=I(r.y0)*q;if(second)sy(at(4,0x11),transfer(r.b));else put(at(1,0x11),transfer(r.b));r.a=wrap(0x40002*q+512*I(r.y0));r.x0=0x40082;r.a=wrap(I(std::uint64_t(r.a)&~(std::uint64_t(1)<<24)));const bool outside=r.a>I(r.x0)*q;r.x0=0x40002;if(outside)r.a=I(r.x0)*q;r.r[2]=bits(transfer(r.a));r.b=shift(0x40000*q,4);r.a=I(get(Space::y,r.r[2]))*q;step(2,1);r.a=wrap(r.a+r.b);r.x0=get(Space::y,r.r[2]);if(second){sy(at(4,5),r.x0);sy(at(4,4),transfer(r.a));}else{put(at(1,5),r.x0);put(at(1,4),transfer(r.a));}return good();
 }
 bool volume(bool expression)noexcept {
  r.b=I(get(Space::y,0x481a6))*q;if(!expression&&r.b){r.b=0x5049b*q;return good();}if(expression){r.x0=0x7f0000;if(r.b)r.a=I(r.x0)*q;}r.b=I(get(Space::y,at(4,0x2a)))*q;put(0x482c6,word(r.r[1]));if(!r.b)return good();r.b=I(x(0x48101))*q;if(!r.b)return good();put(at(1,expression?0x29:0x28),transfer(r.a));return coefficients();
 }
 bool run(unsigned entry)noexcept {
  switch(entry){
  case 0x4fbb7:{
   put(0x47b4f,r.y0);if(!primitive(0x1bd))return false;r.a=I(transfer(r.a))*q;r.a=dsp_lab::runtime::detail::floorShiftI64<1>(r.a);
   r.b=I(get(Space::y,at(4,0xf)))*q;put(0x482c6,word(r.r[1]));
   if(r.b){r.x0=transfer(r.a);r.a=wrap(I(0x46a7a)*q+I(r.x0)*16);if(!primitive(0x1a8))return false;}
   r.x0=x(at(1,-7));const bool positive=r.a>0;r.y0=transfer(r.a);r.a=I(get(Space::y,at(4,-7)))*q;if(positive)r.a=I(r.x0)*q;
   r.x0=transfer(r.a);r.a=2*I(r.y0)*r.x0;put(at(1,-10),transfer(r.a));return good();
  }
  case 0x519b0:return good();case 0x519b5:r.b=I(get(Space::y,0x481a6))*q;if(r.b){r.b=0x519b6*q;return good();}put(0x482c6,word(r.r[1]));put(r.r[2],transfer(r.a));return good();
  case 0x5049a:return volume(false);case 0x504a5:return volume(true);
  case 0x504ed:r.x0=get(Space::y,at(4,0x2b));if(bits(r.x0)&1u){r.b=I(get(Space::y,0x481a6))*q;if(r.b){r.b=0x504f1*q;return good();}}if(!primitive(0x1b4))return false;r.y0=word(bits(transfer(r.a))&~1u);sy(at(4,0x2b),r.y0);return good();
  case 0x4fbb0:if(!lookup(0x46a88,16))return false;put(at(1,-12),transfer(r.a));return good();
  case 0x4fb9b:r.y1=transfer(r.a);bipolarTail();put(at(1,0x10),transfer(r.a));r.a=wrap(0x46a7f*q+16*I(r.y1));if(!primitive(0x1a8))return false;sy(at(4,-10),transfer(r.a));return good();
  case 0x4fc50:case 0x4fc53:case 0x4fc5f:case 0x4fc62:if(!primitive(0x1b9))return false;if(entry==0x4fc50||entry==0x4fc5f)put(at(1,entry==0x4fc50?1:6),transfer(r.a));else sy(at(4,entry==0x4fc53?1:6),transfer(r.a));return good();
  case 0x4fd06:return wave(false);case 0x4fd21:return wave(true);case 0x4fbea:return pitch(false);case 0x4fc0b:return pitch(true);
  case 0x4fc2c:case 0x4fc33:if(!primitive(0x1b4))return false;r.x0=0x400000;r.a=dsp_lab::runtime::detail::floorShiftI64<3>(wrap(r.a-I(r.x0)*q));sy(at(4,entry==0x4fc2c?-4:-3),transfer(r.a));return good();
  case 0x4fc86:if(!primitive(0x1bd))return false;r.y0=transfer(r.a);sy(at(4,-12),r.y0);if(!lookup(0x46ab7,8))return false;put(at(1,10),transfer(r.a));return good();
  case 0x4fc97:sy(at(4,-2),transfer(r.a));return good();
  case 0x4fc3a:if(!primitive(0x1bd))return false;r.y0=transfer(r.a);if(!lookup(0x46a91,32))return false;sy(at(4,2),transfer(r.a));return good();
  case 0x4fc8e:if(!primitive(0x1c2))return false;sy(at(4,10),transfer(r.a));return good();
  default:status=canonical_release::Status::invalidInput;return false;}
 }
};
}
// Ordinary raw0..31 actual receiver targets. Raw0's NOP was already complete in
// canonical CB4; other endpoints retain full returned R/M/N/data/A/B. Reads use
// actual live tables and histories. Native interpolation/volume owners retain
// their existing arithmetic boundaries. No default receiver, table or scratch
// is fabricated. Ordinary scaling/convergent rounding and actual input State
// are required; flags/stack/event timing remain with the executing caller.
// Fixed caller-owned storage, atomic register/journal publication, no allocation.
template<class Read,class Writes=Journal>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 if(!supports(entry))return {Status::invalidInput,entry};for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return {Status::invalidInput,entry};if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput,entry};auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next};if(!visit.run(entry))return {canonical_program_lifecycle::detail::convert(visit.status),0};registers=next;writes=pending;return {};
}
namespace adapter {struct Bank {template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes)const noexcept{return canonical_ordinary_controls::supports(entry)&&bool(canonical_ordinary_controls::process(entry,r,read,writes));}};}
using ReceiverCalls=adapter::Bank;
}

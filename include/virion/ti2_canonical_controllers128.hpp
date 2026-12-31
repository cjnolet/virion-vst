#pragma once
#include "ti2_canonical_controllers64.hpp"
#include "ti2_canonical_ordinary96_controls.hpp"
#include "ti2_canonical_control_modes.hpp"
namespace virion::ti2::canonical_controllers128 {
using namespace canonical_voice_initialization;
inline constexpr std::array<unsigned,64> targets{{0x519b0,0x519b0,0x51834,0x5182d,0x51828,0x51840,0x51849,0x4f79e,0x4f7a2,0x4f7ae,0x4f7b3,0x4fd3c,0x4fd42,0x4f7bc,0x519b0,0x51806,0x53214,0x5185a,0x4f761,0x4f799,0x50e3f,0x4f7b7,0x519b0,0x519b0,0x519b0,0x51afb,0x4fc48,0x4fc4b,0x4fbce,0x519b0,0x4fedf,0x4feef,0x4fed0,0x4ff59,0x4fc6b,0x4fd72,0x4fde7,0x519b0,0x4f3b9,0x5143e,0x519b0,0x4fac1,0x4fad5,0x4fadb,0x4fafc,0x50998,0x5099f,0x4fc59,0x4fc5c,0x4fc68,0x4fc94,0x519b0,0x519b0,0x519b0,0x4feff,0x4ff02,0x4ff0f,0x4ff12,0x505ab,0x519b0,0x504f7,0x504fa,0x519af,0x519af}};
inline constexpr bool supports(unsigned entry)noexcept{for(unsigned target:targets)if(target==entry)return true;return entry==0x4f6e7||entry==0x56127;}
template<class Read,class Writes,class Calls>class Machine:public canonical_controllers64::Machine<Read,Writes,Calls>{
 using Base=canonical_controllers64::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::high;using Base::low;using Base::wrap;using Base::q;using Base::good;using Base::issue;using Base::absorb;
 Machine(const Read&read,Writes&writes,Registers&r,Calls&calls):Base{read,writes,r,calls}{}
 static I half(I a)noexcept{return dsp_lab::runtime::detail::floorShiftI64<1>(a);}
 static I lsl(I a)noexcept{return canonical_ordinary_controls::detail::Visit<Read,Writes>::lslWord(a);}
 static I mask(I a,unsigned m)noexcept{return dsp_lab::sign_extend((std::uint64_t(a)&0xff000000ffffffULL)|(std::uint64_t(unsigned(std::uint64_t(a)>>24)&m)<<24),56);}
 void status(canonical_clock::Status s,unsigned entry)noexcept{using S=canonical_clock::Status;if(s!=S::applied)issue={s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedCall||s==S::missingStack?Status::unsupportedCall:Status::invalidInput,entry};}
 void clock(unsigned entry)noexcept{if(good())status(canonical_clock::process(entry,r,this->original,this->writes),entry);}
 void mode(unsigned entry)noexcept{if(!good())return;const auto actual=[&](unsigned target,Registers&state,const auto&read,auto&writes){return this->calls(target,state,read,writes)==Status::applied?canonical_clock::Status::applied:canonical_clock::Status::unsupportedCall;};status(canonical_control_modes::process(entry,r,this->original,this->writes,actual),entry);}
 void helper96(unsigned entry)noexcept{if(good())status(canonical_ordinary96_controls::process(entry,r,this->original,this->writes),entry);}
 void curve(unsigned entry)noexcept{clock(entry);}
 void clockRatio()noexcept {
  Base::advance(1);Base::advance(4);mode(0x53217);if(!good())return;r.y1=wave_cache::transfer(r.a);r.a=q;const auto divided=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffULL,false,false,false},r.y1,24);if(!divided){issue={Status::invalidInput,0x4f6e7};return;}r.a=dsp_lab::sign_extend(divided->accumulator,56);sy(at(4,-0x24),r.y1);put(at(1,-0x23),low(r.a));clockBasis();
 }
 void clockBasis()noexcept {
  r.b=I(y(at(4,-0x24)))*q;r.r[2]=0x56148;r.n[2]=3;if(!r.b||!good())return;bool found=false;for(unsigned row=0;row<22&&good();++row){r.a=I(get(r.r[2]))*q;step(2,int(r.n[2]));if(r.a==r.b){found=true;break;}}if(!found){if(good())issue={Status::invalidInput,0x56127};return;}step(2,-1);r.x0=get(r.r[2]);step(2,-1);r.x1=get(r.r[2]);r.y1=get(0x53eb7);r.y0=get(0x53eb8);r.a=wrap(2*I(bits(r.x0))*bits(r.y0));r.a=wrap(dsp_lab::runtime::detail::floorShiftI64<24>(r.a)+2*I(r.x1)*bits(r.y0));r.a=wrap(r.a+2*I(r.y1)*bits(r.x0));r.a=wrap(dsp_lab::runtime::detail::floorShiftI64<24>(r.a)+2*I(r.x1)*r.y1);r.r[0]=at(1,-0x22);r.x0=-0x800000;r.b=r.a;r.a=I(low(r.a))*q;r.a=wrap(r.a+I(r.x0)*q);put(at(0,1),high(r.a));r.b=half(lsl(r.b));r.y0=y(at(4,-0x24));r.x0=low(r.b);r.a=wrap(I(r.y0)*q-2*I(r.y0)*r.x0);put(at(1,-0x24),wave_cache::transfer(r.a));
 }
 void destination()noexcept {
  r.b=I(y(at(4,0xe)))*q;if(r.b==I(0x40000)*q){r.x0=get(at(1,0xe));sy(at(4,0x10),r.x0);r.x0=0;for(int field:{-5,8}){put(at(1,field),r.x0);sy(at(4,field),r.x0);}return;}
  if(r.b>0){r.y1=get(at(1,0xe));r.b=I(y(at(4,0xe)))*q;r.a=0;r.x1=0x20000;r.x0=0;if(r.b<=I(r.x1)*q)r.a=I(r.y1)*q;put(at(1,-5),r.x0);put(at(1,8),wave_cache::transfer(r.a));r.a=0;if(r.b>=I(r.x1)*q)r.a=I(r.y1)*q;sy(at(4,-5),r.x0);sy(at(4,8),wave_cache::transfer(r.a));sy(at(4,0x10),r.x0);return;}
  r.a=half(I(get(at(1,0xe)))*q);r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);this->remap1BD();r.y0=wave_cache::transfer(r.a);r.a=wrap(I(0x46a91)*q+32*I(r.y0));if(!this->interpolate())return;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.x1=-0x10000;r.b=I(y(at(4,0xe)))*q;r.y1=wave_cache::transfer(r.a);r.a=0;r.x0=0;if(r.b<=I(r.x1)*q)r.a=I(r.y1)*q;put(at(1,8),r.x0);put(at(1,-5),wave_cache::transfer(r.a));r.a=0;if(r.b>=I(r.x1)*q)r.a=I(r.y1)*q;sy(at(4,8),r.x0);sy(at(4,-5),wave_cache::transfer(r.a));sy(at(4,0x10),r.x0);
 }
 void fmSource()noexcept{for(unsigned pass=0;pass<2&&good();++pass){r.y0=wave_cache::transfer(r.a);r.a=wrap(I(0x46abc)*q+256*I(r.y0));r.x1=0x46ac0;const bool highSource=r.a>=I(r.x1)*q;r.r[2]=bits(wave_cache::transfer(r.a));if(!highSource){r.x0=get(r.r[2]);r.a=0;put(at(1,9),r.x0);sy(at(4,9),wave_cache::transfer(r.a));return;}r.a=I(r.y0)*q;r.x1=0x40000;r.a=wrap(r.a-I(r.x1)*q);r.x0=0x6bf;put(at(1,9),r.x0);r.y0=wave_cache::transfer(r.a);r.a=wrap(I(0x51f8c)*q+256*I(r.y0));r.x0=0x51f8e;const bool outside=r.a>I(r.x0)*q;r.r[2]=bits(wave_cache::transfer(r.a));if(outside){r.a=0;continue;}r.x0=y(r.r[2]);sy(at(4,9),r.x0);return;}if(good())issue={Status::invalidInput,0x4fc6b};}
 void thirdPitch()noexcept{
  r.x0=0x700000;r.x1=0x100000;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;if(r.a<I(r.x1)*q)r.a=I(r.x1)*q;r.x0=0x400000;r.b=0;r.a=wrap(r.a-I(r.x0)*q);r.x0=0xc0000;for(unsigned guard=0;guard<9;++guard){if(r.a<I(r.x0)*q)break;r.a=wrap(r.a-I(r.x0)*q);r.b=wrap(r.b+I(r.x0)*q);}for(unsigned guard=0;guard<9;++guard){if(r.a>=0)break;r.a=wrap(r.a+I(r.x0)*q);r.b=wrap(r.b-I(r.x0)*q);}r.x0=0x59280;r.a=dsp_lab::runtime::detail::floorShiftI64<16>(r.a);r.a=wrap(r.a+I(r.x0)*q);r.r[5]=bits(wave_cache::transfer(r.a));r.a=half(lsl(r.a));r.x0=y(r.r[5]);step(5,1);r.b=wrap(r.b+I(r.x0)*q);r.x1=low(r.a);r.b=wrap(r.b-2*I(r.x1)*r.x0);r.x0=y(r.r[5]);r.b=wrap(r.b+2*I(r.x1)*r.x0);this->leftB(1);put(at(1,-0xe),wave_cache::transfer(r.b));
 }
 bool call(unsigned entry)noexcept{
  if(!good())return false;switch(entry){
  case 0x519af:case 0x519b0:return true; // Authenticated NOP/NOP/RTS aliases.
  case 0x51828:case 0x51806:case 0x53214:Base::remaining(entry);break;
  case 0x51afb:case 0x5143e:mode(entry);break;
  case 0x5182d:r.a=dsp_lab::runtime::detail::floorShiftI64<16>(r.a);r.a=mask(r.a,7);put(at(1,0x96),wave_cache::transfer(r.a));break;
  case 0x51834:r.a=mask(r.a,0xff0000);r.x0=2;if(!r.a)r.a=wrap(r.a+I(r.x0)*q);r.a=dsp_lab::sign_extend(std::uint64_t(r.a)|(std::uint64_t(1)<<24),56);put(at(1,0x9f),wave_cache::transfer(r.a));break;
  case 0x51840:r.y1=stored(bits(get(at(1,0x9f)))|1u);put(at(1,0x9f),r.y1);sy(at(4,0x9f),wave_cache::transfer(r.a));break;
  case 0x51849:r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);r.x0=-0x800000;put(at(1,0xa0),wave_cache::transfer(r.a));r.a=wrap(-(r.a+I(r.x0)*q));r.y1=stored(bits(get(at(1,0x9f)))|1u);put(at(1,0x9f),r.y1);sy(at(4,0xa0),wave_cache::transfer(r.a));break;
  case 0x5185a:r.x0=0x10000;if(!r.a)r.a=I(r.x0)*q;r.y0=wave_cache::transfer(r.a);mode(0x53217);this->leftA(6);r.y1=stored(bits(get(at(1,0x9f)))|1u);put(at(1,0x9f),r.y1);sy(at(4,0x9c),wave_cache::transfer(r.a));break;
  case 0x4f79e:r.n[1]=r.n[4]=0x10;helper96(0x4f669);break;
  case 0x4f7a2:r.b=0;r.r[5]=0x63;r.n[5]=0x32;r.a=I(get(0x49236))*q;{const unsigned count=bits(high(r.a));if(count>55){issue={Status::invalidInput,entry};break;}for(unsigned row=0;row<count&&good();++row){sy(r.r[5],wave_cache::transfer(r.b));Base::advance(5);}}r.n[1]=r.n[4]=0x10;Base::remaining(0x4f687);break;
  case 0x4f7ae:r.n[1]=r.n[4]=0x10;Base::flag(18);break;
  case 0x4f7b3:r.n[1]=r.n[4]=0x10;r.x0=0x2aaaaa;r.a=wrap(2*I(r.y0)*r.x0);Base::advance(4);sy(at(4,-0x23),wave_cache::transfer(r.a));break;
  case 0x4f7bc:Base::helper32(0x2e7);r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);put(at(1,-0x28),wave_cache::transfer(r.a));break;
  case 0x4f761:r.n[1]=r.n[4]=0;clockRatio();break;case 0x4f799:r.n[1]=r.n[4]=8;clockRatio();break;case 0x4f7b7:r.n[1]=r.n[4]=0x10;clockRatio();break;
  case 0x4f6e7:clockRatio();break;case 0x56127:clockBasis();break;
  case 0x50e3f:mode(0x53217);put(at(1,0x6a),wave_cache::transfer(r.a));sy(at(4,0x6f),stored(r.r[1]));break;
  case 0x4fd3c:r.a=wrap(r.a-I(0x20000)*q);sy(at(4,0xe),wave_cache::transfer(r.a));destination();break;
  case 0x4fd42:put(at(1,0xe),wave_cache::transfer(r.a));destination();break;
  case 0x4fc48:this->bipolar1B5();put(at(1,-7),wave_cache::transfer(r.a));break;
  case 0x4fc4b:this->bipolar1B5();r.a=wrap(-r.a);sy(at(4,-7),wave_cache::transfer(r.a));break;
  case 0x4fbce:sy(at(4,0xf),wave_cache::transfer(r.a));break;
  case 0x4fedf:case 0x4feef:r.b=I(entry==0x4fedf?get(at(1,0x18)):y(at(4,0x18)))*q;if(r.b<0)r.b=wrap(-r.b);if(!r.a)r.b=wrap(-r.b);if(entry==0x4fedf)put(at(1,0x18),wave_cache::transfer(r.b));else sy(at(4,0x18),wave_cache::transfer(r.b));break;
  case 0x4fed0:sy(at(4,0x16),wave_cache::transfer(r.a));r.y0=get(at(1,0x16));r.a=I(r.y0)*q;Base::helper32(0x4fec6);break;
  case 0x4ff59:sy(at(4,0x22),wave_cache::transfer(r.a));break;case 0x4fc6b:fmSource();break;
  case 0x4fd72:put(at(1,0xf),wave_cache::transfer(r.a));break;
  case 0x4fde7:absorb(canonical_effect_controls::process(0x244,r,this->original,this->writes),entry);put(at(1,0x12),wave_cache::transfer(r.a));break;
  case 0x4f3b9:{const bool changed=r.a!=0;r.x0=0x10000;if(changed)r.a=wrap(r.a-I(r.x0)*q);sy(at(4,0x32),wave_cache::transfer(r.a));if(!changed)break;r.y0=wave_cache::transfer(r.a);r.a=wrap(I(0x51f8c)*q+256*I(r.y0));r.x0=0x51f8e;const bool outside=r.a>I(r.x0)*q;r.r[2]=bits(wave_cache::transfer(r.a));r.a=I(y(r.r[2]))*q;if(outside)r.a=0;sy(at(4,0x32),wave_cache::transfer(r.a));break;}
  case 0x4fac1:put(at(1,-0xf),wave_cache::transfer(r.a));r.x0=0x40000;r.a=wrap(r.a-I(r.x0)*q);if(r.a<0)break;r.y0=wave_cache::transfer(r.a);r.a=wrap(I(0x40002)*q+512*I(r.y0));r.x0=0x40084;r.a=mask(r.a,0xfffffe);r.b=I(0x40000)*q;this->leftB(4);{const bool outside=r.a>=I(r.x0)*q;r.r[2]=bits(wave_cache::transfer(r.a));if(outside)break;}r.a=I(y(r.r[2]))*q;step(2,1);r.x0=y(r.r[2]);r.a=wrap(r.a+r.b);sy(at(4,-0xd),r.x0);put(at(1,-0xd),wave_cache::transfer(r.a));break;
  case 0x4fad5:r.x0=0x65a1cb;r.a=wrap(2*I(r.y0)*r.x0);sy(at(4,-0xf),wave_cache::transfer(r.a));break;
  case 0x4fadb:thirdPitch();break;
  case 0x4fafc:r.a=wrap(I(0x46a7f)*q+16*I(r.y0));if(this->interpolate())sy(at(4,-0xe),wave_cache::transfer(r.a));break;
  case 0x50998:case 0x5099f:r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.b=half(r.a);r.a=wrap(r.a+r.b);r.x0=entry==0x50998?0x90000:0x510000;r.a=wrap(r.a+I(r.x0)*q);if(entry==0x50998)put(at(1,0x38),wave_cache::transfer(r.a));else sy(at(4,0x38),wave_cache::transfer(r.a));break;
  case 0x4fc59:case 0x4fc5c:case 0x4fc68:case 0x504f7:case 0x504fa:this->remap1BD();this->bipolar1B5();if(entry==0x4fc59)put(at(1,3),wave_cache::transfer(r.a));else if(entry==0x4fc5c)sy(at(4,3),wave_cache::transfer(r.a));else if(entry==0x4fc68)sy(at(4,7),wave_cache::transfer(r.a));else if(entry==0x504f7)put(at(1,0x2c),wave_cache::transfer(r.a));else sy(at(4,0x2c),wave_cache::transfer(r.a));break;
  case 0x4fc94:case 0x4ff0f:case 0x4ff12:clock(0x1c2);if(entry==0x4fc94)sy(at(4,0xb),wave_cache::transfer(r.a));else if(entry==0x4ff0f)put(at(1,0x1c),wave_cache::transfer(r.a));else sy(at(4,0x1c),wave_cache::transfer(r.a));break;
  case 0x4feff:case 0x4ff02:clock(0x1c7);if(entry==0x4feff)put(at(1,0x19),wave_cache::transfer(r.a));else sy(at(4,0x19),wave_cache::transfer(r.a));break;
  case 0x505ab:this->remap1BD();this->bipolar1B5();r.r[2]=0xb43;r.y0=wave_cache::transfer(r.a);{const bool negative=r.a<0;r.a=I(get(r.r[2]))*q;r.b=I(y(r.r[2]))*q;step(2,1);r.x1=get(r.r[2]);r.x0=y(r.r[2]);step(2,1);if(!negative){r.x1=get(r.r[2]);r.x0=y(r.r[2]);}r.a=wrap(r.a+2*I(r.x1)*r.y0);r.b=wrap(r.b+2*I(r.y0)*r.x0);}put(at(1,0x30),wave_cache::transfer(r.a));put(at(1,0x31),wave_cache::transfer(r.b));break;
  default:return Base::call(entry);
  }return good();
 }
};
// Actual raw128..191 controllers; borrowed complete owners remain authoritative.
// Calls is value-owned and commits together with State and pending RAM. All
// current tables, histories, physical context and executing modifiers are inputs;
// no projected-return inference, successful missing work or allocation exists.
template<class Read,class Writes,class Calls>Result process(unsigned entry,Registers&registers,const Read&read,Writes&writes,Calls&calls)noexcept {
 if(!supports(entry))return {Status::unsupportedEntry,entry};for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return {Status::invalidInput,entry};if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput,entry};auto next=registers;auto pending=writes;auto actual=calls;Machine<Read,Writes,Calls>machine{read,pending,next,actual};machine.call(entry);const auto result=machine.result();if(!result)return result;registers=next;writes=pending;calls=actual;return result;
}
template<class Read,class Writes=Journal>Result process(unsigned entry,Registers&r,const Read&read,Writes&writes)noexcept {Reject calls;return canonical_controllers128::process(entry,r,read,writes,calls);}
namespace adapter{struct Bank{template<class Read,class Writes>bool operator()(unsigned entry,Registers&r,const Read&read,Writes&writes)const noexcept{return supports(entry)&&bool(canonical_controllers128::process(entry,r,read,writes));}};}
using ReceiverCalls=adapter::Bank;
}

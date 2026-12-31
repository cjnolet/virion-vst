#pragma once
#include "ti2_canonical_remaining_controls.hpp"
#include "ti2_canonical_effect_controls.hpp"
namespace virion::ti2::canonical_ordinary32_controls {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Status=canonical_clock::Status;
inline constexpr bool supports(unsigned entry)noexcept {
 switch(entry){case 0x519b0:case 0x4fc9a:case 0x4fca2:case 0x4fcc1:case 0x4fcb8:case 0x4fced:case 0x4fe8d:case 0x4fe92:case 0x4fec3:case 0x4fec6:case 0x4fed3:case 0x4fed9:case 0x4fee7:case 0x4fef7:case 0x4ff0b:case 0x4ff0d:case 0x4ff18:case 0x5040f:case 0x4ff1b:case 0x4ff31:case 0x4ff5c:case 0x4f400:case 0x4f40c:case 0x4f43f:case 0x4f447:case 0x4f451:case 0x4f49d:case 0x4f4a5:case 0x4f4a8:case 0x4f4b4:case 0x4f4b8:case 0x2e7:case 0x2f1:case 0x4ff9f:case 0x4ff46:case 0x4f469:case 0x4f48b:case 0x4f4bc:case 0x5042a:case 0x4f8cb:return true;default:return false;}
}
namespace detail {
using namespace canonical_clock::detail;
template<class Read,class Journal>struct Machine {
 Registers& r;IO<Read,Journal>& io;
 unsigned at(unsigned index,int offset)noexcept{const auto a=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],offset,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!a){io.status=Status::invalidAddress;return 0;}return *a;}
 void step(unsigned i,int n)noexcept{r.r[i]=at(i,n);}
 Word x(unsigned a)noexcept{return io.get(Space::x,a);}Word y(unsigned a)noexcept{return io.get(Space::y,a);}
 void put(unsigned a,Word v)noexcept{io.put(Space::x,a,v);}void sy(unsigned a,Word v)noexcept{io.put(Space::y,a,v);}
 bool good()const noexcept{return io.status==Status::applied;}
 bool primitive(unsigned entry)noexcept {if(!good())return false;return canonical_clock::detail::execute(entry,r,io,canonical_clock::RejectCalls{});}
 bool curve(bool centered)noexcept {if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto result=canonical_effect_controls::process(centered?0x244:0x233,r,read,io.writes);if(!result){using S=canonical_effect_controls::Status;io.status=result.status==S::capacity?Status::capacity:result.status==S::missingWord?Status::missingWord:result.status==S::invalidAddress||result.status==S::unsupportedAddressing?Status::invalidAddress:result.status==S::unsupportedCall?Status::unsupportedCall:Status::invalidInput;}return good();}
 bool sustain()noexcept {return primitive(0x238);}
 bool gate(unsigned actualReturn)noexcept {r.b=I(y(0x481a6))*unit;if(r.b){r.b=I(actualReturn)*unit;return false;}return good();}
 bool remaining(unsigned entry)noexcept {if(!good())return false;const auto read=[&](Space s,unsigned a){return io.read(s,a);};const auto status=canonical_remaining_controls::process(entry,r,read,io.writes);if(status!=Status::applied)io.status=status;return good();}
 bool call(unsigned entry)noexcept {
  if(!good())return false;
  switch(entry){
  case 0x519b0:return true; // Authenticated NOP/RTS body for raw32/38.
  case 0x2e7:case 0x2f1:if(!primitive(0x1b9))return false;r.a=wrap(I(0x4696d)*unit+64*I(r.y0));if(entry==0x2f1)r.a=wrap(r.a+8*I(r.y0));if(!primitive(0x1a8))return false;r.y0=transfer(r.a);r.x0=x(0x484b5);r.a=shift(wrap(2*I(r.y0)*r.x0),1);break;
  case 0x4f400:r.y0=transfer(r.a);r.a=wrap(I(0x4694c)*unit+64*I(r.y0));if(!primitive(0x1a8))return false;r.y0=transfer(r.a);r.x0=x(0x484b5);r.a=wrap(2*I(r.y0)*r.x0);r.a=shift(r.a,1);put(at(1,-0x40),transfer(r.a));put(0x481aa,r.y0);break;
  case 0x4f40c:r.x0=0x7fffff;{const bool zero=r.a==0;if(zero)r.a=I(r.x0)*unit;if(!zero){if(!call(0x2e7))return false;r.a=half(r.a);r.x0=transfer(r.a);r.b=half(wrap(-2*I(r.y0)*r.x0));r.a=wrap(r.a-r.b);}}put(at(1,-0x3a),transfer(r.a));put(0x481aa,transfer(r.a));break;
  case 0x4f4a5:if(!call(0x4f4bc))return false;[[fallthrough]];
  case 0x4f43f:if(!call(0x2e7))return false;r.a=wrap(-r.a);put(at(1,-0x3f),transfer(r.a));put(0x481aa,transfer(r.a));break;
  case 0x4f4b8:sy(at(4,0x94),transfer(r.a));if(!call(0x4f4bc))return false;[[fallthrough]];
  case 0x4f49d:if(!call(0x2e7))return false;r.a=wrap(-r.a);put(at(1,-0x3c),transfer(r.a));put(0x481aa,transfer(r.a));break;
  case 0x4f4bc:step(1,6);step(4,6);break;
  case 0x4f4a8:r.a=wrap(r.a+132096*I(r.y0));r.x0=0x100;r.a=wrap(r.a+I(r.x0)*unit);put(0x481aa,r.x0);r.y1=raw(r.r[1]);sy(at(4,-0x39),transfer(r.a));if(!call(0x4f4bc))return false;r.r[0]=0x53;r.r[5]=0x50;return call(0x4f469);
  case 0x4f447:if(!curve(true))return false;r.x0=0x100;r.a=wrap(r.a+I(r.x0)*unit);put(0x481aa,r.x0);r.r[0]=0x50;sy(at(4,-0x3f),transfer(r.a));r.r[5]=r.r[0];r.y1=raw(r.r[1]);return call(0x4f469);
  case 0x4f4b4:put(at(1,0x94),transfer(r.a));if(!call(0x4f4bc))return false;[[fallthrough]];
  case 0x4f451:{r.x0=0x400000;const bool negative=r.a<I(r.x0)*unit,positive=r.a>I(r.x0)*unit;r.a=wrap(r.a-I(r.x0)*unit);put(0x481aa,r.x0);if(negative){r.a=wrap(r.a+I(r.x0)*unit);r.x1=0x100;r.a=shift(r.a,1);sy(at(4,-0x3e),r.x1);r.y0=transfer(r.a);if(!call(0x2f1))return false;r.a=half(wrap(-r.a));}else if(positive){r.a=wrap(r.a-I(r.x0)*unit);r.a=shift(r.a,1);r.a=wrap(-r.a);r.x1=0x7f0000;sy(at(4,-0x3e),r.x1);r.y0=transfer(r.a);if(!call(0x2f1))return false;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);}put(at(1,-0x3e),transfer(r.a));return call(0x4f48b);}
  case 0x4f48b:if(!gate(0x4f48c))return good();r.a=I(x(at(1,-0x3e)))*unit;put(0xb18,transfer(r.a));r.b=I(0x800)*unit;if(r.a>0){r.b=wrap(-r.b);r.b=shift(r.b,1);}r.x0=y(at(4,-0x3e));sy(0xb18,r.x0);put(0xb16,transfer(r.b));r.x0=y(at(4,-0x3f));sy(0xb16,r.x0);break;
  case 0x4f469:if(!gate(0x4f46a))return good();if(!call(0x4f48b))return false;r.b=wrap(I(x(0x55fe4))*unit+I(0x201)*unit);put(0x55fe4,transfer(r.b));r.n[0]=0x32;r.n[5]=r.n[0];r.r[2]=at(1,-0x3e);r.x1=raw(r.r[2]);r.a=I(r.y1)*unit;for(unsigned guard=0;guard<56&&good();++guard){r.b=I(raw(r.r[5]))*unit;if(r.b==I(0xb0e)*unit)return good();r.x0=x(at(5,0x2c));r.b=I(x(at(0,1)))*unit;if(r.a==I(r.x0)*unit){r.x0=0xb16;if(r.b==I(r.x1)*unit)put(at(0,1),r.x0);else {r.y0=0xb19;if(r.b>=I(r.x0)*unit&&r.b<=I(r.y0)*unit)put(at(0,1),r.x0);}}step(0,raw(r.n[0]));step(5,raw(r.n[5]));}if(good())io.status=Status::invalidInput;break;
  case 0x4fe8d:if(!sustain())return false;r.a=dsp_lab::runtime::detail::floorShiftI64<3>(r.a);put(at(1,0x13),transfer(r.a));break;
  case 0x4fe92:sy(at(4,0x13),transfer(r.a));break;
  case 0x4fec3:put(at(1,0x14),transfer(r.a));r.y0=x(at(1,0x16));r.a=I(r.y0)*unit;[[fallthrough]];
  case 0x4fec6:put(at(1,0x16),r.y0);r.b=I(y(at(4,0x16)))*unit;if(r.b){if(!primitive(0x1c2))return false;r.x0=x(at(1,0x14));r.a=wrap(r.a+I(r.x0)*unit);}put(at(1,0x15),transfer(r.a));break;
  case 0x4fed3:case 0x4fed9:if(entry==0x4fed3){put(at(1,0x17),r.y0);r.r[5]=0x45c94;}else{sy(at(4,0x17),r.y0);r.r[5]=0x45c92;}if(!call(0x4ff9f))return false;sy(at(4,entry==0x4fed3?0x14:0x15),r.x1);break;
  case 0x4fee7:case 0x4fef7:if(!primitive(0x1d1))return false;r.a=wrap(r.a+unit);r.b=I(entry==0x4fee7?x(at(1,0x18)):y(at(4,0x18)))*unit;if(r.b<0)r.a=wrap(-r.a);io.put(entry==0x4fee7?Space::x:Space::y,at(entry==0x4fee7?1:4,0x18),transfer(r.a));break;
  case 0x4ff0b:case 0x4ff0d:io.put(entry==0x4ff0b?Space::x:Space::y,at(entry==0x4ff0b?1:4,0x1b),transfer(r.a));break;
  case 0x4ff18:if(!primitive(0x1c7))return false;put(at(1,0x1e),transfer(r.a));break;
  case 0x5040f:return remaining(entry);
  case 0x4ff1b:r.a=wrap(I(0x46adc)*unit+256*I(r.y0));r.x0=0x46ae3;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;sy(at(4,0x1d),r.y0);r.r[0]=bits(transfer(r.a));r.a=I(x(at(1,0x1f)))*unit;r.x1=y(r.r[0]);if(r.a==I(r.x1)*unit)return good();put(at(1,0x1f),r.x1);r.x0=y(at(0,8));sy(at(4,0x1f),r.x0);if(!call(0x4ff46))return false;return remaining(0x4ff73);
  case 0x4ff31:r.a=wrap(I(0x46aec)*unit+256*I(r.y0));r.x0=0x46aef;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.r[0]=bits(transfer(r.a));r.a=I(x(at(1,0x21)))*unit;r.x1=y(r.r[0]);if(r.a==I(r.x1)*unit)return good();put(at(1,0x21),r.x1);r.x0=y(at(0,4));sy(at(4,0x21),r.x0);return remaining(0x4ff8a);
  case 0x4ff46:r.a=I(y(at(4,0x1f)))*unit;r.x0=0x46afd;r.x1=0x46b0f;r.b=I(x(at(1,0x20)))*unit;if(r.b==I(0xac5)*unit){if(r.a==I(r.x0)*unit)r.a=I(r.x1)*unit;}else if(r.a==I(r.x1)*unit)r.a=I(r.x0)*unit;sy(at(4,0x1f),transfer(r.a));break;
  case 0x4ff5c:r.a=I(256)*r.y0;r.x0=3;r.a=I(raw(bits(high(r.a))&bits(r.x0)))*unit;r.y1=0x46ad0;r.a=wrap(r.a+I(r.y1)*unit);r.r[0]=bits(transfer(r.a));r.a=I(x(at(1,0x20)))*unit;r.x0=y(r.r[0]);if(r.a==I(r.x0)*unit)return good();put(at(1,0x20),r.x0);r.x0=y(at(0,4));put(at(1,0x22),r.x0);r.x0=y(at(0,8));sy(at(4,0x20),r.x0);if(!call(0x4ff46)||!remaining(0x4ff73))return false;return remaining(0x4ff8a);
  case 0x4ff9f:r.b=wrap(I(x(0x55fe4))*unit+I(0x201)*unit);put(0x55fe4,transfer(r.b));r.a=I(r.y0)*unit;r.x0=0x7e0000;r.a=wrap(r.a-I(r.x0)*unit);if(r.a>=0)r.a=shift(r.a,1);r.a=wrap(r.a+I(r.x0)*unit);r.x0=0x400000;r.a=wrap(r.a-I(r.x0)*unit);r.n[0]=0x32;r.r[0]=0x50;r.x0=transfer(r.a);r.y0=0x44a000;r.a=shift(wrap(2*I(r.y0)*r.x0),1);r.n[5]=0x3b;r.b=I(y(at(4,0x22)))*unit;r.x0=x(at(1,-8));r.b=wrap(r.b-I(r.x0)*0x800000);r.x1=transfer(r.a);r.y1=transfer(r.b);r.x0=0x32;r.y0=x(0x49236);r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x50;r.a=shift(r.a,24);r.a=wrap(r.a+I(r.x0)*unit);r.x0=raw(r.r[1]);r.y0=transfer(r.a);for(unsigned guard=0;guard<111&&good();++guard){r.a=I(raw(r.r[0]))*unit;if(r.a>=I(r.y0)*unit)return good();r.a=I(x(at(0,0x2c)))*unit;if(r.a==I(r.x0)*unit){r.b=wrap(I(x(at(0,0x2e)))*unit-I(r.y1)*unit);r.x0=transfer(r.b);r.b=shift(wrap(2*I(r.x1)*r.x0),1);r.x0=raw(r.r[1]);sy(r.r[5],transfer(r.b));}step(5,raw(r.n[5]));step(0,raw(r.n[0]));}if(good())io.status=Status::invalidInput;break;
  case 0x4fca2:if(!primitive(0x1b4))return false;sy(at(4,-1),transfer(r.a));return amplitudeMix();
  case 0x4fc9a:r.y1=transfer(r.a);r.a=shift(r.a,1);if(!curve(true))return false;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);put(at(1,-1),transfer(r.a));if(!call(0x5042a))return false;return amplitudeMix();
  case 0x5042a:sy(at(4,0x26),r.y1);r.a=I(x(at(1,0x25)))*unit;if(r.a){r.a=shift(wrap(I(raw(0xc00000))*unit+I(r.y1)*unit),1);if(r.a<0)r.a=0;r.y0=transfer(r.a);r.a=wrap(I(0x4541c)*unit+16*I(r.y0));if(!primitive(0x1a8))return false;put(at(1,0x26),transfer(r.a));r.a=wrap(I(y(at(4,0x24)))*unit+16*I(r.y0));if(!primitive(0x1a8))return false;put(at(1,0x27),transfer(r.a));}else {r.x0=0x7fffff;put(at(1,0x26),r.x0);r.x0=0x7fffff;put(at(1,0x27),r.x0);}break;
  case 0x4fcb8:r.x0=0x10000;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.b=r.a;r.x0=0x10000;r.b=wrap(r.b-I(r.x0)*unit);r.a=I(x(at(1,0xc)))*unit;sy(at(4,0xd),transfer(r.b));[[fallthrough]];
  case 0x4fcc1:put(at(1,0xc),transfer(r.a));if(!sustain())return false;r.y0=transfer(r.a);r.x0=x(at(1,-1));r.a=wrap(2*I(r.y0)*r.x0);r.b=I(y(at(4,0xd)))*unit;if(!r.b)r.a=shift(r.a,2);r.a=half(r.a);r.x0=1;r.a=wrap(r.a+I(r.x0)*unit);r.x0=raw(r.r[1]);sy(at(4,0xc),transfer(r.a));r.y1=transfer(r.a);r.a=wrap(-r.a);r.r[2]=0x7c;r.r[0]=0x73;r.y0=transfer(r.a);r.n[2]=0x32;r.n[0]=r.n[2];r.a=I(x(0x49236))*unit;{const auto count=bits(high(r.a));for(unsigned i=0;i<count&&good();++i){r.a=I(x(r.r[2]))*unit;if(r.a==I(r.x0)*unit){r.a=I(y(r.r[0]))*unit;r.a=I(r.a>=0?r.y1:r.y0)*unit;sy(r.r[0],transfer(r.a));}step(0,raw(r.n[0]));step(2,raw(r.n[2]));}}r.a=wrap(I(x(0x55fe4))*unit+I(0x201)*unit);put(0x55fe4,transfer(r.a));break;
  case 0x4fced:if(!sustain())return false;if(!r.a){r.b=I(y(0x481a6))*unit;if(!r.b){r.x0=-1;r.b=I(x(at(1,0x118)))*unit;if(r.b)r.a=I(r.x0)*unit;}}r.b=I(x(at(1,0xd)))*unit;{const bool oldZero=r.b==0;put(at(1,0xd),transfer(r.a));if(oldZero)return call(0x4f8cb);}break;
  case 0x4f8cb:r.a=I(y(0x545fd))*unit;if(r.a)return good();r.r[0]=0x50;r.n[0]=0x32;r.a=I(x(0x49236))*unit;{const auto count=bits(high(r.a));for(unsigned i=0;i<count&&good();++i){r.x0=raw(bits(x(at(0,0x26)))|0x400000u);put(at(0,0x26),r.x0);r.x0=x(at(0,0x18));for(int field:{0x15,0x16}){put(at(0,field),r.x0);sy(at(0,field),r.x0);}put(at(0,0x23),r.x0);step(0,raw(r.n[0]));}}break;
  default:io.status=Status::unsupportedCall;return false;
  }
  return good();
 }
 bool amplitudeMix()noexcept {r.r[2]=0xb2a;r.a=I(y(at(4,-1)))*unit;r.y0=transfer(r.a);const bool negative=r.a<0;r.a=I(x(r.r[2]))*unit;r.b=I(y(r.r[2]))*unit;step(2,1);r.x1=x(r.r[2]);r.x0=y(r.r[2]);step(2,1);if(!negative){r.x1=x(r.r[2]);r.x0=y(r.r[2]);}r.a=wrap(r.a+2*I(r.x1)*r.y0);r.b=wrap(r.b+2*I(r.y0)*r.x0);r.y1=transfer(r.a);r.y0=transfer(r.b);r.x0=x(at(1,-1));r.a=wrap(2*I(r.x0)*r.y1);r.b=wrap(2*I(r.y0)*r.x0);put(at(1,0),transfer(r.a));sy(at(4,0),transfer(r.b));r.a=I(x(at(1,0xc)))*unit;return call(0x4fcc1);}
};
}
// Actual ordinary raw32..63 callbacks and their reached native leaves. Readers
// provide current signed24 X/Y words; M/N/R, data and signed56 accumulators are
// actual entry context. Ordinary SC-clear loops and linear caller modifiers
// follow the original; malformed/unbounded contexts reject. No curve, program,
// voice history or coefficient is inferred from a projected receiver result.
// Fixed caller-owned pending journal and State publish atomically on success;
// failures retain originals and no allocation or firmware execution occurs.
template<class Read,class Journal>Status process(unsigned entry,Registers& registers,const Read& read,Journal& writes)noexcept {
 if(!supports(entry))return Status::unsupportedCall;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;canonical_clock::detail::IO<Read,Journal> io{read,pending};detail::Machine<Read,Journal> machine{next,io};if(!machine.call(entry)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;registers=next;writes=pending;return Status::applied;
}
namespace adapter {struct Calls {template<class Read,class Journal>bool operator()(unsigned entry,Registers& registers,const Read& read,Journal& writes)const noexcept{return supports(entry)&&canonical_ordinary32_controls::process(entry,registers,read,writes)==Status::applied;}};}
using ReceiverCalls=adapter::Calls;
}

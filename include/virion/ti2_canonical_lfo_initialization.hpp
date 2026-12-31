#pragma once
#include "ti2_canonical_voice_initialization.hpp"

namespace virion::ti2::canonical_lfo_initialization {
using namespace canonical_voice_initialization;
template<class Read,class Writes,class Calls>class Machine:public canonical_voice_initialization::Machine<Read,Writes,Calls> {
 using Base=canonical_voice_initialization::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::high;using Base::low;using Base::wrap;using Base::q;using Base::good;using Base::issue;
 Machine(const Read& read,Writes& writes,Registers& registers,Calls& calls):Base{read,writes,registers,calls}{}
 static I half(I value)noexcept{return dsp_lab::runtime::detail::floorShiftI64<1>(value);}
 void logicalHalfA()noexcept {const auto middle=(std::uint64_t(r.a)>>24)&0xffffffu;r.a=wrap(I((std::uint64_t(r.a)&~(std::uint64_t(0xffffffu)<<24))|((middle<<1&0xffffffu)<<24)));r.a=half(r.a);}
 void storeAB(unsigned index,int displacement)noexcept{put(r.r[index],wave_cache::transfer(r.a));sy(r.r[index],wave_cache::transfer(r.b));step(index,displacement);}
 void storeX(unsigned index,int displacement)noexcept{put(r.r[index],r.x1);sy(r.r[index],r.x0);step(index,displacement);}
 void loadAB(unsigned index,int displacement)noexcept{const auto a=get(r.r[index]),b=y(r.r[index]);step(index,displacement);r.a=I(a)*q;r.b=I(b)*q;}
 void loadX(unsigned index,int displacement)noexcept{const auto x1=get(r.r[index]),x0=y(r.r[index]);step(index,displacement);r.x1=x1;r.x0=x0;}
 void restoreParts()noexcept{step(1,-stored(r.n[1]));step(4,-stored(r.n[4]));}
 void square4F51A()noexcept {
  r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);this->leftB(1);const bool negative=r.a>r.b;r.b=I(0x7fffff)*q;if(negative)r.b=wrap(-r.b);sy(r.r[5],r.x1);r.a=r.b;if(negative)r.b=0;r.a=half(r.a);step(0,1);
 }
 void exponentialTail4F50B()noexcept {
  r.y0=wave_cache::transfer(r.b);r.y1=wave_cache::transfer(r.a);r.a=I(0x469b9)*q;this->macImmediate(r.y0,19);if(!this->interpolate())return;r.x0=wave_cache::transfer(r.a);r.a=wrap(2*I(r.x0)*r.y1);this->leftA(16);r.y1=wave_cache::transfer(r.a);r.a=I(r.y1)*q;r.a=half(r.a);r.b=I(0x400000)*q;r.b=wrap(r.b+r.a);
 }
 void saw4F4EB()noexcept {
  r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);sy(r.r[5],r.x1);this->leftB(1);step(0,1);
  if(!r.b){r.a=wrap(-r.a);r.b=I(0x400000)*q;r.a=half(r.a);r.b=wrap(r.b+r.a);return;}
  if(r.b>0){r.a=wrap(-r.a);exponentialTail4F50B();return;}
  r.b=wrap(-r.b);r.a=half(r.a);r.a=wrap(r.a+I(r.x0)*q);const auto before=r.a;r.a=r.b;r.y1=wave_cache::transfer(before);this->curve(0x1cc);if(!good())return;r.y0=wave_cache::transfer(r.a);r.b=wrap(2*I(r.y1)*r.y0);r.a=I(0x469b8)*q;r.y0=wave_cache::transfer(r.b);r.a=wrap(r.a-16*I(r.y0));if(!this->interpolate())return;
  r.b=I(r.y1)*q;r.x0=-8388608;r.b=wrap(r.b+I(r.x0)*q);r.b=wrap(-r.b);r.y0=wave_cache::transfer(r.a);r.x0=wave_cache::transfer(r.b);r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x400000;r.b=I(wave_cache::transfer(r.a))*q;r.a=wrap(r.a-I(r.x0)*q);
 }
 void sine4F525()noexcept {
  r.y0=wave_cache::transfer(r.b);sy(r.r[5],r.x1);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);r.y1=wave_cache::transfer(r.a);r.a=I(0x400c2)*q;r.x0=high(r.b);this->macImmediate(r.x0,17);if(!this->interpolate())return;
  r.b=I(r.y0)*q;r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);this->leftB(1);step(0,1);if(r.b>0){exponentialTail4F50B();return;}if(!r.b){r.a=half(r.a);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);return;}
  r.x0=-8388608;r.x1=wave_cache::transfer(r.b);r.b=wrap(r.b-I(r.x0)*q);r.x0=wave_cache::transfer(r.a);r.y0=wave_cache::transfer(r.b);r.a=wrap(2*I(r.y0)*r.x0);r.b=I(r.x1)*q;r.b=wrap(-r.b);r.a=half(r.a);r.y0=wave_cache::transfer(r.b);r.b=I(r.y1)*q;r.b=r.b<0?wrap(-r.b):r.b;r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);r.b=wrap(-r.b);r.x0=wave_cache::transfer(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);
 }
 void triangle334()noexcept {
  r.a=half(r.a);r.x0=0x400000;r.y0=wave_cache::transfer(r.b);r.a=wrap(r.a+I(r.x0)*q);r.y1=wave_cache::transfer(r.a);const bool less=r.a<I(r.y0)*q,equal=r.a==I(r.y0)*q;step(0,1);
  if(equal){r.a=r.a<0?wrap(-r.a):r.a;r.b=I(0x400000)*q;sy(r.r[5],r.x1);r.a=wrap(r.a-r.b);r.a=wrap(-r.a);r.b=wrap(r.b+r.a);return;}
  if(less){r.b=I(0x7fffff)*q;r.b=wrap(r.b-I(r.y0)*q);sy(r.r[5],r.x1);r.y0=wave_cache::transfer(r.b);}else{r.a=wrap(-r.a);r.x0=-8388608;r.a=wrap(r.a-I(r.x0)*q);sy(r.r[5],r.x1);r.y1=wave_cache::transfer(r.a);}
  r.a=I(0x469b9)*q;this->macImmediate(r.y0,19);if(!this->interpolate())return;r.x0=wave_cache::transfer(r.a);r.a=wrap(2*I(r.x0)*r.y1);this->leftA(16);r.y1=wave_cache::transfer(r.a);r.a=I(r.y1)*q;r.x0=0x400000;r.b=I(r.y1)*q;r.a=wrap(r.a-I(r.x0)*q);
 }
 void sample4F549()noexcept {
  r.b=r.a;sy(r.r[5],r.x1);step(5,1);
  if(bits(r.y1)&0x20u){r.a=I(get(r.r[0]))*q;r.x0=-0x700000;const bool old=r.a<I(r.x0)*q;put(r.r[0],wave_cache::transfer(r.b));if(!old){r.a=I(get(0x4c000))*q;sy(r.r[5],wave_cache::transfer(r.a));r.a=half(r.a);step(0,1);r.b=r.a;return;}}
  else put(r.r[0],wave_cache::transfer(r.a));r.a=I(y(r.r[5]))*q;r.a=half(r.a);step(0,1);r.b=r.a;
 }
 void smooth4F55C()noexcept {
  step(5,1);
  if(!(bits(r.y1)&0x20u)){
   r.a=half(r.a);r.y0=0x400000;r.x1=get(r.r[0]);step(0,1);r.a=wrap(r.a+I(r.y0)*q);r.x0=y(r.r[5]);step(5,1);r.y0=wave_cache::transfer(r.a);r.a=I(r.x0)*q;r.a=wrap(r.a-I(r.x1)*q);const auto previous=r.x1;r.x1=wave_cache::transfer(r.a);r.a=I(previous)*q;r.a=wrap(r.a+2*I(r.x1)*r.y0);r.b=r.a;return;
  }
  r.b=I(get(0x4c000))*q;r.a=I(y(r.r[5]))*q;r.b=half(r.b);r.x0=0x400000;const auto halfNoise=wave_cache::transfer(r.b);r.b=wrap(r.b-r.a);sy(r.r[5],halfNoise);step(5,-1);r.b=r.b<0?wrap(-r.b):r.b;put(r.r[0],wave_cache::transfer(r.a));step(0,1);r.b=wrap(r.b-I(r.x0)*q);r.b=half(r.b);r.x0=0x40000;r.y0=wave_cache::transfer(r.b);r.b=wrap(-2*I(r.y0)*r.x0);sy(r.r[5],wave_cache::transfer(r.b));step(5,1);r.b=r.a;
 }
 void custom4F579()noexcept {
  this->leftB(1);r.x0=0x10000;if(!r.b)r.b=I(r.x0)*q;r.a=half(r.a);r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);r.y0=wave_cache::transfer(r.b);r.y1=wave_cache::transfer(r.a);r.a=wrap(2*I(r.y1)*r.y0);r.b=I(y(at(4,1)))*q;r.a=wrap(r.a-I(r.x0)*q);this->leftA(1);r.b=I(stored(bits(high(r.b))&0xffffu))*q;r.y1=wave_cache::transfer(r.a);this->leftB(1);r.a=I(0x40002)*q;r.a=wrap(r.a+r.b);r.r[2]=bits(wave_cache::transfer(r.a));sy(r.r[5],r.x1);step(0,1);r.x1=0x40000;r.a=I(y(r.r[2]))*q;step(2,1);r.x0=y(r.r[2]);r.a=wrap(r.a+2*I(r.x0)*r.y1);r.a=dsp_lab::runtime::detail::floorShiftI64<4>(r.a);r.a=wrap(r.a+I(r.x1)*q);r.r[2]=bits(wave_cache::transfer(r.a));logicalHalfA();r.x0=get(r.r[2]);step(2,1);r.x1=low(r.a);r.a=I(r.x0)*q;r.a=wrap(r.a-2*I(r.x1)*r.x0);r.x0=get(r.r[2]);r.a=wrap(r.a+2*I(r.x1)*r.x0);r.a=half(r.a);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);
 }
 void peerPhase4F623()noexcept {
  if(bits(r.x1)&0x30000u)return;step(5,stored(r.n[5]));step(5,1);loadAB(0,1);r.x0=y(at(4,-0x28));const auto history=wave_cache::transfer(r.b);r.a=wrap(r.a+I(r.x0)*q);sy(r.r[5],history);loadX(0,0);put(r.r[5],high(r.a));step(5,1);storeX(5,0);
 }
 void phase4F5FA()noexcept {
  r.r[5]=bits(get(at(0,0x30)));r.a=I(y(at(0,0x30)))*q;r.b=I(0x10000)*q;r.r[2]=r.r[0];if(r.a<0||!good())return;if(r.a>0)this->leftB(1);r.x1=get(at(1,0x118));r.a=I(y(at(0,0x2e)))*q;step(0,stored(r.n[0]));step(1,stored(r.n[1]));step(4,stored(r.n[4]));r.x0=get(at(1,-0x21));const auto threshold=wave_cache::transfer(r.b);r.b=I(r.x1)*q;r.x1=threshold;const bool initial=r.b<=I(r.x1)*q;step(0,1);if(initial)r.a=I(r.x0)*q;r.x1=y(at(4,-0x26));if(bits(r.x1)&0x40000u)r.a=I(r.x0)*q;r.b=I(y(at(4,-0x24)))*q;if(r.b)r.a=I(r.x0)*q;r.b=I(y(at(4,-0x21)))*q;storeAB(0,1);r.x1=get(at(1,-0x20));r.x0=y(at(4,-0x20));storeX(0,-1);r.x1=y(at(4,-0x26));restoreParts();r.r[5]=bits(get(at(2,0x30)));r.a=I(y(at(2,0x30)))*q;r.n[5]=r.n[0];if(r.a>0)peerPhase4F623();r.r[0]=r.r[2];
 }
 void rate4F5BE()noexcept {
  r.x0=get(at(1,-8));step(1,stored(r.n[1]));step(4,stored(r.n[4]));r.x1=y(at(4,-0x26));r.b=I(y(at(4,-0x24)))*q;r.a=I(0x80000)*q;
  if(!r.b){r.a=I(0x7fffff)*q;if(!(bits(r.x1)&0x20000u)){r.a=I(0x80000)*q;if(!(bits(r.x1)&0x40000u)){r.x1=y(at(4,-0x23));r.b=wrap(2*I(r.x1)*r.x0);r.a=I(0x469b0)*q;r.b=wrap(r.b+2*I(r.y1)*r.x1);r.b=wrap(r.b+2*I(r.y1)*r.x1);r.x0=0x3c0000;r.b=wrap(r.b-2*I(r.x1)*r.x0);r.b=wrap(r.b-2*I(r.x1)*r.x0);r.b=dsp_lab::runtime::detail::floorShiftI64<18>(r.b);r.a=wrap(r.a+r.b);if(!this->interpolate())return;r.x1=y(at(4,-0x26));if(!(bits(r.x1)&0x10000u)){r.x0=get(0x4923a);this->macImmediate(r.x0,9);}}}}
  restoreParts();put(at(0,stored(r.n[0])),wave_cache::transfer(r.a));
 }
 void common4F5A7()noexcept {
  r.n[5]=r.n[0];rate4F5BE();if(!good())return;step(1,stored(r.n[1]));step(4,stored(r.n[4]));r.x1=y(at(4,-0x26));bool special=bool(bits(r.x1)&0x10000u);
  if(!special&&(bits(r.x1)&0x20000u)){r.b=I(y(at(4,-0x24)))*q;if(r.b){restoreParts();return;}special=true;}
  if(special){r.b=I(get(0x49238))*q;if(r.b<0){restoreParts();return;}put(0xe,stored(r.r[0]));sy(0xe,stored(r.r[5]));step(0,stored(r.n[0]));step(5,stored(r.n[5]));r.r[2]=bits(get(at(1,-0x26)));r.b=I(y(at(4,-0x27)))*q;r.a=I(-8388608)*q;r.y1=stored(bits(r.y1)|0x20u);step(0,1);step(5,1);put(r.r[0],wave_cache::transfer(r.a));step(0,1);if(!this->within(0x4f5f5,[&](){return call(r.r[2]);}))return;r.r[0]=bits(get(0xe));r.r[5]=bits(y(0xe));restoreParts();return;}
  sy(0xe,stored(r.r[0]));step(0,stored(r.n[0]));step(5,stored(r.n[5]));r.r[2]=bits(get(at(1,-0x26)));r.b=I(y(at(4,-0x27)))*q;step(0,1);step(5,1);r.a=I(get(r.r[0]))*q;step(0,1);if(!this->within(0x4f5ba,[&](){return call(r.r[2]);}))return;r.r[0]=bits(y(0xe));restoreParts();
 }
 void physical(unsigned entry)noexcept {
  if(entry==0x376){r.x0=-0x100000;sy(at(0,0x12),r.x0);}r.n[1]=entry==0x359?0:entry==0x360?8:0x10;r.b=I(get(0x49238))*q;r.n[4]=r.n[1];if(r.b<0||!good())return;phase4F5FA();if(!good())return;this->loadY3();r.r[5]=r.r[0];common4F5A7();
 }
 void shared(unsigned entry)noexcept {r.r[0]=at(1,entry==0x4f7c2?-0x22:-0x1a);r.r[5]=at(4,entry==0x4f7c2?-0x22:-0x1a);r.n[0]=0;r.n[1]=entry==0x4f7c2?0:8;r.n[4]=r.n[1];r.y1=0x3c0000;common4F5A7();}
 bool call(unsigned entry)noexcept {
  if(!good())return false;switch(entry){case 0x334:triangle334();break;case 0x4f4eb:saw4F4EB();break;case 0x4f51a:square4F51A();break;case 0x4f525:sine4F525();break;case 0x4f549:sample4F549();break;case 0x4f55c:smooth4F55C();break;case 0x4f579:custom4F579();break;case 0x359:case 0x360:case 0x376:physical(entry);break;case 0x4f7c2:case 0x4f7ca:shared(entry);break;case 0x4f5be:rate4F5BE();break;case 0x4f5fa:phase4F5FA();break;default:return Base::call(entry);}return good();
 }
};
template<class Read,class Calls,class Writes=Journal>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,Calls& calls,const ReturnStack* stack=nullptr,LoopAddress la=std::nullopt)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return {Status::invalidInput};
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=registers;auto pending=writes;auto actual=calls;Machine<Read,Writes,Calls> machine{read,pending,returned,actual};machine.setContext(stack,la);machine.call(entry);const auto result=machine.result();if(!result)return result;registers=returned;writes=pending;calls=actual;return result;
}
} // namespace virion::ti2::canonical_lfo_initialization

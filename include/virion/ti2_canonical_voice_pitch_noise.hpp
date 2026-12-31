#pragma once
#include "ti2_canonical_lfo_initialization.hpp"
namespace virion::ti2::canonical_voice_pitch_noise {
using namespace canonical_voice_initialization;
template<class Read,class Writes,class Calls>class Machine:public canonical_lfo_initialization::Machine<Read,Writes,Calls>{
 using Base=canonical_lfo_initialization::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::q;using Base::good;
 Machine(const Read&read,Writes&w,Registers&r,Calls&c):Base{read,w,r,c}{}
 void pitch4FB02()noexcept{
  r.a=I(get(at(1,0x111)))*q;r.x0=0x20000;r.n[0]=0x26;if(r.a==I(r.x0)*q){r.x0=0x40000;sy(at(0,0x2c),r.x0);return;}
  r.r[5]=bits(get(at(0,0x30)));r.a=I(y(at(0,0x30)))*q;if(r.a<0||!good())return;r.r[2]=at(0,stored(r.n[0]));r.a=I(0x362d0)*q;this->macImmediate(r.y1,4);r.x0=get(0x484b7);this->macImmediate(r.x0,4);r.b=I(y(at(4,0x118)))*q;const bool glide=r.b!=0;r.x1=wave_cache::transfer(r.a);r.b=I(get(at(1,-0xb)))*q;
  if(glide){r.b=I(get(r.r[2]))*q;r.a=I(get(0x49239))*q;r.b=wrap(I(std::uint64_t(r.b)&~(std::uint64_t(1)<<46)));bool coordinate=true;if(r.a!=I(-0x20000)*q){r.a=I(get(0x49238))*q;if(r.a<=0)coordinate=false;else r.b=I(get(at(1,-0xb)))*q;}if(coordinate){r.a=I(y(at(4,0x118)))*q;if(!(bits(this->high(r.a))&0x10000u))r.b=I(r.x1)*q;}}
  r.x0=wave_cache::transfer(r.b);r.b=wrap(r.b-I(r.x1)*q);r.a=I(r.x1)*q;r.b=wrap(-r.b);r.b=dsp_lab::runtime::detail::floorShiftI64<4>(r.b);r.x0=stored(bits(r.x0)|0x400000u);put(r.r[2],r.x0);step(2,1);put(r.r[2],wave_cache::transfer(r.a));sy(r.r[2],wave_cache::transfer(r.b));step(2,1);sy(at(4,-0xb),wave_cache::transfer(r.a));
  r.x1=get(at(1,-8));r.x0=get(0x48159);r.a=wrap(2*I(r.x1)*r.x0);r.a=this->half(r.a);r.a=wrap(r.a+2*I(r.x0)*r.y1);r.x1=0x3c0000;r.a=wrap(r.a-2*I(r.x1)*r.x0);r.x0=0x46aaa;r.a=dsp_lab::runtime::detail::floorShiftI64<19>(r.a);r.a=wrap(r.a+I(r.x0)*q);if(!this->interpolate())return;sy(r.r[2],wave_cache::transfer(r.a));r.a=I(y(at(0,0x2e)))*q;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);put(r.r[2],wave_cache::transfer(r.a));step(2,1);
  r.x0=0x2aaaaa;r.a=wrap(4*I(r.x0)*r.y1);r.x1=get(at(1,-8));r.a=wrap(r.a+2*I(r.x1)*r.x0);r.x0=0x46aa2;r.a=dsp_lab::runtime::detail::floorShiftI64<18>(r.a);r.a=wrap(r.a+I(r.x0)*q);if(!this->interpolate())return;this->leftA(7);r.b=I(get(0x48161))*q;const bool active=r.b!=0;r.x1=wave_cache::transfer(r.a);r.x0=get(0x4815d);r.a=active?wrap(2*I(r.x1)*r.x0):0;sy(r.r[2],wave_cache::transfer(r.a));this->resetPitch4FB6C();if(!good())return;r.r[2]=at(0,stored(r.n[0]));r.r[5]=bits(get(at(0,0x30)));r.a=I(y(at(0,0x30)))*q;r.n[5]=r.n[0];if(r.a<=0||!good())return;step(5,stored(r.n[5]));for(unsigned i=0;i<4&&good();++i){this->loadX(2,1);this->storeX(5,1);}r.r[0]=bits(get(at(0,0x30)));this->resetPitch4FB6C();if(!good())return;r.r[0]=bits(get(2));
 }
 void noise4FD85()noexcept{
  r.a=I(get(at(1,0xf)))*q;if(!r.a){r.a=I(y(0x46ac1))*q;r.b=0;r.x0=1;put(at(0,0xc),0);if(r.a>I(r.x0)*q||!good())return;r.a=wrap(r.a+I(r.x0)*q);sy(0x46ac1,wave_cache::transfer(r.a));}
  r.b=I(get(0x49238))*q;if(r.b<=0||!good())return;r.a=I(get(at(1,0x111)))*q;r.x0=0x50201;if(r.a)return;r.b=I(get(at(1,0x20)))*q;if(r.b==I(r.x0)*q)return;
  r.a=I(0x46996)*q;r.x0=y(at(4,0x12));r.x1=get(0x48165);this->macImmediate(r.x0,19);this->macImmediate(r.x0,20);r.b=wrap(4*I(r.y1)*r.x1);r.x0=get(at(1,-8));r.b=wrap(r.b+2*I(r.x1)*r.x0);r.x0=get(at(1,-0xa));r.b=wrap(r.b+2*I(r.x1)*r.x0);r.b=dsp_lab::runtime::detail::floorShiftI64<18>(r.b);r.a=wrap(r.a+r.b);r.x0=0x469a2;r.x1=0x469b8;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;if(r.a>I(r.x1)*q)r.a=I(r.x1)*q;if(!this->interpolate())return;r.a=wrap(-r.a);sy(at(0,0xd),wave_cache::transfer(r.a));
  r.x1=get(at(1,0));r.a=I(r.x1)*q;r.b=I(get(at(1,1)))*q;if(r.b>=I(0x600000)*q){r.b=I(get(at(1,6)))*q;if(r.b>=I(0x7f0000)*q)r.a=wrap(r.a-I(r.x1)*q);}r.x1=y(at(4,0));r.a=wrap(r.a+I(r.x1)*q);r.b=I(y(at(4,1)))*q;if(r.b>=I(0x600000)*q){r.b=I(y(at(4,6)))*q;if(r.b>=I(0x7f0000)*q)r.a=wrap(r.a-I(r.x1)*q);}r.x0=0x200000;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.x0=get(at(1,0x12));r.x1=wave_cache::transfer(r.a);r.a=wrap(2*I(r.x1)*r.x0);r.b=I(get(at(1,-0x40)))*q;r.b=wrap(r.b-I(0x100000)*q);if(r.b<0)r.b=0;put(0xe,r.y1);sy(0xe,r.y0);this->leftB(1);r.x0=wave_cache::transfer(r.a);r.x1=wave_cache::transfer(r.b);r.b=wrap(2*I(r.x1)*r.x0);r.a=I(y(at(4,0x12)))*q;r.a=this->half(r.a);r.x0=0x400000;r.y1=wave_cache::transfer(r.b);r.a=wrap(r.a+I(r.x0)*q);this->curve(0x233);r.x0=wave_cache::transfer(r.a);r.a=wrap(2*I(r.x0)*r.y1);this->leftA(2);r.y1=get(0xe);r.y0=y(0xe);put(at(0,0xc),wave_cache::transfer(r.a));
 }
 bool call(unsigned entry)noexcept{if(!good())return false;if(entry==0x4fb02)pitch4FB02();else if(entry==0x4fd85)noise4FD85();else return Base::call(entry);return good();}
};
template<class Read,class Calls,class Writes=Journal>Result process(unsigned entry,Registers& r,const Read&read,Writes&w,Calls&calls,const ReturnStack* stack=nullptr,LoopAddress la=std::nullopt)noexcept{
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu)return {Status::invalidInput};
 if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=r;auto pending=w;auto actual=calls;Machine<Read,Writes,Calls>machine{read,pending,returned,actual};machine.setContext(stack,la);machine.call(entry);const auto result=machine.result();if(!result)return result;r=returned;w=pending;calls=actual;return result;
}
}

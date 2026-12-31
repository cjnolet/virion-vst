#pragma once
// Native TI2 EQ/phaser composition; original instructions remain reference-only.
#include "virion/ti2_canonical_shared_lfo_frame.hpp"
#include <dsp_lab/runtime_integer.hpp>
namespace virion::ti2::canonical_eq_phaser_frame {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Status=canonical_clock::Status;
struct Result{Status status=Status::applied;unsigned nextEntry=0,endpoint=0;bool excludedExternalInput=false;explicit operator bool()const noexcept{return status==Status::applied;}};
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x51161||entry==0x50773||entry==0x509d6||entry==0x5638e;}
namespace detail {
template<class Read,class Writes>struct Machine:canonical_shared_lfo_frame::detail::Machine<Read,Writes>{
 using Base=canonical_shared_lfo_frame::detail::Machine<Read,Writes>;using Base::r;using Base::io;using Base::endpoint;using Base::q;using Base::good;using Base::fail;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::wrap;using Base::half;using Base::bits;using Base::stored;using Base::high;using Base::low;using Base::setY1;using Base::y1;using Base::leftA;using Base::leftB;
 bool scaled=false,excludedExternalInput=false;
 Machine(const Registers&s,canonical_clock::detail::IO<Read,Writes>&io,const ReturnStack*stack):Base{s,io,stack}{}
 Word word(I value)const noexcept{return scaled?dsp_lab::runtime::floorShiftClampI64x2<23,24>({value,0})[0]:wave_cache::transfer(value);}
 I rounded(I value)const noexcept{return scaled?I(dsp_lab::runtime::roundShiftEvenClampI64x2<23,32>({value,0})[0])*(I{1}<<23):I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({value,0})[0])*q;}
 Word get(unsigned address)noexcept{const bool before=good();const auto value=Base::get(address);if(before&&!good()&&!endpoint)endpoint=address;return value;}
 Word y(unsigned address)noexcept{const bool before=good();const auto value=Base::y(address);if(before&&!good()&&!endpoint)endpoint=address;return value;}
 Word post(Space s,unsigned index,int offset)noexcept{const bool before=good();const unsigned address=r.r[index];const auto value=io.get(s,address);if(before&&!good()&&!endpoint)endpoint=address;step(index,offset);return value;}
 void output(Space s,unsigned index,I value,int offset)noexcept{io.put(s,r.r[index],word(value));step(index,offset);}
 static I replaceHigh(I value,Word field)noexcept{return wrap(I((std::uint64_t(value)&0xff000000ffffffULL)|(std::uint64_t(bits(field))<<24)));}
 static I logicalRight(I value)noexcept{return replaceHigh(value,stored(bits(high(value))>>1));}
 bool inputGate51161()noexcept{
  r.a=I(get(at(1,0x93)))*q;if(!r.a||!good())return good();r.b=I(y(at(4,0x116)))*q;const bool active=r.b!=0;r.b=I(stored(r.r[1]))*q;
  if(!good()||!active)return good();excludedExternalInput=true;return fail(0x51169);
 }
 void history(bool load)noexcept{
  r.r[1]=bits(get(0));r.r[4]=bits(y(0));r.n[4]=r.n[1];r.r[0]=0x10;r.r[2]=at(1,stored(r.n[1]));r.r[5]=at(4,stored(r.n[4]));
  for(unsigned i=0;i<4&&good();++i)if(load){r.x1=post(Space::x,2,1);r.x0=post(Space::y,5,1);put(r.r[0],r.x1);sy(r.r[0],r.x0);step(0,1);}else{r.x1=get(r.r[0]);r.x0=y(r.r[0]);step(0,1);put(r.r[2],r.x1);step(2,1);sy(r.r[5],r.x0);step(5,1);}
 }
 bool gains507F5()noexcept{
  r.a=wrap(I(0x46d66)*q+32*I(y1()));if(!Base::interpolate())return false;r.x0=word(r.a);r.y0=get(0xf);r.a=wrap(2*I(r.y0)*r.x0);leftA(3);put(0xf,word(r.a));
  r.a=wrap(I(0x46d44)*q+32*I(y1()));if(!Base::interpolate())return false;r.y0=y1();setY1(word(r.a));r.a=wrap(I(0x46d55)*q+32*I(r.y0));if(!Base::interpolate())return false;r.y0=word(r.a);return good();
 }
 void adjustFrequency(bool highShelf)noexcept{
  r.a=I(r.y0)*q;r.x0=0x400000;r.a=wrap(r.a-I(r.x0)*q);if(r.a<=0||!good())return;if(highShelf)r.a=wrap(-r.a);r.a=wrap(r.a+I(r.x1)*q);if(highShelf&&r.a<0)r.a=0;r.x1=word(r.a);
 }
 // An actual zero-gain JEQ1A2 consumes the helper's SSH before RTS, skipping
 // the complete stage. The supplied PC is its concrete nested call return.
 bool setup5081B(unsigned actualNestedReturn)noexcept{
  r.a=I(y1())*q;sy(0x46ac9,r.x1);sy(0x46acb,r.x0);if(!r.a){r.b=I(actualNestedReturn)*q;return false;}
  r.a=I(r.y0)*q;r.x0=0x400000;sy(0x46acf,stored(r.r[2]));if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;sy(0x46acd,y1());sy(0x46ace,word(r.a));return good();
 }
 bool shelfShape(unsigned callback)noexcept{
  if(callback==0x50952){r.b=wrap(r.b-r.a);const auto a=word(r.a);r.a=wrap(-r.a);output(Space::x,1,I(a)*q,1);output(Space::y,5,I(a)*q,1);r.b=wrap(-r.b);output(Space::x,1,r.a,1);output(Space::y,5,r.a,1);output(Space::x,1,r.b,1);output(Space::y,5,r.b,1);return good();}
  if(callback!=0x50958&&callback!=0x50968)return fail(callback);
  setY1(y(0x46acd));r.y0=y(0x46ace);r.x1=word(callback==0x50958?r.b:r.a);r.a=wrap(r.a-r.b);r.x0=0x400000;const auto difference=word(r.a);r.a=wrap(2*I(r.y0)*r.x0);r.x0=difference;r.a=wrap(r.a+2*I(y1())*r.x1);leftA(1);
  r.b=wrap(-2*I(r.y0)*r.x0+(callback==0x50958?1:-1)*2*I(y1())*r.x1);const auto first=word(r.a);leftB(1);output(Space::x,1,I(first)*q,1);output(Space::y,5,I(first)*q,1);r.a=I(r.x0)*q;output(Space::x,1,r.b,1);output(Space::y,5,r.b,1);output(Space::x,1,r.a,1);output(Space::y,5,r.a,1);return good();
 }
 bool shelfCoefficients508ED()noexcept{
  r.a=I(y(0x46ac9))*q;r.x0=get(0x484b7);r.a=wrap(r.a+I(r.x0)*q);if(r.a<0)r.a=0;setY1(0x2000);r.x0=word(r.a);r.a=wrap(2*I(r.x0)*y1());r.x0=0x100;r.a=wrap(r.a-I(r.x0)*q);if(r.a<0)r.a=0;r.a=dsp_lab::runtime::detail::floorShiftI64<8>(r.a);
  r.r[2]=bits(y(0x46acf));r.b=I(0x46cc1)*q;setY1(word(r.a));r.b=wrap(r.b+I(y1())*q);r.a=replaceHigh(r.a,low(r.a));r.b=wrap(r.b+I(y1())*q);r.r[5]=bits(word(r.b));r.a=logicalRight(r.a);setY1(high(r.a));
  r.x0=post(Space::y,5,1);r.y0=post(Space::y,5,1);r.a=I(post(Space::y,5,1))*q;r.b=I(y(r.r[5]))*q;r.a=wrap(r.a-I(r.x0)*q);r.b=wrap(r.b-I(r.y0)*q);const auto first=r.x0,next=r.y0;r.x0=word(r.a);r.a=I(first)*q;r.y0=word(r.b);r.b=I(next)*q;r.r[1]=0xb30;r.a=wrap(r.a+2*I(r.x0)*y1());r.r[5]=r.r[1];r.b=wrap(r.b+2*I(y1())*r.y0);
  return shelfShape(r.r[2]);
 }
 void firstOrderChannel(Space historySpace)noexcept{
  r.x1=io.get(historySpace,0x11);r.b=I(r.x1)*q;r.x0=io.get(historySpace,0x10);r.b=half(r.b);r.x1=post(Space::x,1,1);r.y0=post(Space::y,4,1);
  r.a=wrap(2*I(r.x1)*r.y0);r.y0=post(Space::y,4,1);const auto oldB=word(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=oldB;r.y0=post(Space::y,4,1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,1);r.b=wrap(2*I(r.y0)*r.x0);r.y0=post(Space::y,4,1);const auto oldA=word(r.a);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.x1=oldA;r.y0=post(Space::y,4,1);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.x1=post(Space::x,1,1);r.y0=post(Space::y,4,1);
  for(unsigned i=0;i<31&&good();++i){
   const auto a=word(r.a);r.a=wrap(2*I(r.x1)*r.y0);io.put(Space::x,r.r[2],a);step(2,1);r.y0=post(Space::y,4,1);const auto b=word(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=b;r.y0=post(Space::y,4,1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,1);
   const auto previousB=word(r.b);r.b=wrap(2*I(r.y0)*r.x0);io.put(Space::x,r.r[2],previousB);step(2,1);r.y0=post(Space::y,4,1);const auto nextA=word(r.a);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.x1=nextA;r.y0=post(Space::y,4,1);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.x1=post(Space::x,1,1);r.y0=post(Space::y,4,1);
  }
  output(Space::x,2,r.a,1);r.x1=word(r.b);output(Space::x,2,r.b,1);io.put(historySpace,0x10,r.x0);io.put(historySpace,0x11,r.x1);
 }
 bool firstOrder508ED()noexcept{
  if(!shelfCoefficients508ED())return false;r.r[1]=bits(get(0x1f00));r.r[4]=0xb30;r.m[4]=2;r.r[2]=r.r[1];scaled=true;firstOrderChannel(Space::x);r.r[1]=bits(get(0x1f01));r.r[4]=0xb30;r.r[2]=r.r[1];firstOrderChannel(Space::y);r.m[4]=r.m[0];scaled=false;return good();
 }
 bool shelfStage(bool highShelf)noexcept{
  setY1(highShelf?y(at(4,0x37)):get(at(1,0x37)));r.a=I(y1())*q;r.x0=0x400000;r.r[2]=highShelf?0x50968:0x50958;if(r.a==I(r.x0)*q||!good())return good();
  if(highShelf){r.r[2]=0x50968;setY1(y(at(4,0x37)));}if(!gains507F5())return false;r.x1=highShelf?y(at(4,0x38)):get(at(1,0x38));adjustFrequency(highShelf);
  if(!setup5081B(highShelf?0x50846:0x5083d))return good();r.n[1]=highShelf?0x3b:0x39;history(true);if(!firstOrder508ED())return false;r.n[1]=highShelf?0x3b:0x39;history(false);return good();
 }
 bool normalize50799()noexcept{
  r.a=I(get(0xf))*q;r.x0=0x4000;r.y0=word(r.a);if(r.a<=I(r.x0)*q||!good())return good();r.r[2]=bits(get(0x1f00));r.r[5]=bits(get(0x1f01));r.x1=post(Space::x,2,1);r.n[2]=2;
  for(unsigned i=0;i<64&&good();++i){r.a=wrap(2*I(r.x1)*r.y0);r.x0=get(r.r[5]);r.b=wrap(2*I(r.y0)*r.x0);r.x1=post(Space::x,2,-1);leftA(9);leftB(9);output(Space::x,2,r.a,stored(r.n[2]));output(Space::x,5,r.b,1);}return good();
 }
 bool secondBasis(bool phaser)noexcept{
  if(phaser){put(0xe,stored(r.r[0]));r.x0=get(0x484b7);r.a=wrap(r.a+I(r.x0)*q);setY1(0x1d00);if(r.a<0)r.a=0;r.x0=word(r.a);r.a=wrap(I(0x200)*q+2*I(r.x0)*y1());setY1(word(r.a));r.x0=0x800;r.b=wrap(2*I(r.y0)*r.x0);r.n[5]=0x20;r.a=wrap(2*I(y1())*0x8000);}
  else{r.a=I(y(0x46ac9))*q;r.x0=get(0x484b7);r.a=wrap(r.a+I(r.x0)*q);if(r.a<0)r.a=0;setY1(0x2000);r.x0=word(r.a);r.a=wrap(2*I(r.x0)*y1());r.x0=0x100;r.a=wrap(r.a-I(r.x0)*q);r.y0=y(0x46acb);if(r.a<0)r.a=0;r.x0=0x800;r.b=wrap(2*I(r.y0)*r.x0);r.n[5]=0x20;r.a=dsp_lab::runtime::detail::floorShiftI64<8>(r.a);}
  r.x0=word(r.b);r.y0=0xfe0;r.b=wrap(2*I(r.x0)*0x100000);r.b=replaceHigh(r.b,stored(bits(high(r.b))&bits(r.y0)));r.y0=0x46b18;r.b=wrap(r.b+I(r.y0)*q);setY1(word(r.a));r.b=wrap(r.b+I(y1())*q);r.a=replaceHigh(r.a,low(r.a));r.r[5]=bits(word(r.b));r.a=logicalRight(r.a);r.b=wrap(2*I(r.x0)*0x8000);r.b=replaceHigh(r.b,low(r.b));const auto fraction=word(r.a);r.b=logicalRight(r.b);r.x0=fraction;r.y0=post(Space::y,5,1);
  r.a=I(post(Space::y,5,-1))*q;r.a=wrap(r.a-I(r.y0)*q);r.x1=word(r.b);step(5,stored(r.n[5]));const auto first=r.y0;r.y0=word(r.a);r.a=I(first)*q;r.a=wrap(r.a+2*I(r.y0)*r.x0);r.y0=post(Space::y,5,1);r.b=I(y(r.r[5]))*q;r.b=wrap(r.b-I(r.y0)*q);r.r[5]=0x46c78;r.n[5]=bits(y1());const auto second=r.y0;r.y0=word(r.b);r.b=I(second)*q;r.r[1]=0xb34;r.b=wrap(r.b+2*I(r.y0)*r.x0);r.b=wrap(r.b-r.a);step(5,stored(r.n[5]));setY1(post(Space::y,5,1));r.y0=word(r.b);r.a=wrap(r.a+2*I(r.x1)*r.y0);r.b=I(y(r.r[5]))*q;r.b=wrap(r.b-I(y1())*q);r.r[5]=r.r[1];r.a=wrap(-r.a);if(!phaser)r.r[2]=bits(y(0x46acf));r.x1=word(r.b);r.b=I(y1())*q;setY1(0x400000);r.b=wrap(r.b+2*I(r.x1)*r.x0);output(Space::x,1,r.a,-1);output(Space::y,5,r.a,-1);return good();
 }
 bool middleShape509BE()noexcept{
  if(r.r[2]!=0x509be)return fail(r.r[2]);r.x1=word(r.b);r.b=wrap(I(y1())*q-r.a);r.n[1]=r.n[5]=2;r.x0=word(r.b);r.b=wrap(2*I(r.x1)*r.x0);r.x1=word(r.a);setY1(0x400000);output(Space::x,1,r.b,-1);output(Space::y,5,r.b,-1);r.a=wrap(r.a+I(y1())*q);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,5,-1);r.y0=word(r.b);r.x0=word(r.a);setY1(y(0x46acd));r.a=wrap(2*I(r.x0)*y1());setY1(y(0x46ace));r.a=half(r.a);r.b=wrap(-2*I(y1())*r.y0);r.x0=0x400000;const auto oldA=word(r.a);r.a=wrap(r.a+2*I(r.x0)*y1());r.y0=oldA;leftB(1);leftA(1);const auto oldB=word(r.b);r.b=wrap(-2*I(y1())*r.x1);io.put(Space::x,r.r[1],oldB);step(1,-1);io.put(Space::y,r.r[5],oldB);step(5,-1);r.b=wrap(r.b-I(r.y0)*q);output(Space::x,1,r.a,stored(r.n[1]));output(Space::y,5,r.a,stored(r.n[5]));leftB(1);io.put(Space::x,r.r[1],word(r.b));io.put(Space::y,r.r[5],word(r.b));return good();
 }
 void secondOrderChannel(Space historySpace)noexcept{
  r.x0=post(historySpace,0,1);r.y0=post(Space::y,4,-1);r.a=wrap(2*I(r.y0)*r.x0);r.x0=post(historySpace,0,1);r.b=wrap(2*I(r.y0)*r.x0);r.y0=post(Space::y,4,-1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,1,1);r.b=wrap(r.b+2*I(r.y0)*r.x0);r.y0=post(Space::y,4,-1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,1,-1);r.b=wrap(r.b+2*I(r.y0)*r.x0);r.x0=post(historySpace,0,1);r.y0=post(Space::y,4,-1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x1=io.get(historySpace,r.r[0]);setY1(post(Space::y,4,-1));r.a=wrap(r.a+2*I(y1())*r.x1);r.x0=post(Space::x,1,1);
  for(unsigned i=0;i<31&&good();++i){
   const auto first=word(r.a);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.x1=first;r.b=wrap(r.b+2*I(y1())*r.x1);io.put(Space::x,r.r[2],r.x1);step(2,1);r.y0=post(Space::y,4,-1);r.a=wrap(2*I(r.y0)*r.x0);r.x0=post(Space::x,1,1);setY1(post(Space::y,4,-1));const auto second=word(r.b);r.b=wrap(2*I(r.y0)*r.x0);r.x1=second;r.a=wrap(r.a+2*I(r.x0)*y1());r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,-1);r.b=wrap(r.b+2*I(r.x0)*y1());io.put(Space::x,r.r[2],r.x1);step(2,-1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,2,stored(r.n[2]));r.y0=post(Space::y,4,-1);r.a=wrap(r.a+2*I(r.y0)*r.x0);setY1(post(Space::y,4,-stored(r.n[4])));r.a=wrap(r.a+2*I(y1())*r.x1);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,4,-1);r.b=wrap(r.b+2*I(r.y0)*r.x0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,stored(r.n[4]));
  }
  const auto first=word(r.a);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.x1=first;r.b=wrap(r.b+2*I(y1())*r.x1);io.put(Space::x,r.r[2],r.x1);step(2,1);r.y0=post(Space::x,1,1);output(Space::x,2,r.b,1);output(historySpace,0,r.b,-1);io.put(historySpace,r.r[0],r.x1);step(0,-1);io.put(historySpace,r.r[0],r.y0);step(0,-1);io.put(historySpace,r.r[0],r.x0);
 }
 bool middle50866()noexcept{
  if(!secondBasis(false)||!middleShape509BE())return false;r.r[0]=0x10;r.r[1]=bits(get(0x1f00));r.r[4]=0xb32;r.m[4]=4;r.r[2]=r.r[1];r.n[4]=3;r.n[2]=2;scaled=true;secondOrderChannel(Space::x);r.r[1]=bits(get(0x1f01));r.r[4]=0xb32;r.r[2]=r.r[1];secondOrderChannel(Space::y);r.m[4]=r.m[5];scaled=false;return good();
 }
 bool equalize50773()noexcept{
  r.r[0]=bits(get(at(1,0x3d)));r.x0=0x4000;put(0xf,r.x0);r.a=I(get(0x48085))*q;if(r.a){r.r[2]=0x509be;setY1(y(at(4,0x3d)));r.a=I(y1())*q;r.x0=0x400000;if(r.a!=I(r.x0)*q){if(!gains507F5())return false;r.x1=get(at(1,0x3e));r.x0=y(at(4,0x3e));if(setup5081B(0x5082b)){r.n[1]=0x3f;history(true);if(!middle50866())return false;r.n[1]=0x3f;history(false);}else if(!good())return false;}if(!shelfStage(false)||!shelfStage(true))return false;}return normalize50799();
 }
 bool phase312()noexcept{
  r.x1=post(Space::x,1,1);r.x0=post(Space::x,0,1);r.y0=post(Space::y,5,1);r.b=wrap(2*I(r.x1)*r.x0);r.y0=y(r.r[5]);r.b=wrap(r.b+2*I(r.x1)*r.y0);setY1(0x20000);r.x0=y(at(4,1));r.a=I(get(r.r[0]))*q;const bool special=bool(bits(r.x0)&0x20000u);if(!special&&r.b>I(y1())*q)r.b=I(y1())*q;r.y0=y(0x4856b);leftB(bits(r.y0));r.a=wrap(r.a+r.b);r.r[2]=bits(post(Space::x,1,-1));if(special)setY1(0);else if(!Base::captureE())return false;r.x0=y(at(4,2));put(r.r[0],special?word(r.a):high(r.a));r.a=I(post(Space::x,0,1))*q;const auto b=y(r.r[4]);r.a=wrap(r.a+I(r.x0)*q);r.b=I(b)*q;r.x1=0;r.a=I(high(r.a))*q;if(special){if(!Base::frame(r.r[2],[&](){return Base::waveform(r.r[2]);}))return false;r.a=r.b;return good();}return Base::waveform(r.r[2]);
 }
 bool phaserHighpass50B1A()noexcept{
  r.r[2]=0x50952;setY1(0x7f0000);r.x1=0;if(!setup5081B(0x50b20))return good();r.r[5]=0x10;
  for(unsigned off=0x4f;off<=0x50;++off){r.x1=get(at(1,int(off)));r.x0=y(at(4,int(off)));put(r.r[5],r.x1);sy(r.r[5],r.x0);if(off==0x4f)step(5,1);}if(!firstOrder508ED())return false;r.r[5]=0x10;r.r[1]=bits(get(0));r.r[4]=bits(y(0));
  for(unsigned off=0x4f;off<=0x50;++off){r.x1=get(r.r[5]);r.x0=y(r.r[5]);if(off==0x4f)step(5,1);put(at(1,int(off)),r.x1);sy(at(4,int(off)),r.x0);}return good();
 }
 bool phaserShape()noexcept{
  r.x1=word(r.b);r.b=wrap(I(y1())*q-r.a);r.n[1]=r.n[5]=2;r.x0=word(r.b);r.b=wrap(2*I(r.x1)*r.x0);const auto b=word(r.b);r.b=wrap(-r.b);io.put(Space::x,r.r[1],b);step(1,-1);io.put(Space::y,r.r[5],b);step(5,-1);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,5,-1);const auto negative=word(r.b);r.a=wrap(-r.a);io.put(Space::x,r.r[1],negative);step(1,-1);io.put(Space::y,r.r[5],negative);step(5,-1);r.b=I(0x400000)*q;output(Space::x,1,r.a,stored(r.n[1]));output(Space::y,5,r.a,stored(r.n[5]));io.put(Space::x,r.r[1],word(r.b));io.put(Space::y,r.r[5],word(r.b));return good();
 }
 static unsigned sectionCount(unsigned target,bool reverse)noexcept{
  const unsigned end=reverse?0x50b08:0x50ad3;if(target==end)return 1;for(unsigned count=2;count<=6;++count)if(target==end-7*(count-1))return count;return 0;
 }
 void phaserSection(Word input,bool reverse,bool last)noexcept{
  const int direction=reverse?-1:1;r.x0=post(Space::x,0,1);r.a=wrap(2*I(r.x0)*input);r.x0=post(Space::x,0,1);r.y0=post(Space::y,4,direction);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,0,1);r.y0=y(r.r[4]);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,0,1);r.y0=post(Space::y,5,direction);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.x0=post(Space::x,0,1);r.y0=y(r.r[5]);r.a=rounded(wrap(r.a+2*I(r.y0)*r.x0));sy(r.r[4],input);if(reverse)step(4,stored(r.n[4]));else if(!last)step(4,1);
 }
 void phaserHalf(bool reverse,unsigned sections)noexcept{
  setY1(word(r.a));phaserSection(y1(),reverse,false);
  for(unsigned i=1;i<sections&&good();++i){r.x1=word(r.a);sy(r.r[5],r.x1);step(5,reverse?stored(r.n[5]):1);phaserSection(r.x1,reverse,i+1==sections);}
  r.y0=post(Space::x,6,1);r.x1=get(r.r[2]);r.x0=y(r.r[2]);step(2,1);r.b=wrap(2*I(r.x1)*r.y0);r.x1=post(Space::x,2,-1);r.y0=word(r.a);r.b=wrap(r.b+2*I(r.x1)*r.y0);r.a=I(post(Space::x,6,-1))*q;r.b=half(r.b);sy(r.r[5],r.y0);r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);leftB(2);r.a=rounded(wrap(r.a+2*I(r.y0)*r.x0));r.r[4]=bits(get(r.r[1]));r.a=half(r.a);r.r[5]=bits(post(Space::y,1,reverse?1:-1));output(Space::x,6,r.b,1);
 }
 bool phaserKernel50A49()noexcept{
  if(!secondBasis(true)||!phaserShape())return false;r.r[4]=bits(y(0));r.r[1]=bits(get(0));r.r[2]=0xb4a;r.x1=y(at(4,0x4d));put(r.r[2],r.x1);step(2,-1);r.x1=get(at(1,0x4d));put(r.r[2],r.x1);r.x1=y(at(4,0x4e));sy(r.r[2],r.x1);step(2,-1);r.m[0]=4;r.n[4]=r.n[5]=3;r.r[5]=bits(post(Space::x,2,1));r.r[1]=0xb46;r.r[0]=0xb30;r.x1=y(r.r[2]);r.y0=y(r.r[5]);r.a=I(get(r.r[6]))*q;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.a=rounded(wrap(r.a+2*I(r.x1)*r.y0));r.a=half(r.a);r.r[4]=bits(get(r.r[1]));r.r[5]=bits(post(Space::y,1,1));scaled=true;
  const auto forward=sectionCount(bits(get(0x50aaf)),false),reverse=sectionCount(bits(get(0x50ae4)),true);if(!forward||!reverse)return fail(!forward?bits(get(0x50aaf)):bits(get(0x50ae4)));
  for(unsigned i=0;i<32&&good();++i){phaserHalf(false,forward);phaserHalf(true,reverse);}r.m[5]=r.m[4]=r.m[0]=r.m[1];scaled=false;r.r[0]=bits(get(0xe));r.r[1]=bits(get(0));r.r[4]=bits(y(0));return good();
 }
 bool allocate53B71()noexcept{
  Registers actual;if(!r.publish(actual))return fail(0x53b71,Status::invalidInput);const auto result=canonical_allocation::process(canonical_allocation::Entry::linked53B71,actual,io.original,io.writes);using S=linked_shrink::Status;if(result!=S::applied)return fail(0x53b71,result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:Status::invalidAddress);r=canonical_shared_lfo_frame::detail::Live{actual};return good();
 }
 void copyPhaserHistory(bool load)noexcept{
  r.r[2]=0xc00;for(unsigned i=0;i<24&&good();++i)if(load){r.x0=post(Space::x,5,1);sy(r.r[2],r.x0);step(2,1);}else{r.x0=post(Space::y,2,1);put(r.r[5],r.x0);step(5,1);}
 }
 bool phaser509D6()noexcept{
  r.a=I(y(at(4,0x4d)))*q;r.x0=get(at(1,0x4a));r.a=wrap(r.a+I(r.x0)*q);if(!r.a||!good())return good();r.b=I(get(at(1,0x4a)))*q;r.a=I(y(0x46d78))*q;if(!r.b&&r.a>=3*q)return good();r.a=I(y(0x46d77))*q;r.a=wrap(r.a+q);sy(0x46d77,word(r.a));r.a=I(get(at(1,0x4a)))*q;
  if(!r.a){r.y0=0x30;r.r[6]=0x1f02;if(!allocate53B71())return false;r.a=I(y1())*q;r.x0=0x18;r.a=wrap(r.a+I(r.x0)*q);put(at(1,0x4a),y1());sy(at(4,0x4a),word(r.a));}
  r.y0=y(at(4,0x49));r.a=wrap(I(0x46d79)*q+1024*I(r.y0));r.x0=0x46d8d;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.r[2]=bits(word(r.a));r.y0=post(Space::x,2,1);r.x0=post(Space::x,2,1);put(0x50aaf,r.x0);r.x0=post(Space::x,2,1);put(0x50ae4,r.x0);r.x0=post(Space::x,2,1);put(0xb48,r.x0);r.a=I(get(at(1,0x4e)))*q;if(r.a>0&&!phaserHighpass50B1A())return false;
  r.n[1]=0x46;step(1,stored(r.n[1]));Base::part1D6();r.r[0]=at(1,-3);r.r[5]=at(4,-3);if(!Base::frame(0x312,[&](){return phase312();}))return false;r.r[1]=bits(get(0));r.r[4]=bits(y(0));r.r[5]=bits(get(at(1,0x4a)));copyPhaserHistory(true);r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);r.y0=get(at(1,0x4c));setY1(word(r.a));r.a=I(get(at(1,0x4b)))*q;r.a=wrap(r.a+2*I(y1())*r.y0);r.y0=y(at(4,0x4b));sy(0xe,word(r.a));r.r[6]=bits(get(0x1f00));if(!phaserKernel50A49())return false;r.r[5]=bits(get(at(1,0x4a)));copyPhaserHistory(false);r.r[5]=bits(y(at(4,0x4a)));copyPhaserHistory(true);r.a=I(y(0xe))*q;r.x0=0x20000;r.a=wrap(r.a+I(r.x0)*q);r.y0=y(at(4,0x4b));r.r[6]=bits(get(0x1f01));if(!phaserKernel50A49())return false;r.r[5]=bits(y(at(4,0x4a)));copyPhaserHistory(false);return good();
 }
 bool graph5638E()noexcept{
  r.r[5]=bits(post(Space::x,3,1));sy(0x55fdd,stored(r.r[3]));sy(0x55fdc,stored(r.r[5]));r.m[6]=0x3f;r.n[6]=2;r.r[1]=bits(get(0));r.r[4]=bits(y(0));if(!inputGate51161())return false;r.r[1]=bits(get(0));r.r[4]=bits(y(0));if(!equalize50773())return false;r.r[1]=bits(get(0));r.r[4]=bits(y(0));if(!phaser509D6())return false;r.r[5]=bits(y(0x55fdc));r.r[3]=bits(y(0x55fdd));r.m[6]=r.m[0];return good();
 }
 bool execute(unsigned entry)noexcept{switch(entry){case 0x51161:return inputGate51161();case 0x50773:return equalize50773();case 0x509d6:return phaser509D6();case 0x5638e:return graph5638E();default:return fail(entry);}}
};
} // namespace detail
// The mode argument is an authenticated projection of the actual arithmetic
// mode, not a complete SR. Width must be24bits and all bits in0x326c00 must be
// clear; every other bit is ignored. Unknown CCR bits may remain unavailable.
// This is the same admission mask as fused5634A, with no broadened mode claim.
// Native phase312 keeps copied Y1 explicitly unknown except its live E bit;
// only actual50A1C materializes a complete Y1 before coefficient processing.
// State and all pending stores publish atomically; no nested callback exists.
template<class Read,class Writes>Result process(unsigned entry,unsigned actualArithmeticModeWord,Registers&registers,const Read&read,Writes&writes,const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualEntryLoopAddress=std::nullopt)noexcept{
 if(!supports(entry))return {Status::unsupportedEntry,0,entry};if(actualArithmeticModeWord>0xffffffu||(actualArithmeticModeWord&0x326c00u)||(actualEntryStack&&!actualEntryStack->valid())||(actualEntryLoopAddress&&*actualEntryLoopAddress>0xffffffu))return {Status::invalidInput};auto next=registers;auto pending=writes;const auto admitted=canonical_clock::process(0x101,next,read,pending);if(admitted!=Status::applied)return {admitted};canonical_clock::detail::IO<Read,Writes>io{read,pending};detail::Machine<Read,Writes>machine{next,io,actualEntryStack};if(!machine.execute(entry))return {io.status,0,machine.endpoint,machine.excludedExternalInput};if(!machine.r.publish(next))return {Status::invalidInput};registers=next;writes=pending;return {Status::applied,entry==0x5638e?next.r[5]:0};
}
} // namespace virion::ti2::canonical_eq_phaser_frame

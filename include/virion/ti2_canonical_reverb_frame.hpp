#pragma once
// Native TI2 Classic Delay/Reverb composition; firmware is reference-only.
#include "virion/ti2_canonical_eq_phaser_frame.hpp"
#include "virion/ti2_canonical_aligned_allocation.hpp"
#include "virion/ti2_canonical_remaining_controls.hpp"
namespace virion::ti2::canonical_reverb_frame {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Status=canonical_clock::Status;
struct Result{Status status=Status::applied;unsigned nextEntry=0,endpoint=0;explicit operator bool()const noexcept{return status==Status::applied;}};
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x563af||entry==0x57330||entry==0x50c8f||entry==0x50c93;}
namespace detail {
template<class Read,class Writes>struct Machine:canonical_eq_phaser_frame::detail::Machine<Read,Writes>{
 using Base=canonical_eq_phaser_frame::detail::Machine<Read,Writes>;using Base::r;using Base::io;using Base::q;using Base::good;using Base::fail;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::post;using Base::output;using Base::wrap;using Base::word;using Base::half;using Base::bits;using Base::stored;using Base::high;using Base::low;using Base::replaceHigh;using Base::logicalRight;using Base::leftA;using Base::leftB;using Base::setY1;using Base::y1;using Base::rounded;
 Machine(const Registers&s,canonical_clock::detail::IO<Read,Writes>&io,const ReturnStack*stack):Base{s,io,stack}{}
 static I replaceLow(I value,Word field)noexcept{return wrap(I((std::uint64_t(value)&~std::uint64_t(0xffffffu))|bits(field)));}
 static I logicalLeft(I value)noexcept{return replaceHigh(value,stored((bits(high(value))<<1)&0xffffffu));}
 void longY(unsigned address)noexcept{setY1(get(address));r.y0=y(address);}
 // Concrete complete-State dependencies owned/qualified separately by root.
 // Complete-State bridges occur before the private copied-SR live interval.
 bool aligned5C422()noexcept{
  Registers actual;if(!r.publish(actual))return fail(0x5c422,Status::invalidInput);const auto read=[&](Space space,unsigned address){return io.read(space,address);};const auto result=canonical_aligned_allocation::process(0,actual,read,io.writes);if(result!=canonical_release::Status::applied){using S=canonical_release::Status;return fail(0x5c422,result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:result==S::invalidAddress||result==S::unsupportedAddressing?Status::invalidAddress:Status::invalidInput);}r=decltype(r)(actual);return good();
 }
 bool taps51123()noexcept{
  Registers actual;if(!r.publish(actual))return fail(0x51123,Status::invalidInput);const auto read=[&](Space space,unsigned address){return io.read(space,address);};const auto result=canonical_remaining_controls::process(0x51123,actual,read,io.writes,canonical_remaining_controls::RejectCalls{});if(result!=Status::applied)return fail(0x51123,result);r=decltype(r)(actual);return good();
 }
 bool time50E47()noexcept{
  r.a=I(y(at(4,0x6f)))*q;r.x0=get(0x46d93);if(!r.a)r.a=I(r.x0)*q;sy(at(4,0x6f),word(r.a));r.b=I(get(at(1,0x6b)))*q;r.x0=get(at(1,0x6a));if(!r.b)r.b=I(r.x0)*q;r.x1=get(0x1f75);r.x0=word(r.b);r.a=wrap(2*I(r.x1)*r.x0);r.a=half(r.a);leftA(23);r.x0=y(at(4,0x65));
  for(unsigned i=0;r.a>I(r.x0)*q&&good();++i){if(i>=56)return fail(0x50e5d,Status::invalidInput);r.a=half(r.a);}r.y0=get(at(1,0x65));if(!r.a)r.a=I(r.y0)*q;return time50E76();
 }
 bool time50E76()noexcept{
  r.x0=y(at(4,0x65));if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.b=r.a;put(at(1,0x66),word(r.a));r.a=I(y(at(4,0x6f)))*q;r.x0=get(0x46d94);r.a=wrap(r.a+I(r.x0)*q);r.y0=get(at(1,0x69));if(r.a)sy(at(4,0x66),word(r.b));r.x0=0x19999a;r.a=wrap(2*I(r.y0)*r.x0);r.x0=get(at(1,0x66));setY1(word(r.a));r.a=wrap(2*I(r.x0)*y1());sy(at(4,0x69),word(r.a));return good();
 }
 bool rampPrefix(bool reverb,bool feedbackInside=false)noexcept{
  r.a=wrap(r.a-I(0x800000)*q);r.a=wrap(-r.a);r.a=wrap(r.a+2*I(y1())*r.y0);r.a=reverb?dsp_lab::runtime::detail::floorShiftI64<9>(r.a):dsp_lab::runtime::detail::floorShiftI64<8>(r.a);r.a=wrap(r.a-2*q);r.b=I(y(at(4,0x6f)))*q;const bool stamped=r.b!=0;r.b=replaceHigh(r.b,r.x1);r.b=replaceLow(r.b,r.x0);if(stamped)r.b=r.a;r.a=wrap(r.a-r.b);leftA(7);r.r[0]=0xc00;put(r.r[2],word(r.a));longY(r.r[2]);if(feedbackInside)step(2,1);r.b=wrap(r.b+2*I(y1())*r.y0);return good();
 }
 bool rampSetup(bool reverb,bool feedbackInside=false)noexcept{
  if(!rampPrefix(reverb,feedbackInside))return false;r.r[5]=bits(y(at(4,0x64)));r.n[5]=bits(high(r.b));r.b=logicalLeft(r.b);r.r[4]=0xb31;r.b=half(r.b);r.n[4]=2;setY1(low(r.b));leftB(1);r.b=logicalRight(r.b);step(5,-stored(r.n[5]));r.x0=post(Space::y,5,-1);r.a=I(r.x0)*q;r.a=wrap(r.a-2*I(r.x0)*y1());r.x0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a+2*I(r.x0)*y1());if(feedbackInside){r.y0=post(Space::y,2,-1);const auto delayed=word(r.a);r.a=I(post(Space::x,0,1))*q;setY1(delayed);r.a=wrap(r.a-2*I(y1())*r.y0);}longY(r.r[2]);step(2,1);r.b=wrap(r.b+2*I(y1())*r.y0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,1);const auto a=word(r.a);r.a=wrap(2*I(r.y0)*r.x0);r.x1=a;r.y0=post(Space::y,4,-stored(r.n[4]));r.a=wrap(r.a+2*I(r.x1)*r.y0);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,4,1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.n[5]=bits(high(r.b));return good();
 }
 bool delay50D9F()noexcept{
  if(!rampSetup(false))return false;
  for(unsigned i=0;i<63&&good();++i){
   r.y0=post(Space::y,2,-1);setY1(word(r.a));r.a=I(post(Space::x,0,1))*q;r.a=wrap(r.a-2*I(y1())*r.y0);put(r.r[1],r.x1);step(1,1);r.b=logicalLeft(r.b);put(r.r[1],y1());step(1,-1);const auto wet=word(r.a);r.b=half(r.b);r.a=I(get(r.r[6]))*q;r.y0=wet;r.a=wrap(r.a+I(y1())*q);sy(r.r[5],r.y0);step(5,-stored(r.n[5]));setY1(low(r.b));leftB(1);r.b=logicalRight(r.b);r.x0=post(Space::y,5,-1);const auto mixed=word(r.a);r.a=I(r.x0)*q;put(r.r[6],mixed);step(6,1);r.a=wrap(r.a-2*I(r.x0)*y1());r.x0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a+2*I(r.x0)*y1());longY(r.r[2]);step(2,1);r.b=wrap(r.b+2*I(y1())*r.y0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,1);const auto a=word(r.a);r.a=wrap(2*I(r.y0)*r.x0);r.x1=a;r.y0=post(Space::y,4,-stored(r.n[4]));r.a=wrap(r.a+2*I(r.x1)*r.y0);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,4,1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.n[5]=bits(high(r.b));
  }
  r.y0=post(Space::y,2,-1);setY1(word(r.a));r.a=I(post(Space::x,0,1))*q;r.a=wrap(r.a-2*I(y1())*r.y0);put(r.r[1],r.x1);step(1,1);put(r.r[1],y1());step(1,-1);sy(r.r[5],word(r.a));step(5,-stored(r.n[5]));r.a=I(get(r.r[6]))*q;r.a=wrap(r.a+I(y1())*q);r.r[1]=bits(get(1));r.r[4]=bits(y(1));output(Space::x,6,r.a,1);return good();
 }
 bool reverb50F7E()noexcept{
  r.b=I(get(at(1,0x64)))*q;if(r.b==-3*q)return reverbInside50FC2();r.r[1]=0x10;if(!rampSetup(true))return false;
  for(unsigned i=0;i<31&&good();++i){
   r.y0=post(Space::y,2,-1);setY1(word(r.a));r.a=I(post(Space::x,0,1))*q;r.a=wrap(r.a-2*I(y1())*r.y0);put(r.r[1],r.x1);step(1,1);r.b=logicalLeft(r.b);put(r.r[1],y1());step(1,-1);r.b=half(r.b);sy(r.r[5],word(r.a));step(5,-stored(r.n[5]));sy(r.r[6],y1());step(6,-1);setY1(low(r.b));leftB(1);r.b=logicalRight(r.b);r.x0=post(Space::y,5,-1);r.a=I(r.x0)*q;r.a=wrap(r.a-2*I(r.x0)*y1());r.x0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a+2*I(r.x0)*y1());longY(r.r[2]);step(2,1);r.b=wrap(r.b+2*I(y1())*r.y0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,1);const auto input=word(r.a);r.a=wrap(2*I(r.y0)*r.x0);r.x1=input;r.y0=post(Space::y,4,-stored(r.n[4]));r.a=wrap(r.a+2*I(r.x1)*r.y0);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,4,1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.n[5]=bits(high(r.b));
  }
  r.y0=post(Space::y,2,-1);setY1(word(r.a));r.a=I(post(Space::x,0,1))*q;r.a=wrap(r.a-2*I(y1())*r.y0);put(r.r[1],r.x1);step(1,1);put(r.r[1],y1());step(1,-1);sy(r.r[5],word(r.a));step(5,-stored(r.n[5]));sy(r.r[6],y1());step(6,-1);r.r[1]=bits(get(1));r.r[4]=bits(y(1));return good();
 }
 bool reverbInside50FC2()noexcept{
  r.r[1]=0x10;if(!rampSetup(true,true))return false;
  for(unsigned i=0;i<31&&good();++i){
   put(r.r[1],r.x1);step(1,1);r.b=logicalLeft(r.b);put(r.r[1],word(r.a));step(1,-1);r.b=half(r.b);sy(r.r[5],word(r.a));step(5,-stored(r.n[5]));r.x0=post(Space::y,5,-1);setY1(low(r.b));leftB(1);const auto filtered=word(r.a);r.a=I(r.x0)*q;sy(r.r[6],filtered);step(6,-1);r.a=wrap(r.a-2*I(r.x0)*y1());r.x0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a+2*I(r.x0)*y1());r.b=logicalRight(r.b);r.y0=post(Space::y,2,-1);setY1(word(r.a));r.a=I(post(Space::x,0,1))*q;r.a=wrap(r.a-2*I(y1())*r.y0);longY(r.r[2]);step(2,1);r.b=wrap(r.b+2*I(y1())*r.y0);r.x0=post(Space::x,1,1);r.y0=post(Space::y,4,1);const auto input=word(r.a);r.a=wrap(2*I(r.y0)*r.x0);r.x1=input;r.y0=post(Space::y,4,-stored(r.n[4]));r.a=wrap(r.a+2*I(r.x1)*r.y0);r.x0=post(Space::x,1,-1);r.y0=post(Space::y,4,1);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.n[5]=bits(high(r.b));
  }
  put(r.r[1],r.x1);step(1,1);put(r.r[1],word(r.a));step(1,-1);sy(r.r[5],word(r.a));step(5,-stored(r.n[5]));sy(r.r[6],word(r.a));step(6,-1);r.r[1]=bits(get(1));r.r[4]=bits(y(1));return good();
 }
 void nextN(unsigned index)noexcept{r.n[index]=bits(post(Space::x,0,1));}
 bool lattice51004()noexcept{
  r.a=I(get(at(1,0x70)))*q;r.y0=word(r.a);r.a=wrap(r.a+I(r.y0)*(q>>7));r.a=wrap(r.a+I(r.y0)*(q>>14));setY1(word(r.a));r.y0=get(at(1,0x72));r.x0=-0x800000;r.b=I(r.y0)*q;put(0x46dcc,y1());r.b=wrap(r.b+I(r.x0)*q);r.x0=0x333333;r.a=wrap(2*I(y1())*r.y0);r.b=wrap(-r.b);r.x1=0x600000;put(0x46dce,word(r.a));r.a=I(r.x0)*q;r.a=wrap(r.a+2*I(y1())*r.x1);r.x0=0x4f5c29;put(0x46dcf,word(r.b));if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.x0=0x39999a;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;put(0x46dd1,word(r.a));r.a=I(0x200000)*q;r.x1=0x466666;r.a=wrap(r.a+2*I(y1())*r.x1);r.x0=0x3d70a4;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.x0=0x266666;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;put(0x46dd2,word(r.a));
  r.r[2]=bits(y(at(4,0x71)));r.r[0]=0xc40;for(unsigned i=0;i<44&&good();++i){r.x0=post(Space::x,2,1);put(r.r[0],r.x0);step(0,1);}r.x0=y(at(4,0x73));put(0xc63,r.x0);r.r[0]=0xc40;r.m[0]=0x25;r.r[2]=0x46dcc;r.r[6]=0xc40;r.m[6]=8;for(unsigned i=0;i<9&&good();++i){r.x0=post(Space::y,2,1);sy(r.r[6],r.x0);step(6,1);}r.r[3]=bits(get(at(1,0x76)));r.x0=y(at(4,0x76));r.r[5]=bits(get(at(1,0x77)));r.r[2]=bits(y(at(4,0x77)));r.r[4]=bits(r.x0);r.m[2]=r.m[3]=r.m[4]=r.m[5]=0x3ffd;for(unsigned index=2;index<=5;++index)nextN(index);r.r[1]=0xc00;
  for(unsigned row=0;row<32&&good();++row){
   r.x0=get(r.r[3]);setY1(post(Space::y,6,1));r.a=wrap(2*I(r.x0)*y1());r.y0=y(r.r[4]);r.b=wrap(2*I(y1())*r.y0);r.x1=post(Space::y,6,1);output(Space::x,3,r.a,stored(r.n[3]));r.a=wrap(2*I(r.x1)*r.x0);output(Space::y,4,r.b,stored(r.n[4]));r.b=wrap(2*I(r.x1)*r.y0);nextN(3);nextN(4);
   r.x0=post(Space::x,2,stored(r.n[2]));r.y0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a-2*I(r.x1)*r.y0);nextN(5);r.b=wrap(r.b-2*I(r.x1)*r.x0);nextN(2);
   r.x0=post(Space::x,3,stored(r.n[3]));r.y0=post(Space::y,4,stored(r.n[4]));r.a=wrap(r.a+2*I(r.x1)*r.x0);nextN(3);r.b=wrap(r.b+2*I(r.x1)*r.y0);nextN(4);
   r.x0=post(Space::x,2,stored(r.n[2]));r.y0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a+2*I(r.x1)*r.y0);nextN(5);r.b=wrap(r.b+2*I(r.x1)*r.x0);nextN(2);
   r.x0=post(Space::x,3,stored(r.n[3]));r.y0=post(Space::y,4,stored(r.n[4]));r.a=wrap(r.a-2*I(r.x1)*r.x0);nextN(3);r.b=wrap(r.b-2*I(r.x1)*r.y0);nextN(4);
   r.x0=post(Space::x,2,stored(r.n[2]));r.y0=post(Space::y,5,stored(r.n[5]));r.a=wrap(r.a-2*I(r.x1)*r.y0);nextN(5);r.b=wrap(r.b-2*I(r.x1)*r.x0);nextN(2);
   r.x0=post(Space::x,3,stored(r.n[3]));r.y0=post(Space::y,4,stored(r.n[4]));r.a=rounded(wrap(r.a+2*I(r.x1)*r.x0));nextN(3);r.b=rounded(wrap(r.b+2*I(r.x1)*r.y0));nextN(4);put(r.r[1],word(r.a));
   r.x1=get(r.r[2]);r.y0=post(Space::y,5,stored(r.n[5]));r.a=I(r.x1)*q;nextN(5);r.a=rounded(wrap(r.a+2*I(y1())*r.y0));r.x0=get(r.r[3]);sy(r.r[1],word(r.b));step(1,1);r.b=I(r.x1)*q;output(Space::x,2,r.a,stored(r.n[2]));r.y0=post(Space::y,6,1);r.b=rounded(wrap(r.b+2*I(r.x0)*y1()));nextN(2);output(Space::x,3,r.b,stored(r.n[3]));setY1(post(Space::y,6,1));
   r.x1=post(Space::y,4,1);r.a=wrap(2*I(r.x1)*r.y0);r.x1=post(Space::y,4,-1);r.a=rounded(wrap(r.a+2*I(y1())*r.x1));nextN(3);r.x1=post(Space::y,5,1);output(Space::y,4,r.a,stored(r.n[4]));r.b=I(post(Space::x,2,stored(r.n[2])))*q;r.a=wrap(2*I(r.x1)*r.y0);r.x1=post(Space::y,5,-1);r.a=rounded(wrap(r.a+2*I(y1())*r.x1));nextN(4);r.x1=get(r.r[3]);r.y0=post(Space::y,6,1);output(Space::y,5,r.a,stored(r.n[5]));r.b=rounded(wrap(r.b-2*I(r.x1)*r.y0));nextN(5);
   r.a=I(post(Space::y,4,stored(r.n[4])))*q;const auto oldB=word(r.b);r.b=I(r.x1)*q;r.x1=oldB;r.b=rounded(wrap(r.b+2*I(r.x1)*r.y0));nextN(2);output(Space::x,3,r.b,stored(r.n[3]));r.a=rounded(wrap(r.a+2*I(r.x1)*r.y0));nextN(3);r.b=I(post(Space::x,2,stored(r.n[2])))*q;setY1(word(r.a));r.a=I(r.x1)*q;nextN(4);r.a=rounded(wrap(r.a-2*I(y1())*r.y0));output(Space::y,5,r.a,stored(r.n[5]));r.b=rounded(wrap(r.b-2*I(y1())*r.y0));nextN(5);r.a=I(y(r.r[4]))*q;r.x1=word(r.b);r.b=I(y1())*q;r.b=rounded(wrap(r.b+2*I(r.x1)*r.y0));nextN(2);
   r.y0=post(Space::y,6,1);output(Space::x,3,r.b,stored(r.n[3]));r.a=rounded(wrap(r.a+2*I(r.x1)*r.y0));nextN(3);{const auto previous=r.x1;output(Space::y,4,r.a,stored(r.n[4]));r.x1=word(r.a);r.a=I(previous)*q;}nextN(4);r.a=rounded(wrap(r.a-2*I(r.x1)*r.y0));r.b=I(get(r.r[2]))*q;output(Space::y,5,r.a,stored(r.n[5]));r.x1=get(r.r[3]);r.b=rounded(wrap(r.b-2*I(r.x1)*r.y0));nextN(5);r.a=I(y(r.r[4]))*q;
   output(Space::x,2,r.b,stored(r.n[2]));setY1(word(r.b));r.b=I(r.x1)*q;nextN(2);r.b=rounded(wrap(r.b+2*I(y1())*r.y0));r.x1=y(r.r[5]);output(Space::x,3,r.b,stored(r.n[3]));r.a=rounded(wrap(r.a-2*I(r.x1)*r.y0));nextN(3);{const auto previous=r.x1;output(Space::y,4,r.a,stored(r.n[4]));r.x1=word(r.a);r.a=I(previous)*q;}nextN(4);r.a=rounded(wrap(r.a+2*I(r.x1)*r.y0));r.b=I(get(r.r[2]))*q;r.y0=post(Space::y,6,1);output(Space::y,5,r.a,stored(r.n[5]));r.x1=get(r.r[3]);r.b=rounded(wrap(r.b+2*I(r.x1)*r.y0));nextN(5);
   r.x0=get(r.r[0]);r.a=I(post(Space::y,6,1))*q;r.a=wrap(r.a+I(r.x0)*q);output(Space::x,2,r.b,stored(r.n[2]));setY1(word(r.b));r.b=I(r.x1)*q;put(r.r[0],high(r.a));step(0,1);if(r.a<0)r.a=wrap(-r.a);r.x1=y(r.r[5]);r.b=rounded(wrap(r.b-2*I(y1())*r.y0));r.x0=word(r.a);r.a=I(y(r.r[4]))*q;output(Space::x,3,r.b,stored(r.n[3]));setY1(post(Space::y,6,1));r.a=rounded(wrap(r.a+2*I(r.x1)*r.y0));r.b=wrap(2*I(r.x0)*y1());{const auto previous=r.x1;output(Space::y,4,r.a,stored(r.n[4]));r.x1=word(r.a);r.a=I(previous)*q;}r.a=rounded(wrap(r.a-2*I(r.x1)*r.y0));r.y0=high(r.b);r.n[4]=bits(r.y0);output(Space::y,5,r.a,stored(r.n[5]));r.n[5]=bits(r.y0);r.b=logicalLeft(r.b);r.b=half(r.b);r.x0=low(r.b);
   step(4,-stored(r.n[4]));r.a=I(post(Space::y,4,1))*q;r.y0=post(Space::y,4,stored(r.n[4]));r.a=wrap(r.a-I(r.y0)*q);step(5,-stored(r.n[5]));r.b=I(post(Space::y,5,1))*q;setY1(post(Space::y,5,stored(r.n[5])));r.x1=word(r.a);r.a=I(r.y0)*q;r.b=wrap(r.b-I(y1())*q);nextN(4);r.a=rounded(wrap(r.a+2*I(r.x1)*r.x0));nextN(5);r.x1=word(r.b);r.b=I(y1())*q;nextN(2);nextN(3);r.b=rounded(wrap(r.b+2*I(r.x1)*r.x0));output(Space::y,4,r.a,stored(r.n[4]));nextN(4);output(Space::y,5,r.b,stored(r.n[5]));nextN(5);
  }
  r.x0=stored(r.r[4]);r.r[1]=bits(get(1));r.r[4]=bits(y(1));r.m[0]=r.m[1]=r.m[2]=r.m[3]=r.m[4]=r.m[5]=0xffffff;put(at(1,0x76),stored(r.r[3]));sy(at(4,0x76),r.x0);put(at(1,0x77),stored(r.r[5]));sy(at(4,0x77),stored(r.r[2]));r.x0=get(0xc63);sy(at(4,0x73),r.x0);r.m[6]=0x3f;r.n[6]=2;return good();
 }
 bool restoreHistory50D8F()noexcept{
  r.r[1]=bits(get(1));r.r[4]=bits(y(1));for(unsigned i=0;i<4&&good();++i){r.x0=get(0x10+i);put(at(1,int(0x6c+i)),r.x0);}return good();
 }
 bool negative50F14()noexcept{
  r.r[0]=0xc00;r.r[2]=r.r[0];r.x0=post(Space::x,0,1);r.a=I(post(Space::x,0,1))*q;
  for(unsigned i=0;i<16&&good();++i){r.a=wrap(r.a+I(r.x0)*q);r.x0=post(Space::x,0,1);r.a=half(r.a);r.b=I(post(Space::x,0,1))*q;r.b=wrap(r.b+I(r.x0)*q);r.x0=post(Space::x,0,1);r.b=half(r.b);output(Space::x,2,r.a,1);r.a=I(post(Space::x,0,1))*q;output(Space::x,2,r.b,1);}
  r.r[2]=0xb49;r.n[5]=0x20;r.m[5]=0x3ffd;r.b=I(get(at(1,0x64)))*q;r.a=I(y(at(4,0x6a)))*q;if(!r.b||r.b==-q)r.a=0;setY1(0);r.y0=y(at(4,0x69));sy(r.r[2],word(r.a));step(2,-1);r.a=I(y(at(4,0x66)))*q;r.x1=get(at(1,0x67));r.x0=y(at(4,0x67));r.r[6]=bits(y(at(4,0x75)));r.m[6]=0x3ffd;if(!Base::frame(0x50f7e,[&](){return reverb50F7E();}))return false;put(at(1,0x67),word(r.b));sy(at(4,0x67),low(r.b));sy(at(4,0x75),stored(r.r[6]));r.m[6]=0x3f;r.n[5]=0x20;r.b=0;r.r[5]=bits(y(at(4,0x64)));sy(at(4,0x6f),word(r.b));step(5,-stored(r.n[5]));sy(at(4,0x64),stored(r.r[5]));r.m[5]=r.m[1];if(!Base::frame(0x51004,[&](){return lattice51004();}))return false;
  r.r[0]=0xc00;r.r[2]=bits(get(0x1f00));r.r[5]=bits(get(0x1f01));setY1(get(at(1,0x74)));r.y0=y(at(4,0x74));r.x1=get(r.r[0]);
  for(unsigned i=0;i<16&&good();++i){
   r.a=I(r.x1)*q;r.x0=post(Space::y,0,1);r.a=wrap(r.a+I(y1())*q);r.b=I(r.x0)*q;r.a=half(r.a);setY1(get(r.r[2]));r.a=wrap(r.a+I(y1())*q);r.b=wrap(r.b+I(r.y0)*q);r.y0=get(r.r[5]);r.b=half(r.b);output(Space::x,2,r.a,1);r.b=wrap(r.b+I(r.y0)*q);r.a=I(get(r.r[2]))*q;r.a=wrap(r.a+I(r.x1)*q);output(Space::x,5,r.b,1);r.b=I(get(r.r[5]))*q;r.b=wrap(r.b+I(r.x0)*q);output(Space::x,2,r.a,1);setY1(get(r.r[0]));output(Space::x,5,r.b,1);
   r.a=I(y1())*q;r.y0=post(Space::y,0,1);r.a=wrap(r.a+I(r.x1)*q);r.b=I(r.y0)*q;r.a=half(r.a);r.x1=get(r.r[2]);r.a=wrap(r.a+I(r.x1)*q);r.b=wrap(r.b+I(r.x0)*q);r.x0=get(r.r[5]);r.b=half(r.b);output(Space::x,2,r.a,1);r.b=wrap(r.b+I(r.x0)*q);r.a=I(get(r.r[2]))*q;r.a=wrap(r.a+I(y1())*q);output(Space::x,5,r.b,1);r.b=I(get(r.r[5]))*q;r.b=wrap(r.b+I(r.y0)*q);output(Space::x,2,r.a,1);r.x1=get(r.r[0]);output(Space::x,5,r.b,1);
  }
  put(at(1,0x74),y1());sy(at(4,0x74),r.y0);return restoreHistory50D8F();
 }
 bool wet50CAB()noexcept{
  r.r[6]=0xc00;r.x0=post(Space::x,0,1);r.a=wrap(2*I(r.x0)*y1());r.x0=post(Space::x,2,1);r.a=wrap(r.a+2*I(r.x0)*y1());r.x0=post(Space::x,0,1);
  for(unsigned i=0;i<32&&good();++i){r.b=wrap(2*I(r.x0)*y1());r.x0=post(Space::x,2,1);r.b=wrap(r.b+2*I(r.x0)*y1());output(Space::x,6,r.a,1);r.x0=post(Space::x,0,1);r.a=wrap(2*I(r.x0)*y1());r.x0=post(Space::x,2,1);r.a=wrap(r.a+2*I(r.x0)*y1());output(Space::x,6,r.b,1);r.x0=post(Space::x,0,1);}return good();
 }
 bool dry50CB9()noexcept{
  setY1(y(at(4,0x63)));r.a=I(y1())*q;r.r[0]=bits(get(0x1f00));r.r[2]=bits(get(0x1f01));if(r.a>I(0x7ff000)*q||!good())return good();r.x0=post(Space::x,0,1);r.a=wrap(2*I(r.x0)*y1());r.x0=post(Space::x,0,-1);r.n[0]=2;
  for(unsigned i=0;i<64&&good();++i){const auto a=word(r.a);r.a=wrap(2*I(r.x0)*y1());put(r.r[0],a);step(0,stored(r.n[0]));r.x0=post(Space::x,0,-1);}r.x0=post(Space::x,2,1);r.a=wrap(2*I(r.x0)*y1());r.x0=post(Space::x,2,-1);r.n[2]=2;
  for(unsigned i=0;i<64&&good();++i){const auto a=word(r.a);r.a=wrap(2*I(r.x0)*y1());put(r.r[2],a);step(2,stored(r.n[2]));r.x0=post(Space::x,2,-1);}return good();
 }
 bool common50C93()noexcept{
  r.a=I(get(at(1,0x63)))*q;r.a=half(r.a);r.x0=y(at(4,0x64));setY1(word(r.a));r.a=wrap(r.a+I(r.x0)*q);if(!r.a||!good())return good();r.b=I(get(at(1,0x64)))*q;r.r[0]=bits(get(0x1f00));if(!r.b||!good())return good();r.r[2]=bits(get(0x1f01));r.a=I(get(r.b>0?0x46d91:0x46d92))*q;r.a=wrap(r.a+I(r.x0)*q);if(!r.a||!good())return good();if(!wet50CAB()||!dry50CB9())return false;
  for(unsigned i=0;i<3&&good();++i){r.x0=y(at(4,int(0x6c+i)));sy(0xb30+i,r.x0);}for(unsigned i=0;i<4&&good();++i){r.x0=get(at(1,int(0x6c+i)));put(0x10+i,r.x0);}put(1,stored(r.r[1]));sy(1,stored(r.r[4]));if(!Base::frame(0x50e47,[&](){return time50E47();}))return false;
  r.a=I(y(at(4,0x66)))*q;r.a=dsp_lab::runtime::detail::floorShiftI64<8>(r.a);r.a=wrap(r.a+I(0x89d)*q);r.y0=get(0x1f48);if(r.a<I(r.y0)*q)r.a=I(r.y0)*q;put(0x1f48,word(r.a));r.x0=0x3800;r.y0=get(0x484b5);r.a=wrap(2*I(r.y0)*r.x0);leftA(4);r.x0=word(r.a);r.b=I(get(at(1,0x66)))*q;r.a=I(y(at(4,0x66)))*q;r.b=wrap(r.b-r.a);r.y0=word(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);sy(at(4,0x66),word(r.a));r.b=I(get(at(1,0x64)))*q;
  if(r.b<0){r.b=I(y(at(4,0x64)))*q;r.a=I(y(0x46dcb))*q;if(!r.b&&r.a>=3*q)return good();r.a=I(y(0x46dca))*q;r.a=wrap(r.a+q);sy(0x46dca,word(r.a));}
  r.a=I(y(at(4,0x64)))*q;if(!r.a){r.b=I(get(at(1,0x64)))*q;r.a=I(0x7ffe)*q;r.y0=0x3ffe;if(r.b<0)r.a=I(r.y0)*q;r.r[6]=0x1f02;r.y0=word(r.a);if(!Base::frame(0x5c422,[&](){return aligned5C422();}))return false;if(!r.a||!good())return good();sy(at(4,0x64),y1());r.x0=get(at(1,0x66));sy(at(4,0x66),r.x0);r.r[2]=bits(y(at(4,0x71)));if(!Base::frame(0x51123,[&](){return taps51123();}))return false;}
  r.b=I(get(at(1,0x64)))*q;if(r.b<0)return negative50F14();r.n[1]=0x60;step(1,stored(r.n[1]));if(!Base::frame(0x1d6,[&](){Base::part1D6();return good();}))return false;r.r[0]=at(1,-3);r.r[5]=at(4,-3);if(!Base::frame(0x312,[&](){return Base::phase312();}))return false;sy(0xe,word(r.a));r.a=wrap(-r.a);r.r[1]=bits(get(1));r.r[4]=bits(y(1));r.r[6]=bits(get(0x1f01));r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);r.r[2]=0xb49;setY1(word(r.a));r.n[5]=0x40;r.m[5]=0x7ffd;r.b=I(get(at(1,0x64)))*q;r.a=I(y(at(4,0x6a)))*q;if(!r.b)r.a=0;r.y0=y(at(4,0x69));sy(r.r[2],word(r.a));step(2,-1);r.x1=y(at(4,0x66));r.x0=y(at(4,0x6b));r.a=wrap(2*I(r.x1)*r.x0);if(r.a<0)r.a=I(r.x1)*q;r.x1=get(at(1,0x67));r.x0=y(at(4,0x67));r.r[1]=0x10;if(!Base::frame(0x50d9f,[&](){return delay50D9F();}))return false;put(at(1,0x67),high(r.b));sy(at(4,0x67),low(r.b));r.r[6]=bits(get(0x1f00));r.a=I(y(0xe))*q;r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);setY1(word(r.a));r.y0=y(at(4,0x69));r.x1=y(at(4,0x66));r.x0=y(at(4,0x6b));r.a=wrap(2*I(r.x1)*r.x0);if(r.a>0)r.a=I(r.x1)*q;if(r.a<0)r.a=wrap(-r.a);r.x1=get(at(1,0x68));r.x0=y(at(4,0x68));r.r[1]=0x12;if(!Base::frame(0x50d9f,[&](){return delay50D9F();}))return false;put(at(1,0x68),high(r.b));sy(at(4,0x68),low(r.b));r.n[5]=0x40;r.b=0;r.r[5]=bits(y(at(4,0x64)));sy(at(4,0x6f),word(r.b));step(5,-stored(r.n[5]));sy(at(4,0x64),stored(r.r[5]));r.m[5]=r.m[1];return restoreHistory50D8F();
 }
 bool common50C8F()noexcept{step(1,0x1b);step(4,0x1b);return common50C93();}
 bool graph(bool reverbPart)noexcept {
  r.r[5]=bits(post(Space::x,3,1));
  sy(0x55fdd,stored(r.r[3]));
  sy(0x55fdc,stored(r.r[5]));
  r.r[1]=bits(get(0));
  r.r[4]=bits(y(0));
  if(!Base::frame(reverbPart?0x50c8f:0x50c93,[&](){return reverbPart?common50C8F():common50C93();}))return false;
  r.r[5]=bits(y(0x55fdc));
  r.r[3]=bits(y(0x55fdd));
  if(reverbPart)r.m[6]=r.m[0];
  return good();
 }
 bool execute(unsigned entry)noexcept{switch(entry){case 0x563af:return graph(true);case 0x57330:return graph(false);case 0x50c8f:return common50C8F();case 0x50c93:return common50C93();default:return fail(entry);}}
};
} // namespace detail
// The mode is an authenticated projection, not a reconstructed SR: width24,
// mask0x326c00 clear; other bits are ignored. Phase312 retains unknown copied
// Y1 privately until actual50D4F overwrites it. The complete State bridges for
// 5C422/51123 occur before this interval. Checked-null allocation is applied,
// including preceding wet/dry/control stores and actual allocator effects.
// Unsupported modes, missing words, capacity and invalid context roll back
// State and the caller-owned journal together. No host allocation/callback.
template<class Read,class Writes>Result process(unsigned entry,unsigned actualArithmeticModeWord,Registers&registers,const Read&read,Writes&writes,const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualEntryLoopAddress=std::nullopt)noexcept{
 if(!supports(entry))return {Status::unsupportedEntry,0,entry};if(actualArithmeticModeWord>0xffffffu||(actualArithmeticModeWord&0x326c00u)||(actualEntryStack&&!actualEntryStack->valid())||(actualEntryLoopAddress&&*actualEntryLoopAddress>0xffffffu))return {Status::invalidInput};auto next=registers;auto pending=writes;const auto admitted=canonical_clock::process(0x101,next,read,pending);if(admitted!=Status::applied)return {admitted};canonical_clock::detail::IO<Read,Writes>io{read,pending};detail::Machine<Read,Writes>machine{next,io,actualEntryStack};if(!machine.execute(entry))return {io.status,0,machine.endpoint};if(!machine.r.publish(next))return {Status::invalidInput};registers=next;writes=pending;return {Status::applied,(entry==0x563af||entry==0x57330)?next.r[5]:0};
}
} // namespace virion::ti2::canonical_reverb_frame

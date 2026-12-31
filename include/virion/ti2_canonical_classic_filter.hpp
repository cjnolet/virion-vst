#pragma once
#include "ti2_canonical_filter_voice.hpp"

namespace virion::ti2::canonical_filter {
namespace detail {
template<class Read,class Advance,class WriteJournal=Journal>struct ClassicVisit:Visit<Read,Advance,WriteJournal>{
 using Base=Visit<Read,Advance,WriteJournal>;using Base::q;using Base::status;using Base::get;using Base::put;using Base::getAt;using Base::putAt;using Base::move;using Base::offset;
 bool scaled=false;
 ClassicVisit(const Read& r,const Advance& a,WriteJournal& j,Registers& regs)noexcept:Base{r,a,j,regs}{}
 Word word(I a)const noexcept{return scaled?dsp_lab::runtime::floorShiftClampI64x2<23,24>({a,0})[0]:transfer(a);}
 I rounded(I a)const noexcept{
  return scaled?I(dsp_lab::runtime::roundShiftEvenClampI64x2<23,32>({a,0})[0])*(I{1}<<23):I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({a,0})[0])*unit;
 }
 Word post(Space space,unsigned reg,int n)noexcept{const auto value=get(space,q.r[reg]);move(reg,n);return value;}
 bool output(Space space,unsigned reg,I value,int n)noexcept{return put(space,q.r[reg],word(value))&&move(reg,n);}
 unsigned count(unsigned at,unsigned minimum=1)noexcept{const auto v=get(Space::y,at);if(status!=Status::applied)return 0;if(v<int(minimum)||v>512){status=Status::invalidCount;return 0;}return unsigned(v);}
 // P A92. The optimized paired loop's register and physical-memory order is
 // retained, including its final prefetch and LUA result at R0.
 static unsigned hi(I a)noexcept{return unsigned(std::uint64_t(a)>>24)&0xffffffu;}
 static I high(I a,unsigned value)noexcept{return dsp_lab::sign_extend((std::uint64_t(a)&0xff000000ffffffULL)|(std::uint64_t(value&0xffffffu)<<24),56);}
 bool coefficientShape(unsigned callback)noexcept{
  if(callback==0xa58||callback==0xa6b){
   q.x1=word(q.b);q.b=I(q.y1)*unit-q.a;q.n[1]=q.n[5]=2;q.x0=word(q.b);q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);
   q.b=2*I(q.x1)*q.x0;const auto b=word(q.b);q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);
   if(!put(Space::x,q.r[1],b)||!move(1,-1)||!put(Space::y,q.r[5],b)||!move(5,-1))return false;
   if(callback==0xa58){q.a+=q.b;q.b=I(0x200000)*unit-q.a;}else{q.a-=q.b;q.b=-I(0x200000)*unit+q.a;}
   q.x0=post(Space::x,1,-1);q.y0=post(Space::y,5,-1);q.x1=word(q.b);q.y1=get(Space::y,0x46acd);q.b=2*I(q.y1)*q.x1;
   const auto coefficient=word(q.b);q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);
   if(!put(Space::x,q.r[1],coefficient)||!move(1,-1)||!put(Space::y,q.r[5],coefficient)||!move(5,-1))return false;
   if(callback==0xa6b)q.b=-q.b;
   return output(Space::x,1,q.b,2)&&output(Space::y,5,q.b,2)&&put(Space::x,q.r[1],word(q.b))&&put(Space::y,q.r[5],word(q.b));
  }
  if(callback==0xa7f){
   q.x1=word(q.b);q.b=I(q.y1)*unit-q.a;q.n[1]=q.n[5]=2;q.a=shifted(q.a,1);q.x0=word(q.b);q.b=2*I(q.x1)*q.x0;q.y1=-0x800000;
   const auto coefficient=word(q.b);q.b=0;if(!put(Space::x,q.r[1],coefficient)||!move(1,-1)||!put(Space::y,q.r[5],coefficient)||!move(5,-1))return false;
   q.a-=I(q.y1)*unit;q.x0=post(Space::x,1,-1);q.y0=post(Space::y,5,-1);q.x1=word(q.a);q.y1=get(Space::y,0x46acd);
   q.a=shifted(2*I(q.y1)*q.x1,4);if(!output(Space::x,1,q.b,-1)||!output(Space::y,5,q.b,-1))return false;
   const auto a=word(q.a);q.a=-q.a;if(!put(Space::x,q.r[1],a)||!move(1,2)||!put(Space::y,q.r[5],a)||!move(5,2))return false;
   return put(Space::x,q.r[1],word(q.a))&&put(Space::y,q.r[5],word(q.a));
  }
  if(callback==0x50238){
   q.x1=word(q.b);q.b=I(q.y1)*unit;q.a=-q.a;q.n[5]=2;q.b+=q.a;q.n[1]=2;q.x0=word(q.b);q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);
   q.a=2*I(q.x1)*q.x0;q.x0=word(q.b);const auto a=word(q.a);q.a=-q.a;
   if(!put(Space::x,q.r[1],a)||!move(1,-1)||!put(Space::y,q.r[5],a)||!move(5,-1))return false;
   q.x1=word(q.a);q.y1=get(Space::y,0x46acd);q.a=2*I(q.y1)*q.x1;q.b=2*I(q.x0)*q.y1;q.x0=post(Space::x,1,-1);q.y0=post(Space::y,5,-1);
   return output(Space::x,1,q.a,-1)&&output(Space::y,5,q.a,-1)&&output(Space::x,1,q.b,2)&&output(Space::y,5,q.b,2)&&put(Space::x,q.r[1],word(q.b))&&put(Space::y,q.r[5],word(q.b));
  }
  status=Status::unsupportedEntry;return false;
 }
 // P A05: current feedback/frequency RAM, exact field transfers and mirrored
 // original coefficient scratch. No bootstrap-table snapshot is substituted.
 bool coefficients()noexcept{
  q.x0=0x800;q.b=2*I(q.y0)*q.x0;q.n[5]=0x20;q.a=2*I(q.y1)*0x8000;
  q.x0=word(q.b);q.y0=0xfe0;q.b=2*I(q.x0)*0x100000;q.b=high(q.b,hi(q.b)&unsigned(q.y0));q.y0=0x46b58;
  q.b+=I(q.y0)*unit;q.y1=word(q.a);q.b+=I(q.y1)*unit;q.a=high(q.a,unsigned(std::uint64_t(q.a)&0xffffffu));
  q.r[2]=program_context::bits(post(Space::x,4,1));q.r[5]=program_context::bits(word(q.b));q.a=high(q.a,hi(q.a)>>1);
  q.b=2*I(q.x0)*0x8000;q.b=high(q.b,unsigned(std::uint64_t(q.b)&0xffffffu));q.x0=word(q.a);q.b=high(q.b,hi(q.b)>>1);q.y0=post(Space::y,5,1);
  q.a=I(post(Space::y,5,-1))*unit;q.a-=I(q.y0)*unit;q.x1=word(q.b);if(!move(5,int(q.n[5])))return false;
  const auto y0=q.y0;q.y0=word(q.a);q.a=I(y0)*unit;q.a+=2*I(q.y0)*q.x0;q.y0=post(Space::y,5,1);
  q.b=I(get(Space::y,q.r[5]))*unit-I(q.y0)*unit;q.r[5]=0x46c78;q.n[5]=program_context::bits(q.y1);
  const auto current=q.y0;q.y0=word(q.b);q.b=I(current)*unit;q.r[1]=0xb34;q.b+=2*I(q.y0)*q.x0;q.b-=q.a;if(!move(5,int(q.n[5])))return false;
  q.y1=post(Space::y,5,1);q.y0=word(q.b);q.a+=2*I(q.x1)*q.y0;q.b=I(get(Space::y,q.r[5]))*unit-I(q.y1)*unit;q.r[5]=q.r[1];q.r[0]=0x10;q.a=-q.a;
  q.x1=word(q.b);q.b=I(q.y1)*unit;q.y1=0x400000;q.b+=2*I(q.x1)*q.x0;
  if(!output(Space::x,1,q.a,-1)||!output(Space::y,5,q.a,-1))return false;
  q.r[4]=program_context::bits(get(Space::x,q.r[4]));return coefficientShape(q.r[2]);
 }
 bool firstFilter()noexcept{
  q.a=I(getAt(Space::x,1,0x1f))*unit;if(word(q.a)==0x4ffd2)return this->moog();
  if(!this->firstControls(true))return false;
  q.a=I(getAt(Space::y,4,0x1f))*unit+16*I(q.x0);
  if(!this->interpolate())return false;q.x1=word(q.a);q.x0=getAt(Space::x,1,0x26);q.a=2*I(q.x1)*q.x0;q.y1=get(Space::y,0x46ac9);
  if(!put(Space::y,0x46acd,word(q.a)))return false;q.y0=get(Space::y,0x46acb);if(!this->marshal(true))return false;
  q.b=I(getAt(Space::y,4,0x1f))*unit;q.r[4]=offset(1,0x1f);q.a=I(getAt(Space::x,1,0x20))*unit;
  if(word(q.a)==0xac5){q.x0=get(Space::y,0x46acd);if(!put(Space::y,0xe,q.x0))return false;q.x0=0x80000;
   q.a=I(q.b==I(0x46b0f)*unit?q.x0:Word(0x7fffff))*unit;if(!put(Space::y,0x46acd,word(q.a)))return false;}
  return coefficients()&&first(q.r[4]);
 }
 bool secondResonance(bool analog)noexcept{
  q.a=I(get(Space::x,0x48163))*unit;if(q.a)return status==Status::applied;
  q.x0=get(Space::y,0x46ac9);q.b=I(get(Space::y,0x46aca)-q.x0)*unit;if(q.b<0)q.b=-q.b;
  q.x0=analog?0x100:0x80;q.b-=I(q.x0)*unit;
  if(analog){
   const bool overflow=q.b>=((I{1}<<55)>>15)||q.b<-((I{1}<<55)>>15);q.b=shifted(q.b,15);if(q.b&&((q.b<0)==overflow))q.b=0;q.x0=word(q.b);q.y0=get(Space::y,0x46acc);
   q.b=2*I(q.y0)*q.x0+I(q.y0)*unit;q.x1=0x640000;q.x0=0xa7f;if(q.b>I(q.x1)*unit)q.b=I(q.x1)*unit;
  }else{
   q.a=I(getAt(Space::x,1,0x20))*unit;if(word(q.a)==0xac5)q.b-=I(q.x0)*unit;
   q.b=shifted(q.b,13);q.a=shifted(q.b,1);const I sum=q.b+q.a;const bool overflow=sum>=I{1}<<55||sum<-(I{1}<<55);q.b=wrap(sum);if(q.b&&((q.b<0)==overflow))return status==Status::applied;
   q.x0=word(q.b);q.y0=get(Space::y,0x46acc);q.b=2*I(q.y0)*q.x0;q.x0=get(Space::y,0x46acb);
   const auto reduced=word(q.b);q.b=I(q.y0)*unit;q.y0=reduced;q.b+=2*I(q.y0)*q.x0;q.x0=0xa7f;
  }
  q.a=I(getAt(Space::x,1,0x21))*unit;if(!put(Space::y,0x46acc,word(q.b)))return false;
  return word(q.a)!=q.x0||put(Space::y,0xe,word(q.b));
 }
 bool secondFilter()noexcept{
  q.a=I(getAt(Space::x,1,0x1f))*unit;const bool analog=word(q.a)==0x4ffd2;
  q.y0=getAt(Space::x,0,0x2f);q.r[2]=program_context::bits(get(Space::y,2));q.n[2]=0x11;q.x0=get(Space::y,8);q.y1=getAt(Space::y,4,0x18);q.b=2*I(q.x0)*q.y1;if(!move(2,0x11))return false;
  q.a=I(getAt(Space::x,1,0x15))*unit;q.x0=post(Space::x,2,1);q.y1=word(q.b);q.b=2*I(q.x0)*q.y1;q.x0=post(Space::y,2,1);q.b+=I(q.x0)*unit;
  q.x0=getAt(Space::x,1,-0xa);q.x1=getAt(Space::y,4,0x15);q.b+=2*I(q.x1)*q.x0;if(!move(2,1))return false;q.b+=2*I(q.x1)*q.x0;if(!move(2,1))return false;
  q.a+=q.b;q.x0=get(Space::y,0xc);q.y1=getAt(Space::y,4,0x1a);q.a+=2*I(q.x0)*q.y1;q.y1=0x44a000;q.x0=get(Space::x,0x484b7);q.b=shifted(2*I(q.x0)*q.y1,1);q.a+=q.b;q.y1=0x1e00;if(q.a<0)q.a=0;
  q.x0=word(q.a);q.a=I(0x100)*unit+2*I(q.x0)*q.y1;q.x1=get(Space::y,0xb);q.b=I(getAt(Space::y,4,0x1b))*unit;q.x0=getAt(Space::y,4,0x1c);
  if(!put(Space::y,0x46aca,word(q.a)))return false;q.b+=2*I(q.y0)*q.x0;q.x0=getAt(Space::x,1,0x1d);q.b+=2*I(q.x1)*q.x0;q.x0=0;if(q.b<0)q.b=0;
  if(!put(Space::y,0x46acc,word(q.b))||!put(Space::y,0xe,word(q.b)))return false;q.r[5]=program_context::bits(getAt(Space::y,4,0x20));q.b=I(getAt(Space::x,1,0x22))*unit;q.x0=0;
  if(word(q.b)==0xaf1&&!secondResonance(analog))return false;
  q.a=I(getAt(Space::x,1,0x1e))*unit;q.y0=word(q.a);const bool negative=q.a<0;
  q.a=I(get(Space::x,q.r[5]))*unit;q.b=I(get(Space::y,q.r[5]))*unit;if(!move(5,1))return false;
  q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);if(!move(5,1))return false;
  if(!negative){q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);}
  q.b+=2*I(q.y0)*q.x0;q.a+=2*I(q.x1)*q.y0;q.x0=get(Space::y,0xe);q.y0=word(q.b);if(!put(Space::y,0x46ace,word(q.a)))return false;
  if(analog)q.x0=0;q.a=I(getAt(Space::y,4,0x21))*unit+16*I(q.x0);
  if(!this->interpolate())return false;q.x0=word(q.a);q.a=2*I(q.y0)*q.x0;q.y1=get(Space::y,0x46aca);q.b=I(getAt(Space::x,1,0x22))*unit;
  q.x0=word(q.a);q.y0=0x7fffff;if(word(q.b)!=0xaf1)q.a=2*I(q.y0)*q.x0;
  q.y0=get(Space::y,0x46acc);if(!put(Space::y,0x46acd,word(q.a)))return false;q.r[4]=offset(1,0x21);
  return coefficients()&&second(q.r[4]);
 }
 bool firstOrdinary()noexcept{
  const auto pairs=count(0x4856e,2);if(!pairs)return false;
  q.r[4]=q.r[0];q.r[5]=offset(0,2);q.r[0]=0xb32;q.m[0]=4;q.n[0]=3;q.r[1]=q.r[6];q.n[1]=2;
  q.a=I(pairs-1)*unit;q.r[2]=pairs-1;scaled=true;
  q.x0=post(Space::x,0,-1);q.y0=post(Space::y,4,1);
  q.a=2*I(q.y0)*q.x0;q.y0=post(Space::y,4,-1);
  q.b=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,-1);
  q.a+=2*I(q.y0)*q.x0;q.y0=post(Space::y,6,1);
  q.b+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,-1);
  q.a+=2*I(q.y0)*q.x0;q.y0=post(Space::y,6,-1);
  q.b+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,-1);q.y0=post(Space::y,5,1);
  q.a+=2*I(q.y0)*q.x0;q.x1=post(Space::x,0,-1);q.y1=post(Space::y,5,-1);
  q.a=rounded(q.a+2*I(q.y1)*q.x1);q.y0=post(Space::y,6,1);
  for(unsigned row=0;row<pairs-1;++row){
   const auto a=word(q.a);q.b+=2*I(q.x0)*q.y1;if(!put(Space::x,q.r[1],a)||!move(1,1))return false;q.y1=a;
   q.b=rounded(q.b+2*I(q.y1)*q.x1);q.x0=post(Space::x,0,-1);
   q.a=2*I(q.y0)*q.x0;q.x1=post(Space::x,0,-1);q.y0=post(Space::y,6,1);
   const auto b=word(q.b);q.b=2*I(q.y0)*q.x0;if(!put(Space::x,q.r[1],b)||!move(1,-1))return false;q.y1=b;
   q.a+=2*I(q.x1)*q.y0;q.x0=post(Space::x,0,-1);q.y0=post(Space::y,6,1);
   q.b+=2*I(q.x1)*q.y0;q.x1=post(Space::x,1,int(q.n[1]));
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,-1);q.y0=post(Space::y,6,-1);
   q.a+=2*I(q.x1)*q.x0;q.x1=post(Space::x,0,-int(q.n[0]));
   q.a=rounded(q.a+2*I(q.y1)*q.x1);q.x0=post(Space::x,0,-1);
   q.b+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,int(q.n[0]));q.y0=post(Space::y,6,1);
  }
  if(!move(6,-1))return false;const auto a=word(q.a);q.b+=2*I(q.x0)*q.y1;q.y1=a;
  q.b=rounded(q.b+2*I(q.y1)*q.x1);if(!put(Space::x,q.r[1],q.y1)||!move(1,1)||!put(Space::y,q.r[5],q.y1)||!move(5,1)||!output(Space::x,1,q.b,1)||!put(Space::y,q.r[5],word(q.b))||!move(5,-1))return false;
  q.x0=post(Space::y,6,1);if(!put(Space::y,q.r[4],q.x0)||!move(4,1))return false;
  q.x0=post(Space::y,6,1);if(!put(Space::y,q.r[4],q.x0)||!move(4,-1))return false;
  q.m[0]=q.m[1];scaled=false;q.r[0]=offset(5,1);return status==Status::applied;
 }
 // P A2E multiplies only the first three coefficients for Serial6.
 bool cascadeCoefficients()noexcept{
  q.r[1]=0xb30;q.r[5]=0xb35;q.y0=get(Space::y,0xe);q.x0=post(Space::x,1,1);q.a=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);
  q.b=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);const auto a=word(q.a);q.a=2*I(q.y0)*q.x0;
  if(!put(Space::x,q.r[5],a)||!move(5,1)||!output(Space::x,5,q.b,1)||!output(Space::x,5,q.a,1))return false;
  q.x0=post(Space::x,1,1);if(!put(Space::x,q.r[5],q.x0)||!move(5,1))return false;q.x0=post(Space::x,1,1);return put(Space::x,q.r[5],q.x0)&&move(5,1);
 }
 // P AC5/AD9. Both sections share the actual middle history pair.
 bool firstCascade()noexcept{
  if(!cascadeCoefficients())return false;const auto frames=count(0x4856c);if(!frames)return false;
  q.r[4]=q.r[0];q.r[1]=q.r[6];q.r[2]=q.r[6];q.r[5]=offset(0,2);q.r[6]=offset(0,4);
  q.r[0]=0xb35;q.m[2]=q.m[6]; // overwritten below from the original entry M6.
  // The source M6 was live before R6 became the second history pointer.
  q.m[0]=9;q.m[4]=q.m[5]=q.m[6]=1;q.x0=post(Space::x,0,1);q.y1=post(Space::y,2,1);scaled=true;q.y0=Word(frames);
  for(unsigned row=0;row<frames;++row){
   q.a=2*I(q.x0)*q.y1;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=get(Space::y,q.r[4]);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,5,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,5,1);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);q.x0=post(Space::x,0,1);if(!put(Space::y,q.r[4],q.y1))return false;
   q.y1=word(q.a);q.a=2*I(q.x0)*q.y1;q.x0=post(Space::x,0,1);q.y0=post(Space::y,5,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=get(Space::y,q.r[5]);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,6,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=get(Space::y,q.r[6]);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);q.x0=post(Space::x,0,1);if(!put(Space::y,q.r[5],q.y1))return false;
   q.y1=post(Space::y,2,1);if(!output(Space::x,1,q.a,1)||!put(Space::y,q.r[6],word(q.a)))return false;
  }
  if(!move(2,-1))return false;q.r[6]=q.r[2];q.m[6]=q.m[2];q.m[5]=q.m[4]=q.m[0]=q.m[2]=q.m[1];scaled=false;q.r[0]=offset(5,1);return status==Status::applied;
 }
 bool firstSplit()noexcept{
  const auto frames=count(0x4856c);if(!frames)return false;
  q.r[4]=q.r[0];q.r[5]=offset(0,2);q.r[0]=0xb30;q.m[0]=4;q.m[4]=q.m[5]=1;q.r[1]=q.r[6];q.y1=post(Space::x,6,1);q.x0=post(Space::x,0,1);scaled=true;q.y0=Word(frames);
  for(unsigned row=0;row<frames;++row){
   q.a=2*I(q.x0)*q.y1;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=get(Space::y,q.r[4]);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,5,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=get(Space::y,q.r[5]);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);q.x0=post(Space::x,0,1);if(!put(Space::y,q.r[4],q.y1))return false;
   q.y1=post(Space::x,6,1);const auto a=word(q.a);if(!put(Space::x,q.r[1],a)||!move(1,1)||!put(Space::y,q.r[5],a))return false;
  }
  q.m[5]=q.m[4]=q.m[0]=q.m[1];scaled=false;return move(6,-1)&&status==Status::applied;
 }
 bool secondZero()noexcept{
  const auto pairs=count(0x4856e,2);if(!pairs)return false;q.r[4]=0xb32;q.m[4]=4;q.n[4]=2;q.r[1]=q.r[6];q.r[2]=q.r[6];q.a=I(pairs-1)*unit;q.r[5]=pairs-1;scaled=true;
  q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,-1);q.a=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);
  q.b=2*I(q.y0)*q.x0;q.y0=post(Space::y,4,-1);q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);
  q.b+=2*I(q.y0)*q.x0;q.y0=post(Space::y,4,-1);q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,-1);
  q.b+=2*I(q.y0)*q.x0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,-1);
  q.a+=2*I(q.y0)*q.x0;q.x1=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
  q.a=rounded(q.a+2*I(q.x1)*q.y0);q.y0=post(Space::y,4,-1);
  for(unsigned row=0;row<pairs-1;++row){
   const auto a=word(q.a);q.b+=2*I(q.x1)*q.y0;q.x1=a;q.y0=post(Space::y,4,-1);
   q.b=rounded(q.b+2*I(q.x1)*q.y0);q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,int(q.n[4]));
   const auto oldA=word(q.a);q.a=2*I(q.y0)*q.x0;if(!put(Space::x,q.r[2],oldA)||!move(2,1))return false;q.y0=post(Space::y,4,-1);
   const auto b=word(q.b);q.a+=2*I(q.x1)*q.y0;q.x1=b;q.y0=post(Space::y,4,-1);
   q.a+=2*I(q.x1)*q.y0;q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,-1);
   const auto oldB=word(q.b);q.b=2*I(q.y0)*q.x0;if(!put(Space::x,q.r[2],oldB)||!move(2,1))return false;q.y0=post(Space::y,4,-1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);q.b+=2*I(q.y0)*q.x0;q.y0=post(Space::y,4,-1);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);q.x0=post(Space::x,1,-1);q.b+=2*I(q.y0)*q.x0;q.y0=post(Space::y,4,-1);
  }
  const auto a=word(q.a);q.b+=2*I(q.x1)*q.y0;q.x1=a;q.y0=get(Space::y,q.r[4]);q.b=rounded(q.b+2*I(q.x1)*q.y0);q.y0=post(Space::x,1,1);
  if(!output(Space::x,2,q.a,1)||!output(Space::x,0,q.b,-1)||!put(Space::x,q.r[0],q.x1)||!move(0,-1))return false;q.x0=get(Space::x,q.r[1]);
  if(!output(Space::x,2,q.b,1)||!put(Space::x,q.r[0],q.x0)||!move(0,-1)||!put(Space::x,q.r[0],q.y0))return false;
  q.m[4]=q.m[5];scaled=false;return this->marshal(false);
 }
 bool secondParallel()noexcept{
  const auto pairs=count(0x4856e);if(!pairs)return false;
  q.r[1]=offset(0,2);q.r[4]=0xb30;q.r[2]=q.r[6];q.r[3]=q.r[6];q.m[4]=4;q.m[0]=q.m[1]=1;
  if(!move(3,-1))return false;q.b=I(get(Space::x,q.r[3]))*unit;q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);q.y0=post(Space::y,4,1);q.y1=post(Space::y,6,1);q.x1=get(Space::y,0x46ace);scaled=true;q.x0=Word(pairs);
  for(unsigned row=0;row<pairs;++row){
   q.a=2*I(q.y1)*q.y0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[1]);q.y0=post(Space::y,4,1);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);q.x0=post(Space::x,2,1);q.y0=post(Space::y,4,1);if(!put(Space::x,q.r[0],q.y1))return false;
   const auto a=word(q.a);q.a+=2*I(q.x1)*q.x0;if(!put(Space::x,q.r[1],a)||!output(Space::x,3,q.b,1))return false;q.y1=post(Space::y,6,1);
   q.b=2*I(q.y1)*q.y0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.b+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
   q.b+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,1);
   q.b+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[1]);q.y0=post(Space::y,4,1);
   q.b=rounded(q.b+2*I(q.y0)*q.x0);q.x0=post(Space::x,2,1);q.y0=post(Space::y,4,1);if(!put(Space::x,q.r[0],q.y1))return false;
   const auto b=word(q.b);q.b+=2*I(q.x1)*q.x0;if(!put(Space::x,q.r[1],b)||!output(Space::x,3,q.a,1))return false;q.y1=post(Space::y,6,1);
  }
  q.m[0]=q.m[1]=q.m[4]=q.m[5];if(!move(6,-1)||!output(Space::x,3,q.b,1))return false;scaled=false;return this->marshal(false);
 }
 bool secondSplit()noexcept{
  const auto frames=count(0x4856c);if(!frames)return false;q.r[1]=offset(0,2);q.r[4]=0xb30;q.m[4]=4;q.m[0]=q.m[1]=1;
  q.y1=get(Space::y,0x46ace);q.x1=get(Space::y,q.r[6]);q.y0=post(Space::y,4,1);q.x0=Word(frames);
  for(unsigned row=0;row<frames;++row){
   q.a=2*I(q.x1)*q.y0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[1]);q.y0=post(Space::y,4,1);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);if(!put(Space::x,q.r[0],q.x1))return false;q.y0=post(Space::y,4,1);
   q.a=shifted(q.a,1);q.x0=post(Space::x,6,1);q.b=2*I(q.x0)*q.y1;q.x1=post(Space::y,6,-1);
   if(!put(Space::x,q.r[1],word(q.a))||!put(Space::x,q.r[6],word(q.a))||!put(Space::y,q.r[6],word(q.b))||!move(6,1))return false;
  }
  q.m[1]=q.m[0]=q.m[4]=q.m[5];return this->marshal(false);
 }
 bool serialBypass()noexcept{
  q.y1=word(q.a);q.r[1]=q.r[6];q.a=2*I(0x5a7efa)*q.y1;const auto pairs=count(0x4856e);if(!pairs)return false;q.x0=Word(pairs);q.y1=word(q.a);
  for(unsigned row=0;row<pairs;++row){q.x1=post(Space::x,1,1);q.a=2*I(q.y1)*q.x1;q.x1=post(Space::x,1,1);q.b=2*I(q.y1)*q.x1;if(!output(Space::x,6,q.a,1)||!output(Space::x,6,q.b,1))return false;}
  return this->marshal(false);
 }
 bool serialPositive()noexcept{
  const auto pairs=count(0x4856e);if(!pairs)return false;q.y1=word(q.a);q.a=2*I(0x5a7efa)*q.y1;q.r[1]=offset(0,2);q.r[4]=0xb30;q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);q.r[2]=q.r[6];q.m[4]=4;q.m[0]=q.m[1]=1;
  q.x1=post(Space::x,2,1);q.y1=word(q.a);if(!move(6,-1))return false;q.b=I(get(Space::x,q.r[6]))*unit;q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);q.y0=post(Space::y,4,1);scaled=true;q.x0=Word(pairs);
  for(unsigned row=0;row<pairs;++row){
   q.a=2*I(q.x1)*q.y0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[1]);q.y0=post(Space::y,4,1);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);if(!put(Space::x,q.r[0],q.x1))return false;q.y0=post(Space::y,4,1);q.x0=post(Space::x,2,1);
   if(!output(Space::x,6,q.b,1))return false;const auto a=word(q.a);q.a+=2*I(q.y1)*q.x1;if(!put(Space::x,q.r[1],a))return false;
   q.b=2*I(q.y0)*q.x0;q.x1=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.b+=2*I(q.x1)*q.y0;q.x1=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
   q.b+=2*I(q.x1)*q.y0;q.x1=post(Space::x,1,1);q.y0=post(Space::y,4,1);
   q.b+=2*I(q.x1)*q.y0;q.x1=get(Space::x,q.r[1]);q.y0=post(Space::y,4,1);
   q.b=rounded(q.b+2*I(q.x1)*q.y0);if(!put(Space::x,q.r[0],q.x0))return false;q.y0=post(Space::y,4,1);q.x1=post(Space::x,2,1);
   if(!output(Space::x,6,q.a,1))return false;const auto b=word(q.b);q.b+=2*I(q.x0)*q.y1;if(!put(Space::x,q.r[1],b))return false;
  }
  q.m[0]=q.m[1]=q.m[4]=q.m[5];if(!output(Space::x,6,q.b,1))return false;scaled=false;return this->marshal(false);
 }
 bool serialNegative()noexcept{
  const auto frames=count(0x4856c);if(!frames)return false;q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);q.r[5]=0xe;q.y0=0x7fffff;q.b=q.a;q.x0=word(q.a);q.a=2*I(q.y0)*q.x0;if(q.a<0)q.a=-q.a;q.b+=I(0x400000)*unit;
  if(!put(Space::x,q.r[5],word(q.b))||!put(Space::y,q.r[5],word(q.a)))return false;
  q.r[1]=offset(0,2);q.r[4]=0xb30;q.m[4]=4;q.m[0]=q.m[1]=1;scaled=true;q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);q.y1=get(Space::x,q.r[6]);q.y0=get(Space::y,q.r[6]);if(!move(6,1))return false;
  q.a=2*I(q.y1)*q.x1;q.a+=2*I(q.y0)*q.x0;q.x0=Word(frames);q.y0=post(Space::y,4,1);q.x1=word(q.a);
  for(unsigned row=0;row<frames;++row){
   q.a=2*I(q.x1)*q.y0;q.x0=post(Space::x,0,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[0]);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=post(Space::x,1,1);q.y0=post(Space::y,4,1);
   q.a+=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[1]);q.y0=post(Space::y,4,1);
   q.a=rounded(q.a+2*I(q.y0)*q.x0);if(!put(Space::x,q.r[0],q.x1))return false;q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);
   q.y1=get(Space::x,q.r[6]);q.y0=get(Space::y,q.r[6]);if(!move(6,-1))return false;
   const auto a=word(q.a);q.a=2*I(q.y1)*q.x1;if(!put(Space::x,q.r[1],a))return false;q.y1=a;
   q.a+=2*I(q.y0)*q.x0;const auto displacement=Word(dsp_lab::sign_extend(q.n[6],24));if(!put(Space::x,q.r[6],q.y1)||!move(6,displacement))return false;
   q.y0=post(Space::y,4,1);q.x1=word(q.a);
  }
  if(!move(6,-1))return false;q.m[0]=q.m[1]=q.m[4]=q.m[5];scaled=false;return this->marshal(false);
 }
 bool second(unsigned callback)noexcept{
  if(callback==0xb2b)return secondParallel();if(callback==0x5021d)return secondSplit();
  if(callback!=0xaf1){status=Status::unsupportedEntry;return false;}q.a=I(get(Space::y,0x46ace))*unit;
  if(q.a>=I(0x7ff000)*unit)return serialBypass();if(q.a>0)return serialPositive();if(q.a<0)return serialNegative();return secondZero();
 }
 bool first(unsigned callback)noexcept{
  if(callback==0xa91||callback==0xa92)return firstOrdinary();
  if(callback==0xac5)return firstCascade();if(callback==0x50201)return firstSplit();status=Status::unsupportedEntry;return false;
 }
};
} // namespace detail
template<class Read,class Advance>Status processClassicFirstSource(unsigned callback,Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::ClassicVisit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.first(callback))return v.status;output=pending;registers=next;return Status::applied;
}
template<class Read,class Advance>Status processClassicSecondSource(unsigned callback,Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::ClassicVisit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.second(callback))return v.status;output=pending;registers=next;return Status::applied;
}
template<class Read,class Advance>Status processFirstFilter(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::ClassicVisit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.firstFilter())return v.status;output=pending;registers=next;return Status::applied;
}
template<class Read,class Advance>Status processSecondFilter(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::ClassicVisit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.secondFilter())return v.status;output=pending;registers=next;return Status::applied;
}
} // namespace virion::ti2::canonical_filter

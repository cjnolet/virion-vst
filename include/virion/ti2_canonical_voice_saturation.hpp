#pragma once
#include "ti2_canonical_classic_filter.hpp"
#include <dsp_lab/runtime_division.hpp>
namespace virion::ti2::canonical_filter {
namespace detail {
template<class Read,class Advance,class WriteJournal=Journal>struct SaturationVisit:ClassicVisit<Read,Advance,WriteJournal>{
 using Base=ClassicVisit<Read,Advance,WriteJournal>;using Base::q;using Base::status;using Base::get;using Base::put;using Base::getAt;using Base::putAt;using Base::move;using Base::offset;using Base::post;using Base::word;using Base::hi;using Base::high;using Base::output;using Base::count;using Base::scaled;
 SaturationVisit(const Read&r,const Advance&a,WriteJournal&j,Registers&regs)noexcept:Base{r,a,j,regs}{}
 static Word field(I a)noexcept{return Word(dsp_lab::sign_extend(hi(a),24));}
 static Word low(I a)noexcept{return Word(dsp_lab::sign_extend(std::uint64_t(a)&0xffffffu,24));}
 // P B62 and 50297 share the original paired table-curve pipeline. Shaper
 // changes only the explicit input A1 field extraction after ASL6.
 bool curve(bool shaper)noexcept{
  q.a=I(getAt(Space::y,4,0x25))*unit;q.r[4]=0xe;q.r[5]=q.r[6];q.r[0]=q.r[6];q.x0=getAt(Space::x,1,0x27);
  if(!put(Space::y,q.r[4],word(q.a))||!putAt(Space::y,4,1,q.x0))return false;q.x1=getAt(Space::x,1,0x25);
  const auto input=[&](){if(shaper){q.a=shifted(I(post(Space::x,0,1))*unit,6);q.x0=field(q.a);}else q.x0=post(Space::x,0,1);};
  if(shaper){input();q.a=I(get(Space::y,q.r[4]))*unit;}else q.x0=post(Space::x,0,1);
  q.a+=2*I(q.x1)*q.x0;if(!move(5,-1))return false;q.b=I(get(Space::x,q.r[5]))*unit;
  q.r[1]=hi(q.a);q.a=high(q.a,hi(q.a)<<1);q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);
  q.y0=low(q.a);input();q.a=I(get(Space::y,q.r[4]))*unit;q.a+=2*I(q.x1)*q.x0;q.x0=post(Space::x,1,1);
  const auto pairs=count(0x4856e);if(!pairs)return false;q.y1=Word(pairs);
  for(unsigned row=0;row<pairs;++row)for(unsigned half=0;half<2;++half){
   const unsigned target=half?1:2;const unsigned previous=half?2:1;q.r[target]=hi(q.a);q.a=high(q.a,hi(q.a)<<1);
   const auto oldB=word(q.b);q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);q.b=I(q.x0)*unit;if(!put(Space::x,q.r[5],oldB)||!move(5,1))return false;
   q.b-=2*I(q.y0)*q.x0;q.x0=get(Space::x,q.r[previous]);q.y1=post(Space::y,4,1);
   q.b+=2*I(q.y0)*q.x0;q.y0=low(q.a);
   if(shaper){input();const auto x0=field(q.a);q.a=I(q.y1)*unit;q.x0=x0;const auto b=word(q.b);q.y1=post(Space::y,4,-1);q.a+=2*I(q.x1)*q.x0;q.x0=b;}
   else{const auto y1=q.y1;q.x0=post(Space::x,0,1);q.y1=post(Space::y,4,-1);q.a=I(y1)*unit+2*I(q.x1)*q.x0;q.x0=word(q.b);}
   q.b=2*I(q.x0)*q.y1;q.x0=post(Space::x,target,1);
  }
  return put(Space::x,q.r[5],word(q.b));
 }
 bool digital()noexcept{
  q.y1=getAt(Space::x,1,0x26);q.y0=getAt(Space::x,1,0x27);q.r[1]=offset(6,1);q.n[1]=q.n[6];const auto pairs=count(0x4856e);if(!pairs)return false;q.x0=Word(pairs);
  for(unsigned row=0;row<pairs;++row){
   q.x1=get(Space::x,q.r[6]);q.a=2*I(q.y1)*q.x1;q.x0=get(Space::x,q.r[1]);q.a=shifted(q.a,6);q.b=shifted(2*I(q.x0)*q.y1,6);
   q.a=I(word(q.a))*unit;q.b=I(word(q.b))*unit;q.a=shifted(q.a,4);q.b=shifted(q.b,4);q.x1=word(q.a);q.x0=word(q.b);
   q.a=shifted(2*I(q.x1)*q.y0,2);q.b=shifted(2*I(q.y0)*q.x0,2);
   if(!output(Space::x,6,q.a,Word(dsp_lab::sign_extend(q.n[6],24)))||!output(Space::x,1,q.b,Word(dsp_lab::sign_extend(q.n[1],24))))return false;
  }return status==Status::applied;
 }
 bool bitReducer()noexcept{
  q.a=shifted(I(getAt(Space::y,4,0x26))*unit,1);q.x0=-0x800000;q.a+=I(q.x0)*unit;if(q.a<0)q.a=0;
  q.y0=word(q.a);q.a=I(0x46ca1)*unit+16*I(q.y0);if(!this->interpolate())return false;q.y1=word(q.a);q.b=I(0x800)*unit;
  const auto divided=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(q.b)&0xffffffffffffffULL,false,false,false},q.y1,24);
  if(!divided){status=Status::unsupportedInstruction;return false;}q.b=dsp_lab::sign_extend(divided->accumulator,56);q.x1=low(q.b);
  const auto frames=count(0x4856c);if(!frames)return false;q.y0=Word(frames);q.x0=getAt(Space::x,1,0x27);q.a=2*I(q.x1)*q.x0;q.x1=word(q.a);
  for(unsigned row=0;row<frames;++row){q.x0=get(Space::x,q.r[6]);q.a=dsp_lab::runtime::detail::floorShiftI64<10>(2*I(q.x0)*q.y1);q.a=this->rounded(q.a);q.x0=word(q.a);q.a=shifted(2*I(q.x1)*q.x0,22);if(!output(Space::x,6,q.a,1))return false;}
  return status==Status::applied;
 }
 bool follow(bool rate)noexcept{
  q.r[2]=program_context::bits(get(Space::x,2));q.a=I(getAt(Space::x,2,0x2e))*unit-I(0x3c0000)*unit;q.x0=getAt(Space::x,1,-8);q.a+=2*I(q.x0)*0x400000;
  if(rate){q.x0=0x3e0000;q.y0=word(q.a);q.a=shifted(2*I(q.y0)*q.x0,2);}
  else{q.x1=0x225000;q.x0=word(q.a);q.a=shifted(2*I(q.x1)*q.x0,1);}q.y1=word(q.a);return status==Status::applied;
 }
 bool rateReducer(bool tracking)noexcept{
  if(tracking){if(!follow(true))return false;}else q.y1=0;
  q.a=-I(getAt(Space::y,4,0x26))*unit;q.x0=-0x800000;q.a-=I(q.x0)*unit;q.a=shifted(q.a,1);
  // P1B9 field shift (defined by the original callback, preserving A0/A2).
  q.y0=word(q.a);q.a+=2*I(q.y0)*0x10000;q.a+=2*I(q.y0)*0x200;q.a+=I(q.y1)*unit;if(q.a<0)q.a=0;q.y0=word(q.a);q.a=I(0x46caa)*unit;q.x0=0x16;q.a+=2*I(q.y0)*q.x0;
  if(!this->interpolate())return false;
  const bool compensate=q.a<I(0x400000)*unit;if(!compensate)q.a=shifted(q.a,1);q.x1=word(q.a);q.x0=get(Space::x,0x484b5);
  if(compensate)q.a=shifted(2*I(q.x1)*q.x0,1);q.x1=word(q.a);
  q.a=I(getAt(Space::x,0,0x21))*unit;q.y1=getAt(Space::x,0,0x22);const auto frames=count(0x4856c);if(!frames)return false;q.y0=Word(frames);
  for(unsigned row=0;row<frames;++row){q.b=I(q.y1)*unit;q.a+=I(q.x1)*unit;const bool carry=(hi(q.a)&0x800000u)!=0;q.a=high(q.a,hi(q.a)&0x7fffffu);if(carry)q.y1=get(Space::x,q.r[6]);const auto b=word(q.b);q.b=I(q.y1)*unit;if(!put(Space::x,q.r[6],b)||!move(6,1))return false;}
  return putAt(Space::x,0,0x21,word(q.a))&&putAt(Space::x,0,0x22,q.y1);
 }
 bool filterCoefficient()noexcept{
  q.x0=get(Space::x,0x484b7);q.a+=I(q.x0)*unit;if(q.a<0)q.a=0;q.y1=0x1f00;q.x0=word(q.a);q.a=dsp_lab::runtime::detail::floorShiftI64<8>(2*I(q.x0)*q.y1);
  q.y1=word(q.a);q.b=I(0x46cc1)*unit;q.a=high(q.a,unsigned(std::uint64_t(q.a)&0xffffffu));q.b+=2*I(q.y1)*unit;q.r[2]=program_context::bits(word(q.b));q.a=high(q.a,hi(q.a)>>1);q.y1=field(q.a);
  q.x0=post(Space::y,2,1);q.y0=post(Space::y,2,1);q.a=I(post(Space::y,2,1))*unit;q.b=I(get(Space::y,q.r[2]))*unit;q.a-=I(q.x0)*unit;q.b-=I(q.y0)*unit;
  const auto a=word(q.a),b=word(q.b);q.a=I(q.x0)*unit;q.x0=a;q.b=I(q.y0)*unit;q.y0=b;q.a+=2*I(q.x0)*q.y1;q.b+=2*I(q.y1)*q.y0;return status==Status::applied;
 }
 bool filterSource(bool highpass)noexcept{
  if(highpass){q.y0=word(q.a);q.a-=q.b;}else{q.a-=q.b;q.y0=word(q.b);}q.y1=word(q.a);q.b=I(q.x1)*unit;
  return filterPairs(highpass);
 }
 bool filterPairs(bool highpass)noexcept{
  const auto pairs=count(0x4856e,2);if(!pairs)return false;
  q.a=I(pairs-1)*unit;q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);q.r[2]=q.r[6];q.r[5]=pairs-1;scaled=true;
  q.a=(highpass?-2:2)*I(q.y0)*q.x0;q.x1=post(Space::x,6,1);q.a+=2*I(q.x1)*q.y0;q.x0=word(q.b);q.a+=2*I(q.x0)*q.y1;q.x0=post(Space::x,6,1);
  q.b=2*I(q.y0)*q.x0;const auto a=word(q.a);q.b+=(highpass?-2:2)*I(q.x1)*q.y0;q.x1=a;q.b+=2*I(q.y1)*q.x1;q.x1=post(Space::x,6,1);
  for(unsigned row=0;row<pairs-1;++row){
   const auto oldA=word(q.a);q.a=2*I(q.x1)*q.y0;if(!put(Space::x,q.r[2],oldA)||!move(2,1))return false;
   q.a+=(highpass?-2:2)*I(q.y0)*q.x0;q.x0=word(q.b);q.a+=2*I(q.x0)*q.y1;q.x0=post(Space::x,6,1);
   const auto oldB=word(q.b);q.b=2*I(q.y0)*q.x0;if(!put(Space::x,q.r[2],oldB)||!move(2,1))return false;
   const auto current=word(q.a);q.b+=(highpass?-2:2)*I(q.x1)*q.y0;q.x1=current;q.b+=2*I(q.y1)*q.x1;q.x1=post(Space::x,6,1);
  }
  if(!output(Space::x,2,q.a,1)||!output(Space::x,2,q.b,1))return false;q.x1=word(q.b);if(!move(6,-1))return false;scaled=false;return status==Status::applied;
 }
 bool filter(bool highpass,bool tracking)noexcept{
  if(tracking){if(!follow(false))return false;}else q.y1=0;q.a=I(getAt(Space::y,4,0x26))*unit;q.x0=-0x800000;
  if(highpass){q.a=shifted(q.a,1);q.a+=I(q.x0)*unit;}else{q.a=-q.a-I(q.x0)*unit;q.a=shifted(q.a,1);}
  q.a+=I(q.y1)*unit;if(q.a<0)q.a=0;if(!filterCoefficient())return false;q.x0=getAt(Space::x,0,0x21);q.x1=getAt(Space::x,0,0x22);
  return filterSource(highpass)&&putAt(Space::x,0,0x21,q.x0)&&putAt(Space::x,0,0x22,q.x1);
 }
 bool rectifier()noexcept{
  q.a=I(getAt(Space::y,4,0x26))*unit;q.x0=0x7e0000;q.a-=I(q.x0)*unit;if(q.a>=0)q.a=shifted(q.a,1);q.a+=I(q.x0)*unit;
  q.x0=0x400000;q.a-=I(q.x0)*unit;q.b=I(0x400000)*unit;if(q.a<0)q.a=0;q.b+=q.a;q.y1=word(q.b);q.a=shifted(q.a,1);
  q.x0=0x400000;q.a-=I(q.x0)*unit;q.a=-shifted(q.a,1);q.x1=word(q.a);const auto frames=count(0x4856c);if(!frames)return false;q.x0=Word(frames);
  for(unsigned row=0;row<frames;++row){q.x0=get(Space::x,q.r[6]);q.a=shifted(2*I(q.x0)*q.y1,1);q.x0=word(q.a);if(q.a>0)q.a=2*I(q.x1)*q.x0;if(!output(Space::x,6,q.a,1))return false;}
  q.a=0;if(!filterCoefficient())return false;q.x0=getAt(Space::x,0,0x21);q.x1=getAt(Space::x,0,0x22);
  return filterSource(true)&&putAt(Space::x,0,0x21,q.x0)&&putAt(Space::x,0,0x22,q.x1);
 }
 bool callback(unsigned entry)noexcept{
  if(entry==0x101)return status==Status::applied;if(entry==0x502e6)return rectifier();if(entry==0x5036d||entry==0x50376||entry==0x5037f||entry==0x50388)return filter(entry==0x5037f||entry==0x50388,entry==0x50376||entry==0x50388);
  if(entry==0xb62)return curve(false);if(entry==0x50297)return curve(true);if(entry==0x502cd)return digital();if(entry==0x50305)return bitReducer();if(entry==0x50328||entry==0x50339)return rateReducer(entry==0x50328);status=Status::unsupportedEntry;return false;
 }
 bool dispatch()noexcept{q.r[2]=program_context::bits(getAt(Space::x,1,0x24));q.a=I(getAt(Space::x,1,0x1f))*unit;if(status!=Status::applied)return false;return word(q.a)==0x4ffd2?true:callback(q.r[2]);}
};
}
template<class Read,class Advance>Status processVoiceSaturation(unsigned callback,Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::SaturationVisit<Read,Advance> visit{read,advance,pending,next};if(!visit.valid()||!visit.callback(callback))return visit.status;output=pending;registers=next;return Status::applied;
}
template<class Read,class Advance>Status dispatchVoiceSaturation(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::SaturationVisit<Read,Advance> visit{read,advance,pending,next};if(!visit.valid()||!visit.dispatch())return visit.status;output=pending;registers=next;return Status::applied;
}
}

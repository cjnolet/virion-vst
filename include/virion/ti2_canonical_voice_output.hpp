#pragma once
#include "ti2_canonical_voice_saturation.hpp"
namespace virion::ti2::canonical_filter {
namespace detail {
template<class Read,class Advance,class WriteJournal=Journal>struct OutputVisit:SaturationVisit<Read,Advance,WriteJournal>{
 using Base=SaturationVisit<Read,Advance,WriteJournal>;using Base::q;using Base::status;using Base::get;using Base::put;using Base::getAt;using Base::putAt;using Base::move;using Base::offset;using Base::post;using Base::word;using Base::hi;using Base::high;using Base::output;using Base::count;
 OutputVisit(const Read&r,const Advance&a,WriteJournal&j,Registers&regs)noexcept:Base{r,a,j,regs}{}
 bool drive()noexcept{
  q.b=I(getAt(Space::x,1,0x23))*unit;q.x1=0x400000;if(!q.b)return status==Status::applied;
  q.a=I(get(Space::y,0xb))*unit;q.x0=getAt(Space::y,4,-0x26);
  if(program_context::bits(q.x0)&0x20000u){q.b=I(getAt(Space::x,1,-0x26))*unit;if(q.b<I(0x4f549)*unit)q.a-=I(q.x1)*unit;}
  q.a+=I(q.x1)*unit;q.b=I(getAt(Space::x,1,0x23))*unit;q.y0=word(q.a);const bool negative=q.b<0;q.a=I(0x7fffff)*unit;if(negative)q.a-=I(q.y0)*unit;else q.a=I(q.y0)*unit;
  q.y0=word(q.a);if(q.b<0)q.b=-q.b;q.a=I(0x7fffff)*unit-q.b;q.x0=word(q.b);q.y1=word(q.a);q.a=2*I(q.y0)*q.x0;
  // P244/P1B9 preserve the exact current lookup and original fraction.
  q.y0=word(q.a);q.a+=2*I(q.y0)*0x10000;q.a+=2*I(q.y0)*0x200;q.y0=word(q.a);q.a=I(0x46d05)*unit+64*I(q.y0);
  if(!this->interpolate())return false;q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);q.a+=I(q.y0)*(unit/2);q.a+=I(q.y1)*unit;q.x0=0x400000;q.a-=I(q.x0)*unit;q.a=shifted(q.a,1);if(q.a<0)q.a=0;
  q.x1=getAt(Space::x,0,0x1f);if(!put(Space::y,0xe,word(q.a)))return false;q.a-=I(q.x1)*unit;q.y1=get(Space::y,0x55fda);
  auto shift=program_context::bits(q.y1)&63u;q.a=shift>=56?(q.a<0?-1:0):filterFloor(q.a,I{1}<<shift);q.b=I(q.x1)*unit;q.x1=word(q.a);q.b+=I(q.x1)*unit;
  q.x0=word(q.b);q.y1=post(Space::y,6,1);q.a=2*I(q.x0)*q.y1;const auto iterations=count(0x4856d);if(!iterations)return false;q.y0=Word(iterations);
  for(unsigned i=0;i<iterations;++i){q.x0=word(q.b);q.b+=I(q.x1)*unit;q.y1=post(Space::y,6,-1);const auto a=word(q.a);q.a=2*I(q.x0)*q.y1;if(!put(Space::y,q.r[6],a)||!move(6,Word(dsp_lab::sign_extend(q.n[6],24))))return false;}
  if(!putAt(Space::x,0,0x1f,word(q.b))||!move(6,-1)||!output(Space::y,6,q.a,1))return false;
  q.b=I(getAt(Space::x,1,0x20))*unit;if(word(q.b)!=0x50201)return status==Status::applied;
  q.a=I(get(Space::y,0xe))*unit;q.y1=getAt(Space::x,0,0x20);q.x1=get(Space::y,0x55fda);q.a-=I(q.y1)*unit;shift=program_context::bits(q.x1)&63u;q.a=shift>=56?(q.a<0?-1:0):filterFloor(q.a,I{1}<<shift);
  q.b=I(q.y1)*unit;q.y1=word(q.a);q.b+=I(q.y1)*unit;q.x1=post(Space::x,6,1);q.y0=word(q.b);q.a=2*I(q.x1)*q.y0;q.y0=Word(iterations);
  for(unsigned i=0;i<iterations;++i){q.y0=word(q.b);q.b+=I(q.y1)*unit;q.x1=post(Space::x,6,-1);const auto a=word(q.a);q.a=2*I(q.x1)*q.y0;if(!put(Space::x,q.r[6],a)||!move(6,Word(dsp_lab::sign_extend(q.n[6],24))))return false;}
  return putAt(Space::x,0,0x20,word(q.b))&&move(6,-1)&&output(Space::x,6,q.a,1);
 }
 bool dirtySource()noexcept{
  q.a=I(getAt(Space::x,0,0))*unit;q.b=I(get(Space::y,0x3a))*unit;const bool low=q.a<I(0x7f0000)*unit;if(low)q.b=0;if(!put(Space::y,0x3a,word(q.b)))return false;if(low)return status==Status::applied;
  q.a=dsp_lab::runtime::detail::floorShiftI64<1>(I(getAt(Space::x,1,-0x40))*unit);q.x1=get(Space::x,q.r[6]);q.y1=word(q.a);q.b=2*I(q.y1)*q.x1;const auto iterations=count(0x4856d);if(!iterations)return false;q.y0=Word(iterations);
  for(unsigned i=0;i<iterations;++i){q.a+=I(q.y1)*unit;if(!output(Space::x,6,q.b,1))return false;q.x1=get(Space::x,q.r[6]);q.y0=word(q.a);q.b=2*I(q.x1)*q.y0;q.a=I(q.y0)*unit;}
  return output(Space::x,6,q.b,1);
 }
 bool rampSegment(unsigned iterations,bool first)noexcept{
  if(!first){q.a=I(post(Space::y,6,1))*unit;const auto b=word(q.b);q.b=wrap(q.b+I(q.x1)*unit);q.y1=b;q.x0=post(Space::x,0,1);q.a=this->rounded(q.a-2*I(q.x0)*q.y1);q.y0=post(Space::y,6,-1);}
  for(unsigned i=0;i<iterations;++i){const auto b=word(q.b);q.b=wrap(q.b+I(q.x1)*unit);q.y1=b;q.x0=post(Space::x,0,1);const auto a=word(q.a);q.a=I(q.y0)*unit;if(!put(Space::y,q.r[6],a)||!move(6,2))return false;q.a=this->rounded(q.a-2*I(q.x0)*q.y1);q.y0=post(Space::y,6,-1);}
  return put(Space::y,q.r[6],word(q.a));
 }
 bool constantPairs(bool first)noexcept{
  if(!first){q.b=I(get(Space::y,0x34))*unit+unit;q.r[6]=program_context::bits(get(Space::x,q.r[4]));}
  if(first){q.y0=post(Space::y,6,1);q.a=I(q.y0)*unit;q.b=I(q.n[5])*unit+unit;q.n[6]=2;}
  const bool odd=hi(q.b)&1u;q.b=high(q.b,hi(q.b)&0xfffffeu);
  if(odd){if(first){q.x0=post(Space::x,0,1);q.a=this->rounded(q.a-2*I(q.x0)*q.y1);q.y0=post(Space::y,6,-1);if(!output(Space::y,6,q.a,2))return false;}
   else{q.a=I(get(Space::y,q.r[6]))*unit;q.a=this->rounded(q.a-2*I(q.x0)*q.y1);q.x0=post(Space::x,0,1);if(!output(Space::y,6,q.a,1))return false;}}
  q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);if(!first)q.a=I(post(Space::y,6,1))*unit;q.b-=unit;if(q.b<0)return status==Status::applied;
  if(first){q.a=I(q.y0)*unit;q.x0=post(Space::x,0,1);}q.n[5]=program_context::bits(word(q.b));q.a=this->rounded(q.a-2*I(q.x0)*q.y1);q.x0=post(Space::x,0,1);q.b=I(post(Space::y,6,-1))*unit;
  const auto a=word(q.a);q.b=this->rounded(q.b-2*I(q.x0)*q.y1);if(!put(Space::y,q.r[6],a)||!move(6,2))return false;q.x0=post(Space::x,0,1);q.a=I(post(Space::y,6,-1))*unit;
  for(unsigned i=0;i<q.n[5];++i){const auto b=word(q.b);q.a=this->rounded(q.a-2*I(q.x0)*q.y1);if(!put(Space::y,q.r[6],b)||!move(6,2))return false;q.x0=post(Space::x,0,1);q.b=I(post(Space::y,6,-1))*unit;
   const auto a2=word(q.a);q.b=this->rounded(q.b-2*I(q.x0)*q.y1);if(!put(Space::y,q.r[6],a2)||!move(6,2))return false;q.x0=post(Space::x,0,1);q.a=I(post(Space::y,6,-1))*unit;}
  return put(Space::y,q.r[6],word(q.b));
 }
 bool insert()noexcept{
  q.a=I(get(Space::x,0x54139))*unit+I(q.y1)*unit;q.x1=0x600;q.n[0]=program_context::bits(q.y1);if(q.a>=I(q.x1)*unit)q.a-=I(q.x1)*unit;
  q.b=I(q.x1)*unit;q.n[6]=program_context::bits(get(Space::x,q.r[4]));q.r[6]=program_context::bits(word(q.a));q.b-=q.a;q.a=I(q.y0)*unit;if(q.b>I(q.y0)*unit)q.b=I(q.y0)*unit;
  q.a-=q.b;if(!move(0,Word(dsp_lab::sign_extend(q.n[0],24))))return false;q.a-=unit;q.b-=unit;if(!put(Space::y,0x34,word(q.a)))return false;q.n[5]=program_context::bits(word(q.b));
  if(q.n[5]>512){status=Status::invalidCount;return false;}q.x1=get(Space::x,q.r[2]);q.y0=get(Space::x,0x1f86);q.a=this->rounded(2*I(q.x1)*q.y0);q.b=I(get(Space::x,q.r[3]))*unit;
  if(!output(Space::x,3,q.a,1))return false;q.a=-q.a;q.r[5]=program_context::bits(post(Space::x,3,1));q.b=-q.b;if(!move(6,Word(dsp_lab::sign_extend(q.n[6],24))))return false;
  if(q.b>=I(0x800000)*unit||q.b< -I(0x800000)*unit)q.b=q.a;q.a-=q.b;const auto shift=program_context::bits(q.x0)&63u;q.a=shift>=56?(q.a<0?-1:0):filterFloor(q.a,I{1}<<shift);
  if(!q.a){q.y1=word(q.b);if(!q.b){q.a=I(get(Space::x,0x545fd))*unit;if(!q.a)return status==Status::applied;q.a=0;}else return constantPairs(true)&&constantPairs(false);}
  const auto oldB=word(q.b);q.b=wrap(q.b+q.a);q.x0=post(Space::x,0,1);q.y1=oldB;q.y0=post(Space::y,6,1);q.x1=word(q.a);q.a=I(q.y0)*unit;q.y0=post(Space::y,6,-1);q.a=this->rounded(q.a-2*I(q.x0)*q.y1);q.n[6]=2;
  if(!rampSegment(q.n[5],true))return false;q.a=I(get(Space::y,0x34))*unit;q.r[6]=program_context::bits(get(Space::x,q.r[4]));if(q.a<0)return status==Status::applied;q.n[5]=program_context::bits(word(q.a));return rampSegment(q.n[5],false);
 }
 bool vector()noexcept{
  q.x1=getAt(Space::x,2,0x2a);q.a=0;if(!put(Space::y,0x3a,q.x1)||!putAt(Space::x,2,0x2a,0))return false;q.x0=0x50201;q.b=I(getAt(Space::x,1,0x20))*unit;q.n[2]=0x24;if(word(q.b)!=q.x0)return voice();
  q.x0=getAt(Space::y,0,0x30);if(!put(Space::y,0xe,q.x0))return false;q.x0=0x7fffff;if(!putAt(Space::y,0,0x30,q.x0)||!voice())return false;
  q.r[0]=program_context::bits(get(Space::x,2));q.r[2]=program_context::bits(get(Space::y,2));q.r[1]=program_context::bits(get(Space::x,0));q.r[4]=program_context::bits(get(Space::y,0));q.x0=-0x800000;
  if(!putAt(Space::y,0,0x30,q.x0))return false;q.n[2]=0x27;const auto frames=count(0x4856c);if(!frames)return false;q.x0=Word(frames);
  for(unsigned i=0;i<frames;++i){q.x0=get(Space::y,q.r[6]);if(!put(Space::x,q.r[6],q.x0)||!move(6,1))return false;}
  if(!voice())return false;q.r[0]=program_context::bits(get(Space::x,2));q.x0=get(Space::y,0xe);return putAt(Space::y,0,0x30,q.x0);
 }
 bool voice()noexcept{
  q.a=I(get(Space::y,0x3a))*unit;if(q.a&&!dirtySource())return false;
  q.x1=getAt(Space::y,0,0x30);q.b=2*I(0x200000)*q.x1;q.x0=getAt(Space::x,2,0x23);if(q.b<0)q.b=-q.b;q.y0=get(Space::y,7);
  if(!put(Space::x,0x5413a,q.y0))return false;q.a=I(getAt(Space::y,4,0x111))*unit;q.a+=2*I(q.y0)*q.x0;if(!move(2,Word(dsp_lab::sign_extend(q.n[2],24))))return false;q.y0=word(q.b);q.x1=get(Space::x,q.r[2]);q.x0=get(Space::x,0x1f86);
  const auto amplitude=word(q.a);if(!put(Space::x,q.r[2],q.x0)||!move(2,1))return false;q.y1=amplitude;q.a-=2*I(q.y1)*q.y0;q.x0=post(Space::x,2,1);q.y0=post(Space::x,2,-1);
  const auto a=word(q.a);q.a=this->rounded(2*I(q.x1)*q.x0);q.y1=a;q.b=this->rounded(2*I(q.x1)*q.y0);q.x0=get(Space::y,0x3a);const bool dirty=program_context::bits(q.x0)&1u;q.x0=-0x800000;if(dirty)q.a=q.b=I(q.x0)*unit;
  if(!put(Space::x,0x46d01,word(q.a))||!put(Space::x,0x46d03,word(q.b)))return false;
  q.a=I(getAt(Space::y,4,0x2b))*unit;q.x0=getAt(Space::x,1,0x2d);q.y0=get(Space::y,0xc);q.a+=4*I(q.y0)*q.x0;q.x0=getAt(Space::x,0,0x2f);q.y0=getAt(Space::y,4,0x2c);q.a+=4*I(q.y0)*q.x0;
  q.x0=getAt(Space::y,0,0x30);q.y0=getAt(Space::y,4,0x2d);q.b=2*I(q.y0)*q.x0;const auto panBefore=word(q.a);q.b+=2*I(q.y0)*q.x0;q.x0=panBefore;q.b=I(word(q.b))*unit;q.a+=q.b;if(q.b<0)q.b=-q.b;
  q.r[5]=0xb43;q.y0=word(q.b);q.a+=2*I(q.y0)*q.x0;q.y0=word(q.a);const bool negative=q.a<0;q.a=I(get(Space::x,q.r[5]))*unit;q.b=I(get(Space::y,q.r[5]))*unit;if(!move(5,1))return false;
  q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);if(!move(5,1))return false;if(!negative){q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);}
  q.a+=2*I(q.x1)*q.y0;q.x1=word(q.a);q.b+=2*I(q.y0)*q.x0;q.x0=word(q.b);q.a=2*I(q.y1)*q.x1;q.b=2*I(q.x0)*q.y1;
  if(!output(Space::x,2,q.a,1)||!output(Space::x,2,q.b,-1)||!put(Space::x,0xf,Word(q.r[6]))||!put(Space::y,0xf,Word(dsp_lab::sign_extend(q.m[6],24))))return false;q.m[6]=q.m[1];
  for(unsigned channel=0;channel<2;++channel){
   if(channel&&!move(2,1))return false;q.y1=get(Space::y,0x48571);q.x0=get(Space::y,0x4856f);q.y0=get(Space::y,0x4856c);q.r[0]=0xc00;q.r[3]=channel?0x46d03:0x46d01;q.r[4]=channel?0x1f51:0x1f50;
   if(!insert())return false;if(q.r[5]!=(channel?0xbf7u:0xbe8u)){status=Status::unsupportedEntry;return false;}
  }
  q.r[6]=program_context::bits(get(Space::x,0xf));q.m[6]=program_context::bits(get(Space::y,0xf));q.n[6]=2;return status==Status::applied;
 }
};
}
template<class Read,class Advance>Status processVoiceDrive(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::OutputVisit<Read,Advance> visit{read,advance,pending,next};if(!visit.valid()||!visit.drive())return visit.status;output=pending;registers=next;return Status::applied;
}
template<class Read,class Advance>Status processVoiceOutput(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::OutputVisit<Read,Advance> visit{read,advance,pending,next};if(!visit.valid()||!visit.voice())return visit.status;output=pending;registers=next;return Status::applied;
}
}

namespace virion::ti2::canonical_filter {
template<class Read,class Advance>Status processVoiceOutputVector(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::OutputVisit<Read,Advance> visit{read,advance,pending,next};if(!visit.valid()||!visit.vector())return visit.status;output=pending;registers=next;return Status::applied;
}
}

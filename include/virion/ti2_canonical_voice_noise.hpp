#pragma once
#include "ti2_canonical_voice_output.hpp"

namespace virion::ti2::canonical_filter::detail {
// Executing P905/P4FDF2/P4FE33 source preparation. State lives in the same
// canonical memory and provisional journal used by the downstream voice chain.
template<class Read,class Advance,class WriteJournal=Journal>struct NoiseVisit:OutputVisit<Read,Advance,WriteJournal>{
 using Base=OutputVisit<Read,Advance,WriteJournal>;using Base::q;using Base::status;using Base::get;using Base::put;using Base::getAt;using Base::putAt;using Base::move;using Base::post;using Base::word;using Base::count;using Base::hi;using Base::high;
 NoiseVisit(const Read&r,const Advance&a,WriteJournal&j,Registers&regs)noexcept:Base{r,a,j,regs}{}
 // Literal vector geometry and offset publication from530C4/530E1/530E7/530F5.
 // These routines consume executing-DSP clock words; no host-rate geometry
 // or inferred quality/oversampling setting is substituted.
 bool schedule(unsigned entry)noexcept{
  if(entry==0x530e1){q.a=0;q.m[6]=program_context::bits(get(Space::y,0x4856d));return put(Space::y,0x48571,0);}
  if(entry==0x530e7){
   q.n[6]=program_context::bits(get(Space::y,0x4856c));q.r[2]=program_context::bits(get(Space::y,0x48571));q.n[2]=q.n[6];
   if(!move(6,Word(dsp_lab::sign_extend(q.n[6],24))))return false;q.n[6]=2;
   if(!move(2,Word(dsp_lab::sign_extend(q.n[2],24)))||!put(Space::y,0x48571,Word(dsp_lab::sign_extend(q.r[2],24))))return false;
   q.m[6]=program_context::bits(get(Space::y,0x4856d));return status==Status::applied;
  }
  if(entry==0x530c4){
   q.b=I(get(Space::y,0x55fda))*unit;q.x1=get(Space::y,0x56267);if(q.b>I(q.x1)*unit)q.b=I(q.x1)*unit;
   q.y0=get(Space::y,0x16);q.a=I(q.y0)*unit;q.y1=word(q.b);
   if(q.y1<0||q.y1>31){status=Status::invalidCount;return false;}q.a=shifted(q.a,unsigned(q.y1));
  }else if(entry==0x530f5){q.b=I(get(Space::y,0x29))*unit;q.a=I(get(Space::y,0x28))*unit;q.y0=get(Space::y,0x16);}
  else{status=Status::unsupportedEntry;return false;}
  if(!put(Space::y,0x4856f,word(q.b)))return false;q.b-=I(q.y0)*unit;
  if(!put(Space::y,0x4856c,word(q.a)))return false;q.a-=I(q.y0)*unit;q.b-=I(q.y0)*unit;
  if(!put(Space::y,0x4856d,word(q.a)))return false;q.a+=I(q.y0)*unit;
  if(!put(Space::y,0x4856b,word(q.b)))return false;q.a=dsp_lab::runtime::detail::floorShiftI64<1>(q.a);
  if(!put(Space::y,0x4856e,word(q.a)))return false;
  if(entry==0x530c4){q.a=I(get(Space::y,0x55fd9))*unit;q.b=filterFloor(q.a,I{1}<<unsigned(q.y1));q.b-=I(q.y0)*unit;q.a-=I(q.y0)*unit;if(!put(Space::y,0x48570,word(q.b)))return false;q.m[6]=program_context::bits(word(q.a));}
  return status==Status::applied;
 }
 bool excitation()noexcept{
  q.a=I(getAt(Space::y,0,0xd))*unit;q.r[2]=0xc00;if(!q.a)return status==Status::applied;
  if(q.a<0){
   q.a=I(get(Space::y,0x46ac2))*unit;q.b=I(getAt(Space::x,0,0xc))*unit;
   if(q.a<0)q.b=-q.b;else if(!q.a){q.a=I(get(Space::y,q.r[2]))*unit;if(q.a<0)q.b=-q.b;}
   q.a=I(getAt(Space::y,0,0xd))*unit;if(q.a<0)q.a=-q.a;
   if(!putAt(Space::x,0,0xc,word(q.b))||!put(Space::y,0x46ac2,word(q.b))||!putAt(Space::y,0,0xd,word(q.a)))return false;
  }
  const auto frames=count(0x55fd9);if(!frames)return false;q.n[5]=frames;
  q.x0=getAt(Space::x,0,0xc);q.y1=word(q.a);q.b=I(q.x0)*unit;
  for(unsigned i=0;i<frames;++i){q.b=wrap(q.b-2*I(q.x0)*q.y1);q.a=I(get(Space::y,q.r[2]))*unit+I(q.x0)*unit;q.x0=word(q.b);if(!this->output(Space::y,2,q.a,1))return false;}
  if(!putAt(Space::x,0,0xc,q.x0))return false;q.a=I(q.x0)*unit;q.x1=0x100;q.x0=0;
  return (q.a>I(0x100)*unit||q.a< -I(0x100)*unit)||putAt(Space::y,0,0xd,0);
 }
 // P4FE49/P4FE07 share this exact noise-bank feedback recurrence. ROL
 // changes A1 only; retain the accumulator extension and ADD's carry.
 bool feedback(bool white)noexcept{
  if(!white)q.r[0]=program_context::bits(get(Space::y,2));
  if(white)q.y0=word(q.a);q.a=I(post(Space::x,2,1))*unit;q.x0=get(Space::x,q.r[2]);q.m[2]=q.m[6];
  q.y1=get(Space::x,0xf);if(q.y1<1||q.y1>512){status=Status::invalidCount;return false;}
  for(unsigned i=0;i<unsigned(q.y1);++i){
   const auto sum=(std::uint64_t(q.a)&0xffffffffffffffULL)+(std::uint64_t(I(q.x0)*unit)&0xffffffffffffffULL);
   q.a=wrap(I(sum));const auto raw=hi(q.a);
   if(white)q.b=I(get(Space::y,q.r[6]))*unit+2*I(q.y0)*q.x0;
   q.x0=post(Space::x,2,1);
   if(white){if(!put(Space::x,q.r[2],Word(dsp_lab::sign_extend(raw,24))))return false;}
   else if(!put(Space::x,q.r[6],Word(dsp_lab::sign_extend(raw,24)))||!move(6,1))return false;
   q.a=high(q.a,(raw<<1)|unsigned(sum>>56));
   if(white&&!this->output(Space::y,6,q.b,1))return false;
  }
  q.a=high(q.a,hi(q.a)^0xffffffu^0x200u);
  if(!put(Space::x,q.r[2],Word(dsp_lab::sign_extend(hi(q.a),24)))||!move(2,-1))return false;q.m[2]=q.m[1];return status==Status::applied;
 }
 bool colored()noexcept{
  if(!feedback(false))return false;q.x0=get(Space::y,0xf);if(!put(Space::y,0x4856e,q.x0))return false;
  q.x0=0x600000;q.a=2*I(q.y0)*q.x0;q.x0=0x300000;q.a-=I(q.x0)*unit;q.x0=-0x7f0000;q.a=shifted(q.a,1);
  const bool highpass=q.a>0;
  if(!highpass){
   q.a-=I(q.x0)*unit;q.y0=word(q.a);q.a=I(0x46ac4)*unit+8*I(q.y0);
   if(!this->interpolate()||!put(Space::y,0xe,word(q.a)))return false;q.a=I(q.y0)*unit;
  }
  if(!this->filterCoefficient())return false;
  if(highpass){q.x0=getAt(Space::x,0,0xf);q.x1=getAt(Space::x,0,0x10);if(!this->filterSource(true))return false;}
  else{
   q.a-=q.b;q.x0=get(Space::y,0xe);q.x1=word(q.b);q.b=shifted(2*I(q.x1)*q.x0,3);
   q.y1=word(q.a);q.y0=word(q.b);q.b=I(q.x1)*unit;q.x0=getAt(Space::x,0,0xf);q.x1=getAt(Space::x,0,0x10);
   if(!this->filterPairs(false))return false;
  }
  return putAt(Space::x,0,0xf,q.x0)&&putAt(Space::x,0,0x10,q.x1);
 }
 bool noise(bool generateOnly=false)noexcept{
  if(generateOnly){q.b=I(get(Space::y,0x55fd9))*unit;}
  else{q.a=I(getAt(Space::x,1,0x13))*unit;q.r[2]=0x4c000;if(!q.a)return status==Status::applied;q.b=I(get(Space::y,0x55fd9))*unit;}
  if(!put(Space::x,0xf,word(q.b)))return false;q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);if(!put(Space::y,0xf,word(q.b)))return false;
  if(!generateOnly){q.b=I(getAt(Space::y,4,0x13))*unit;q.x0=0x400000;q.y0=word(q.b);if(q.b==I(q.x0)*unit)return feedback(true);q.a=I(getAt(Space::x,1,0x20))*unit;if(q.a==I(0x50201)*unit)q.r[6]=q.r[2];}
  q.x0=get(Space::y,0x4856e);if(!put(Space::x,0xe,q.x0))return false;
  if(generateOnly){q.r[6]=0x4c000;q.r[2]=q.r[6];q.y0=getAt(Space::y,4,0x13);if(!colored())return false;}
  else{q.a=I(getAt(Space::x,1,9))*unit;if(q.a==I(0x6bc)*unit)q.r[6]=q.r[2];else if(!colored())return false;}
  q.x0=get(Space::x,0xe);if(!put(Space::y,0x4856e,q.x0))return false;
  if(generateOnly){q.r[6]=0xc00;q.r[0]=program_context::bits(get(Space::x,2));return status==Status::applied;}
  q.r[0]=q.r[6];q.r[6]=0xc00;q.r[2]=0x4c000;q.y0=getAt(Space::x,1,0x13);
  const auto pairs=count(0xf);if(!pairs)return false;q.x0=Word(pairs);
  for(unsigned i=0;i<pairs;++i){
   q.x1=post(Space::x,0,1);q.a=I(post(Space::y,6,1))*unit;q.a+=2*I(q.x1)*q.y0;
   q.x0=post(Space::x,0,1);q.b=I(post(Space::y,6,-1))*unit;q.b+=2*I(q.y0)*q.x0;
   if(!put(Space::x,q.r[2],q.x1)||!move(2,1)||!this->output(Space::y,6,q.a,1)||!put(Space::x,q.r[2],q.x0)||!move(2,1)||!this->output(Space::y,6,q.b,1))return false;
  }
  q.r[6]=0xc00;return status==Status::applied;
 }
};
} // namespace virion::ti2::canonical_filter::detail

namespace virion::ti2::canonical_voice_noise {
using canonical_filter::Word;using canonical_filter::I;using canonical_filter::Space;
using canonical_filter::Registers;using canonical_filter::Journal;using canonical_filter::Status;
enum class Entry:unsigned {excitation=0x905,mix=0x4fdf2,generate=0x4fe33,configure=0x530c4,begin=0x530e1,next=0x530e7,external=0x530f5};
template<class Read,class Advance>Status process(Entry entry,Registers& registers,const Read& read,Journal& writes,const Advance& advance)noexcept{
 if(entry!=Entry::excitation&&entry!=Entry::mix&&entry!=Entry::generate&&entry!=Entry::configure&&entry!=Entry::begin&&entry!=Entry::next&&entry!=Entry::external)return Status::unsupportedEntry;
 auto next=registers;auto pending=writes;canonical_filter::detail::NoiseVisit<Read,Advance> visit{read,advance,pending,next};
 if(!visit.valid())return visit.status;
 const bool applied=entry==Entry::excitation?visit.excitation():entry==Entry::mix||entry==Entry::generate?visit.noise(entry==Entry::generate):visit.schedule(unsigned(entry));
 if(!applied||visit.status!=Status::applied)return visit.status;
 registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_voice_noise

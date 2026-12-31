#pragma once
#include "ti2_canonical_classic_filter.hpp"
#include <algorithm>

namespace virion::ti2::canonical_voice_envelope {
using canonical_filter::Word;using canonical_filter::I;using canonical_filter::Space;
using canonical_filter::Registers;using canonical_filter::Journal;using canonical_filter::Status;
enum class Entry:unsigned {envelope=0x29b,filter=0x296,controls=0x5648d};
struct Result {unsigned nextEntry=0;};
namespace detail {
template<class Read,class Advance>struct Visit:canonical_filter::detail::ClassicVisit<Read,Advance>{
 using Base=canonical_filter::detail::ClassicVisit<Read,Advance>;using Base::q;using Base::status;using Base::get;using Base::put;using Base::getAt;using Base::putAt;using Base::move;using Base::offset;using Base::post;using Base::word;
 static constexpr I unit=I{1}<<24;
 Visit(const Read&r,const Advance&a,Journal&j,Registers&regs)noexcept:Base{r,a,j,regs}{}
 I level(unsigned reg)noexcept {const auto x=get(Space::x,q.r[reg]),y=get(Space::y,q.r[reg]);return I(x)*unit+program_context::bits(y);}
 bool level(unsigned reg,I value)noexcept {
  const auto limited=std::clamp(value,-(I{1}<<47),(I{1}<<47)-1);
  return put(Space::x,q.r[reg],Word(dsp_lab::sign_extend((std::uint64_t(limited)>>24)&0xffffffu,24)))&&put(Space::y,q.r[reg],Word(dsp_lab::sign_extend(std::uint64_t(limited)&0xffffffu,24)));
 }
 bool shift(I& a,Word n)noexcept {if(n<0||n>7){status=Status::invalidCount;return false;}a=canonical_filter::detail::shifted(a,unsigned(n));return true;}
 bool envelope()noexcept {
  q.r[1]=offset(0,1);q.b=level(0);q.n[0]=3;q.r[2]=program_context::bits(get(Space::x,q.r[1]));
  q.n[2]=0;q.a=I(q.r[2])*unit;if(q.r[2]>=0x4000)q.n[2]=0x169;
  q.r[4]=offset(1,1);q.a=I(getAt(Space::y,2,int(q.n[2])))*unit;q.x1=get(Space::x,q.r[2]);
  if(status!=Status::applied)return false;
  if(q.a<0){
   q.b=I(get(Space::y,q.r[1]))*unit;const bool timed=q.b!=0;q.b=-I(0x100000)*unit;
   if(!timed){
    if(!move(4,1))return false;
    if(q.a==q.b){
     if(q.x1>=0){q.a=I(q.x1)*unit;if(!put(Space::y,q.r[1],word(q.b))||!move(1,1)||!level(1,q.a))return false;}
    }else{q.a=(I(q.r[2])-q.x1)*unit;if(!put(Space::x,q.r[1],word(q.a)))return false;}
   }else{
    q.a=level(4);q.b=unit;q.y0=get(Space::y,0x4856b);if(!shift(q.b,q.y0))return false;
    q.a-=q.b;if(!move(2,1)||!level(4,q.a))return false;
    if(q.a<0){q.x1=0;if(!put(Space::y,q.r[1],q.x1)||!put(Space::x,q.r[1],Word(q.r[2])))return false;}
   }
  }else{
   q.a=I(q.x1)*unit;q.y0=get(Space::y,0x4856b);if(!shift(q.a,q.y0))return false;
   const bool increase=q.a>0,active=q.a!=0;
   if(active){
    if(increase)q.b+=q.a;
    else{
     q.x0=word(q.a);q.y0=word(q.b);q.a=I(q.r[2])*unit;
     if(q.r[2]==0xb12||q.r[2]==0xb14){q.b-=2*I(q.y0)*q.x0;q.b+=I(q.x0)*unit;}
     q.b+=2*I(q.y0)*q.x0;
    }
    q.x1=getAt(Space::y,2,int(q.n[2]));q.x0=0;
    if(increase?q.b<I(q.x1)*unit:q.b>I(q.x1)*unit){if(!level(0,q.b))return false;}
    else{if(!put(Space::x,q.r[0],q.x1)||!put(Space::y,q.r[0],q.x0)||!move(2,1)||!put(Space::x,q.r[1],Word(q.r[2])))return false;}
   }
  }
  q.a=I(post(Space::x,0,int(q.n[0])))*unit;return status==Status::applied;
 }
 bool follower()noexcept {
  q.b=I(get(Space::y,0x48571))*unit;q.r[2]=program_context::bits(word(q.a));
  if(!q.b){
   for(unsigned bit:{20u,21u}){const bool enabled=q.r[2]&(1u<<bit);q.r[2]&=~(1u<<bit);if(enabled&&(!put(Space::x,bit==20?0xb52:0xb53,Word(q.r[1]))||!put(Space::y,bit==20?0xb52:0xb53,Word(q.r[1]))))return false;}
   const bool stereo=q.r[2]&(1u<<22);q.r[2]&=~(1u<<22);
   if(stereo){q.n[2]=0x40;q.a=I(getAt(Space::y,5,0x30))*unit;q.r[5]=offset(2,int(q.n[2]));if(q.a>0)q.r[2]=q.r[5];}
   q.a=I(post(Space::x,2,1))*unit;
   for(unsigned block=0;block<8;++block){
    if(q.a<0)q.a=-q.a;
    for(unsigned i=0;i<7;++i){q.b=I(post(Space::x,2,1))*unit;if(q.b<0)q.b=-q.b;q.a+=q.b;}
    q.b=I(get(Space::x,q.r[0]))*unit;q.a=dsp_lab::runtime::detail::floorShiftI64<3>(q.a);if(q.a>q.b)q.b=q.a;
    q.a=I(post(Space::x,2,1))*unit;if(!put(Space::x,q.r[0],word(q.b)))return false;
   }
  }
  q.y0=get(Space::y,0x4856b);q.a=I(getAt(Space::x,1,-0x3a))*unit;q.b=I(getAt(Space::x,1,-0x39))*unit;
  if(!shift(q.a,q.y0))return false;q.a=canonical_filter::detail::shifted(q.a,3);if(!shift(q.b,q.y0))return false;
  q.y1=word(q.a);q.x1=word(q.b);q.y0=get(Space::x,q.r[0]);q.a=I(q.y0)*unit+2*I(q.x1)*q.y0;q.b=I(get(Space::y,q.r[0]))*unit;
  const auto a=word(q.a);q.a=I(q.y0)*unit;if(!put(Space::x,q.r[0],a))return false;q.a-=q.b;q.x0=word(q.a);q.b+=2*I(q.x0)*q.y1;if(q.b>I(q.y0)*unit)q.b=I(q.y0)*unit;
  if(!put(Space::y,q.r[0],word(q.b)))return false;q.y1=getAt(Space::y,4,-0x39);q.y0=0x100000;q.x0=word(q.b);q.a=canonical_filter::detail::shifted(2*I(q.x0)*q.y1+2*I(q.y0)*q.x0,1);return status==Status::applied;
 }
 bool filter()noexcept {q.a=I(getAt(Space::y,4,0x32))*unit;q.r[5]=program_context::bits(get(Space::x,2));if(status!=Status::applied)return false;return q.a?follower():envelope();}
 bool controls(Result& result)noexcept {
  q.n[0]=0;q.r[0]=program_context::bits(get(Space::x,2));q.r[1]=program_context::bits(get(Space::x,0));q.r[4]=program_context::bits(get(Space::y,0));if(!move(0,0))return false;
  for(unsigned i=0;i<4;++i){
   if(!(i==1?filter():envelope())||!put(Space::y,7+i,word(q.a)))return false;
   if(i!=3){q.r[1]=program_context::bits(get(Space::x,0));q.r[4]=program_context::bits(get(Space::y,0));}
  }
  result.nextEntry=0x564a1;return status==Status::applied;
 }
};
} // namespace detail
// Actual calls29B/296, or5648D..564A0 through its real continuation564A1.
// Canonical descriptor/timer/source words and all represented registers are
// transactional. LFO/matrix continuation, flags and stack remain caller-owned.
template<class Read,class Advance>Status process(Entry entry,Registers& registers,const Read& read,Journal& writes,Result& result,const Advance& advance)noexcept {
 if(entry!=Entry::envelope&&entry!=Entry::filter&&entry!=Entry::controls)return Status::unsupportedEntry;
 auto pending=writes;auto next=registers;Result returned;detail::Visit<Read,Advance> visit{read,advance,pending,next};
 if(!visit.valid())return visit.status;
 const bool applied=entry==Entry::controls?visit.controls(returned):entry==Entry::filter?visit.filter():visit.envelope();
 if(!applied||visit.status!=Status::applied)return visit.status;
 registers=next;writes=pending;result=returned;return Status::applied;
}
} // namespace virion::ti2::canonical_voice_envelope

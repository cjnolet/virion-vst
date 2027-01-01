#pragma once
#include "ti2_canonical_program_supervisor.hpp"
#include <algorithm>
namespace virion::ti2::canonical_graph_nodes {
using namespace canonical_program_supervisor;
template<class Read,class Writes>class Machine:public canonical_activation::Machine<Read,Writes>{
 using Base=canonical_activation::Machine<Read,Writes>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::q;
 Result issue{};unsigned visits=0;
 Machine(const Read&read,Writes&w,Registers&r):Base{read,w,r}{}
 Result result()const noexcept{using S=linked_shrink::Status;const auto s=this->status;return s==S::applied?issue:Result{s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::capacity?Status::capacity:s==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput};}
 bool good()const noexcept{return bool(result());}
 static I right(I a,unsigned n)noexcept{for(unsigned i=0;i<(n&63u);++i)a=dsp_lab::runtime::detail::floorShiftI64<1>(a);return a;}
 static I rounded(I a)noexcept{return I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({wrap(a),0})[0])*q;}
 static Word transfer(I a)noexcept{return wave_cache::transfer(a);}
 static Word high(I a)noexcept{return stored(unsigned(std::uint64_t(a)>>24));}
 Word take(unsigned index)noexcept{const auto v=get(r.r[index]);step(index,1);return v;}
 void give(unsigned index,Word v)noexcept{put(r.r[index],v);step(index,1);}
 void transferExtensionB()noexcept{if(r.b>=I(0x800000)*q||r.b<-I(0x800000)*q)r.b=r.a;}
 void resetMainDetector()noexcept {
  r.a=0;
  r.r[5]=bits(take(3));
  put(0x5cfb0,0);
  put(0x5cfaf,0);
 }
 void copyMainControl()noexcept {
  r.r[0]=bits(take(3));
  r.r[1]=bits(take(3));
  r.r[5]=bits(take(3));
  r.x0=get(r.r[0]);
  put(r.r[1],r.x0);
 }
 void gateMainCurrentOrPrevious()noexcept {
  r.r[0]=bits(take(3));
  r.a=I(take(3))*q;
  r.r[4]=r.r[3];
  r.n[4]=bits(take(3));
  r.r[5]=bits(take(3));
  r.x0=get(r.r[0]);
  put(at(3,-3),r.x0);
  r.a=wrap(r.a+I(r.x0)*q);
  step(4,stored(r.n[4]));
  if(!r.a){
   r.r[3]=r.r[4];
   r.r[5]=bits(take(3));
  }
 }
 void drainMainVoiceRing()noexcept {
  r.r[4]=bits(take(3));
  r.r[0]=bits(take(3));
  r.r[6]=bits(get(r.r[4]));
  r.n[6]=bits(get(0x54139));
  r.n[2]=bits(y(0x26));
  r.r[5]=bits(take(3));
  if(!good())return;
  if(!r.n[2]||r.n[2]>255){issue={Status::invalidSequence,0x5cc0e};return;}
  step(6,stored(r.n[6]));
  sy(0x34,stored(r.r[6]));
  const auto load=[&](){const auto word=y(r.r[6]);step(6,1);return I(word)*q;};
  r.a=load();
  r.b=load();
  for(unsigned i=0;i<r.n[2]&&good();++i){
   const auto nextA=load();
   give(0,transfer(r.a));
   r.a=nextA;
   const auto nextB=load();
   give(0,transfer(r.b));
   r.b=nextB;
  }
  give(0,transfer(r.a));
  give(0,transfer(r.b));
  r.a=I(get(0x53c5c))*q;
  r.x0=get(0x54132);
  if(!good())return;
  // Selected input/insert programs call the separate physical-ring mixer.
  // Until that caller is bound, keep the entire transaction provisional.
  if(r.a==I(r.x0)*q){issue={Status::unsupportedCall,0x53e4b};return;}
  r.n[2]=bits(y(0x22));
  r.r[6]=bits(y(0x34));
  r.a=0;
  if(!r.n[2]||r.n[2]>512){issue={Status::invalidSequence,0x5cc0e};return;}
  for(unsigned i=0;i<r.n[2]&&good();++i){sy(r.r[6],0);step(6,1);}
 }
 void watchMainActivity(bool late)noexcept {
  r.r[0]=bits(take(3));
  r.r[1]=bits(take(3));
  r.r[5]=bits(take(3));
  r.a=I(get(0x1f3c))*q;
  r.x0=get(0x1f3e);
  r.a=wrap(r.a+I(r.x0)*q);
  if(r.a>0||!good())return;
  r.a=I(get(0x1f6d))*q;
  if(r.a||!good())return;
  const unsigned countdown=late?0x1f49:0x1f4c;
  const unsigned activity=countdown+1;
  if(!late){
   r.a=I(get(countdown))*q;
   if(!good())return;
   if(!r.a){
    r.n[6]=bits(y(0x22));
    if(!r.n[6]||r.n[6]>512){issue={Status::invalidSequence,0x5cbd5};return;}
    for(unsigned i=0;i<r.n[6]&&good();++i){give(0,0);give(1,0);}
    return;
   }
  }
  const auto magnitude=[](I value)noexcept{return value<0?-value:value;};
  r.a=magnitude(I(get(r.r[0]))*q);
  r.b=magnitude(I(get(r.r[1]))*q);
  r.a=wrap(r.a+r.b);
  r.b=I(get(countdown))*q;
  r.x0=get(activity);
  const auto level=r.a;
  r.a=wrap(r.a-I(r.x0)*q);
  put(activity,transfer(level));
  r.x1=late?get(0x1f48):0x89d;
  r.x0=y(0x28);
  r.b=magnitude(r.a)>64*q?I(r.x1)*q:std::max(I(0),wrap(r.b-I(r.x0)*q));
  put(countdown,transfer(r.b));
  if(late&&good())releaseMainTail();
 }
 void releaseMainTail()noexcept {
  r.a=I(get(0x1f3b))*q;
  r.x0=0x20000;
  if(r.a!=I(r.x0)*q||!good())return;
  r.y0=get(0x54130);
  r.b=wrap(2*I(r.y0)*r.y0);
  r.b=wrap(I(std::uint64_t(r.b)<<23));
  r.y0=transfer(r.b);
  r.x0=0x37f;
  r.b=wrap(2*I(r.y0)*r.x0);
  r.y0=y(0x44);
  r.x0=stored(unsigned(r.b));
  r.b=rounded(2*I(r.y0)*r.x0);
  r.a=I(get(0x1f4b))*q;
  r.n[2]=bits(y(0x22));
  r.y0=transfer(r.b);
  if(!good())return;
  if(!r.n[2]||r.n[2]>512){issue={Status::invalidSequence,0x5cb83};return;}
  for(unsigned i=0;i<r.n[2]&&good();++i){
   r.x1=get(r.r[0]);
   r.x0=get(r.r[1]);
   r.y1=transfer(r.a);
   const auto left=rounded(2*I(r.y1)*r.x1);
   r.b=rounded(2*I(r.x0)*r.y1);
   r.a=I(r.y1)*q;
   give(0,transfer(left));
   r.a=wrap(r.a-I(r.y0)*q);
   give(1,transfer(r.b));
  }
  r.b=0;
  put(0x1f4b,transfer(r.a));
  if(r.a<=0)put(0x1f49,0);
 }
 void gain5EE65()noexcept{
  r.r[0]=bits(take(3));r.r[1]=bits(take(3));r.r[2]=bits(take(3));r.a=I(0x400000)*q;r.x0=get(r.r[0]);r.a=wrap(r.a-I(r.x0)*q);r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.x0);r.r[5]=bits(take(3));r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.x0);r.x0=transfer(r.a);r.a=wrap(r.a+2*I(r.x0)*r.x0);r.a=dsp_lab::runtime::detail::floorShiftI64<1>(r.a);r.y0=get(r.r[1]);r.x0=transfer(r.a);r.a=wrap(2*I(r.y0)*r.x0);put(r.r[2],transfer(r.a));
 }
 void ramp(unsigned entry)noexcept{
  r.r[1]=bits(take(3));r.r[0]=bits(take(3));r.n[0]=bits(y(0x27));r.x0=y(0x20);r.r[6]=bits(y(0x24));r.n[2]=r.n[0];r.a=I(get(r.r[1]))*q;r.r[2]=bits(take(3));r.b=I(get(r.r[3]))*q;give(3,transfer(r.a));r.x1=take(3);r.a=wrap(-r.a);step(0,stored(r.n[0]));r.b=wrap(-r.b);transferExtensionB();r.a=wrap(r.a-r.b);step(2,stored(r.n[2]));r.a=right(r.a,bits(r.x0));const auto oldB=transfer(r.b);r.b=wrap(r.b+r.a);r.x0=take(0);r.y1=oldB;r.y0=transfer(r.a);r.a=rounded(-2*I(r.x0)*r.y1);r.a=wrap(I(std::uint64_t(r.a)<<(bits(r.x1)&63u)));r.r[5]=bits(take(3));
  if(r.r[6]>8192){issue={Status::invalidSequence,entry};return;}for(unsigned i=0;i<r.r[6]&&good();++i){const auto old=transfer(r.b);r.b=wrap(r.b+I(r.y0)*q);r.y1=old;r.x0=take(0);give(2,entry==0x5afc4?high(r.a):transfer(r.a));r.a=wrap(-2*I(r.x0)*r.y1);r.a=wrap(I(std::uint64_t(r.a)<<(bits(r.x1)&63u)));}put(r.r[2],entry==0x5afc4?high(r.a):transfer(r.a));
 }
 void mix5AFF2()noexcept{
  r.r[4]=bits(take(3));r.r[0]=bits(take(3));r.r[1]=bits(take(3));r.n[0]=bits(y(0x27));r.x0=y(0x20);r.r[6]=bits(y(0x24));r.n[1]=r.n[0];r.n[2]=r.n[0];r.a=I(get(r.r[4]))*q;r.r[2]=bits(take(3));r.b=I(get(r.r[3]))*q;give(3,transfer(r.a));r.r[5]=bits(take(3));r.a=wrap(-r.a);step(0,stored(r.n[0]));r.b=wrap(-r.b);step(1,stored(r.n[1]));transferExtensionB();r.a=wrap(r.a-r.b);r.x1=take(1);r.a=right(r.a,bits(r.x0));const auto delta=r.a;const auto oldB=transfer(r.b);r.b=wrap(r.b+r.a);r.x0=take(0);r.y1=oldB;
  if(!r.b){r.n[1]=bits(transfer(r.a));r.y0=stored(r.r[1]);r.a=I(stored(r.r[2]))*q;const bool same=r.a==I(r.y0)*q;r.a=I(stored(r.n[1]))*q;if(same)return;}
  r.y0=transfer(delta);r.a=I(r.x1)*q;r.x1=take(1);r.a=rounded(r.a-2*I(r.x0)*r.y1);step(2,stored(r.n[2]));if(r.r[6]>8192){issue={Status::invalidSequence,0x5aff2};return;}
  for(unsigned i=0;i<r.r[6]&&good();++i){const auto old=transfer(r.b);r.b=wrap(r.b+I(r.y0)*q);r.y1=old;r.x0=take(0);const auto output=transfer(r.a);r.a=I(r.x1)*q;give(2,output);const auto next=take(1);r.a=rounded(r.a-2*I(r.x0)*r.y1);r.x1=next;}put(r.r[2],transfer(r.a));
 }
 bool node(unsigned entry)noexcept {
  if(!good())return false;
  switch(entry){
  case 0x5ee65:gain5EE65();break;
  case 0x5af96:case 0x5afc4:ramp(entry);break;
  case 0x5aff2:mix5AFF2();break;
  case 0x5cfba:resetMainDetector();break;
  case 0x5b8ab:copyMainControl();break;
  case 0x54e0b:gateMainCurrentOrPrevious();break;
  case 0x5cc0e:drainMainVoiceRing();break;
  case 0x5cbd5:watchMainActivity(false);break;
  case 0x5cb83:watchMainActivity(true);break;
  default:issue={Status::unsupportedGraph,entry};
  }
  ++visits;
  return good();
 }
};
template<class Read,class Writes=Journal>Result process(unsigned entry,unsigned continuation,Registers&r,const Read&read,Writes&w,unsigned maximumNodes=1024)noexcept{
 if(!maximumNodes||entry>0xffffffu||continuation>0xffffffu)return {Status::invalidInput};for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.n[i]>0xffffffu||r.m[i]>0xffffffu)return {Status::invalidInput};if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};auto returned=r;auto pending=w;Machine<Read,Writes>m{read,pending,returned};unsigned next=entry;for(unsigned i=0;i<maximumNodes;++i){if(next==continuation){r=returned;w=pending;return {Status::applied,next,next};}if(!m.node(next))return m.result();next=returned.r[5];}if(next==continuation){r=returned;w=pending;return {Status::applied,next,next};}return {Status::invalidSequence,next};
}
// Concrete nonempty graph dependency for the native program supervisor.
// Other call/segment dependencies remain explicit rejections unless supplied
// by the enclosing owner. No missing node is silently skipped or substituted.
struct Services:canonical_program_supervisor::Reject {
 unsigned maximumNodes=1024;
 template<class Read,class Writes>Status graph(unsigned entry,unsigned continuation,Registers& r,const Read& read,Writes& writes)const noexcept {
  return process(entry,continuation,r,read,writes,maximumNodes).status;
 }
};
}

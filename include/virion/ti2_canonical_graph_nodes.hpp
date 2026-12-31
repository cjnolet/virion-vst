#pragma once
#include "ti2_canonical_program_supervisor.hpp"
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
 bool node(unsigned entry)noexcept{if(!good())return false;switch(entry){case 0x5ee65:gain5EE65();break;case 0x5af96:case 0x5afc4:ramp(entry);break;case 0x5aff2:mix5AFF2();break;default:issue={Status::unsupportedGraph,entry};}++visits;return good();}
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

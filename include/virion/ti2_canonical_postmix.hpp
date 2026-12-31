#pragma once
#include "ti2_canonical_graph_nodes.hpp"
namespace virion::ti2::canonical_postmix {
using namespace canonical_program_supervisor;
template<class Read,class Writes,class Calls>class Machine:public canonical_graph_nodes::Machine<Read,Writes>{
 using Base=canonical_graph_nodes::Machine<Read,Writes>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::q;using Base::transfer;using Base::rounded;using Base::right;using Base::good;using Base::issue;
 Calls& calls;bool descriptorsOnly=false;
 Machine(const Read&read,Writes&w,Registers&r,Calls&calls,bool onlyDescriptors=false):Base{read,w,r},calls(calls),descriptorsOnly(onlyDescriptors){}
 Word takeX(unsigned index,int delta=1)noexcept{const auto v=get(r.r[index]);step(index,delta);return v;}
 Word takeY(unsigned index,int delta)noexcept{const auto v=y(r.r[index]);step(index,delta);return v;}
 void emitY(unsigned index,I value,int delta=0)noexcept{sy(r.r[index],transfer(value));if(delta)step(index,delta);}
 static void left(I&a,unsigned n)noexcept{a=wrap(I(std::uint64_t(a)<<(n&63u)));}
 bool external(unsigned entry)noexcept{if(!good())return false;const auto read=[&](Space s,unsigned a)->std::optional<Word>{const auto key=canonical_bus::key(s,a);if(!key){this->status=linked_shrink::Status::invalidAddress;return {};}auto v=this->writes.latest(*key);if(!v)v=this->original(s,a);if(!v||!wave_cache::word(*v)){this->status=linked_shrink::Status::missingWord;return {};}return v;};const auto status=calls(entry,r,read,this->writes);if(status!=Status::applied)issue={status,entry};return good();}
 void descriptor(unsigned entry)noexcept{
  r.x1=get(at(1,1));r.y0=32;r.b=I(r.y0)*q;r.y1=y(0x55247);left(r.b,1);r.x0=y(0x16);r.n[4]=bits(r.y0);r.a=wrap(2*I(r.x0)*r.y1);r.a=wrap(r.a+2*I(r.x1)*r.x0);r.x0=y(0x27);r.n[6]=bits(r.y0);r.a=wrap(r.a+2*I(r.y0)*r.x0);left(r.a,23);sy(0x34,transfer(r.b));
  if(entry==0x55452){r.x0=get(0x5524c);r.b=wrap(2*I(r.y0)*r.x0);left(r.b,23);r.a=wrap(r.a+r.b);r.x0=0x4c000;const bool high=r.a>=I(r.x0)*q;r.x0=0x2000;if(high)r.a=wrap(r.a-I(r.x0)*q);r.m[4]=0x1fff;r.m[6]=r.m[4];}
  r.r[4]=bits(transfer(r.a));r.r[6]=bits(transfer(r.a));r.a=I(0x4a000)*q;r.a=wrap(r.a+I(r.x1)*q);r.y0=0x100;
 }
 void nextGain()noexcept{const auto old=transfer(r.b);r.b=wrap(r.b+I(r.y0)*q);r.x0=takeX(0);r.y1=old;}
 void ramp(bool add)noexcept{
  r.a=right(r.a,6);const auto old=transfer(r.b);r.b=wrap(r.b+r.a);r.x0=takeX(0);r.y1=old;r.y0=transfer(r.a);
  if(!add){const bool shifted=r.n[5]!=0;if(shifted)r.x1=stored(r.n[5]);r.a=wrap(-2*I(r.x0)*r.y1);if(shifted)left(r.a,bits(r.x1));for(unsigned i=0;i<r.n[1]&&good();++i){nextGain();const auto value=r.a;r.a=wrap(-2*I(r.x0)*r.y1);emitY(6,value,stored(r.n[6]));if(shifted)left(r.a,bits(r.x1));}emitY(6,r.a);return;}
  const auto destination=r.x1;const bool shifted=r.n[5]!=0;r.a=I(destination)*q;
  if(!shifted){r.a=wrap(r.a-2*I(r.x0)*r.y1);r.x1=takeY(4,stored(r.n[4]));for(unsigned i=0;i<r.n[1]&&good();++i){nextGain();const auto value=r.a;r.a=I(r.x1)*q;emitY(6,value,stored(r.n[6]));r.a=wrap(r.a-2*I(r.x0)*r.y1);r.x1=takeY(4,stored(r.n[4]));}emitY(6,r.a);return;}
  r.a=wrap(-2*I(r.x0)*r.y1);r.r[1]=0x34;r.y1=stored(r.n[5]);sy(0x34,r.y1);left(r.a,bits(r.y1));r.a=wrap(r.a+I(destination)*q);r.x1=takeY(4,stored(r.n[4]));for(unsigned i=0;i<63&&good();++i){nextGain();const auto value=transfer(r.a);r.a=wrap(-2*I(r.x0)*r.y1);r.y1=y(r.r[1]);put(r.r[6],value);step(6,stored(r.n[6]));left(r.a,bits(r.y1));r.a=wrap(r.a+I(r.x1)*q);r.x1=takeY(4,stored(r.n[4]));}emitY(6,r.a);
 }
 I product(bool extended)noexcept{I v=wrap(-2*I(r.x0)*r.y1);if(extended)left(v,bits(r.x1));return v;}
 void constant(bool add)noexcept{
  r.n[1]=2;r.r[1]=r.r[0];r.n[6]=bits(y(0x34));r.n[0]=r.n[1];r.n[4]=r.n[6];r.x1=stored(r.n[5]);r.x0=takeX(1,stored(r.n[1]));r.y1=transfer(r.b);left(r.b,bits(r.x1));const bool extended=r.b>=I(0x800000)*q||r.b<-I(0x800000)*q;if(!extended)r.y1=transfer(r.b);
  r.a=product(extended);r.x0=takeX(0);if(add){r.y0=y(r.r[6]);r.a=wrap(r.a+I(r.y0)*q);}r.x0=takeX(0,stored(r.n[0]));r.b=product(extended);r.x0=takeX(1,stored(r.n[1]));if(add){r.y0=y(r.r[4]);r.b=wrap(r.b+I(r.y0)*q);emitY(6,r.a,stored(r.n[6]));}
  for(unsigned i=0;i<r.n[2]&&good();++i){
   const auto oldA=r.a;r.a=product(extended);r.x0=takeX(0,stored(r.n[0]));if(add){r.y0=y(r.r[6]);r.a=wrap(r.a+I(r.y0)*q);emitY(4,r.b,stored(r.n[4]));}else emitY(6,oldA,stored(r.n[6]));
   const auto oldB=r.b;r.b=product(extended);r.x0=takeX(1,stored(r.n[1]));if(add){r.y0=y(r.r[4]);r.b=wrap(r.b+I(r.y0)*q);emitY(6,r.a,stored(r.n[6]));}else emitY(4,oldB,stored(r.n[4]));
  }
  if(!add)emitY(6,r.a);emitY(4,r.b);
 }
 void mix505DC()noexcept{
  r.r[5]=bits(get(r.r[1]));if(descriptorsOnly&&r.r[5]!=0x55440&&r.r[5]!=0x55452){if(good())issue={Status::unsupportedCall,r.r[5]};return;}r.n[1]=63;r.n[2]=31;if(!call(r.r[5]))return;r.b=I(get(at(1,3)))*q;const bool add=r.b!=0;r.x0=get(r.r[2]);r.r[2]=bits(get(at(1,2)));r.y0=get(r.r[2]);r.a=rounded(2*I(r.y0)*r.x0);r.x0=6;if(!add)sy(at(1,3),r.x0);r.b=I(add?get(r.r[3]):y(r.r[3]))*q;if(add)put(r.r[3],transfer(r.a));else sy(r.r[3],transfer(r.a));r.a=wrap(-r.a);r.b=wrap(-r.b);this->transferExtensionB();r.a=wrap(r.a-r.b);if(add)r.x1=takeY(4,stored(r.n[4]));else step(4,stored(r.n[4]));if(r.a)ramp(add);else constant(add);
 }
 void route()noexcept{
  const bool first=bits(stored(r.r[1]))&0x100000u;r.r[1]&=~0x100000u;if(first){put(0xb51,stored(r.r[1]));sy(0xb51,stored(r.r[1]));}const bool second=r.r[1]&0x200000u;r.r[1]&=~0x200000u;if(second){put(0xb53,stored(r.r[1]));sy(0xb53,stored(r.r[1]));}r.n[1]=5;const bool stereo=r.r[1]&0x400000u;r.r[1]&=~0x400000u;r.r[5]=at(1,stored(r.n[1]));if(!stereo)r.r[5]=r.r[1];
 }
 void pair50503(bool secondary)noexcept{
  route();if(secondary)r.r[4]=bits(y(0xf));sy(0xf,stored(r.r[4]));sy(0xe,stored(r.r[5]));r.r[0]=bits(get(0x1f00));r.r[2]=secondary?0xf:0xe;r.r[3]=at(4,secondary?0x30:0x2e);r.n[5]=3;mix505DC();r.r[1]=bits(y(0xe));r.r[4]=bits(y(0xf));r.r[0]=bits(get(0x1f01));r.r[2]=secondary?0xf:0xe;r.r[3]=at(4,secondary?0x31:0x2f);r.n[5]=3;mix505DC();
 }
 void postmix50503()noexcept{
  r.a=I(get(0x46d2b))*q;const bool mode=r.a!=0;r.y1=y(at(4,0x29));r.y0=get(at(1,0x30));r.a=mode?wrap(2*I(r.y1)*r.y0):I(r.y1)*q;r.y0=get(at(1,0x31));r.b=mode?wrap(2*I(r.y1)*r.y0):0;put(0xe,transfer(r.a));put(0xf,transfer(r.b));r.r[1]=bits(get(at(1,0x2e)));pair50503(false);if(!good())return;r.b=I(get(0x46d2b))*q;r.a=I(get(0xf))*q;if(!r.b)return;r.r[1]=bits(transfer(r.b));if(!r.a)return;pair50503(true);
 }
 void retire55293()noexcept{
  r.r[1]=bits(y(0x55251));r.n[5]=bits(y(0x55252));r.n[1]=5;if(r.n[5]>1024){issue={Status::invalidInput,0x55293};return;}const auto count=r.n[5];for(unsigned i=0;i<count&&good();++i){r.a=I(y(at(1,3)))*q;const bool active=r.a!=0;r.a=0;r.b=4*q;if(!active){r.r[5]=bits(y(r.r[1]));r.b=wrap(I(y(at(1,4)))*q-q);const bool negative=r.b<0;if(negative)r.b=0;if(!negative){sy(0x35,transfer(r.b));if(!call(r.r[5]))return;r.b=I(y(0x35))*q;r.a=0;for(unsigned n=0;n<64&&good();++n)emitY(6,r.a,stored(r.n[6]));}}sy(at(1,3),transfer(r.a));sy(at(1,4),transfer(r.b));step(1,stored(r.n[1]));}
 }
 void graph563C6()noexcept{r.r[5]=bits(takeX(3));sy(0x55fdd,stored(r.r[3]));sy(0x55fdc,stored(r.r[5]));r.r[1]=bits(get(0));r.r[4]=bits(y(0));postmix50503();r.r[5]=bits(y(0x55fdc));r.r[3]=bits(y(0x55fdd));}
 bool node(unsigned entry)noexcept{if(entry==0x563c6){if(!good())return false;graph563C6();return good();}return Base::node(entry);}
 bool call(unsigned entry)noexcept{if(!good())return false;switch(entry){case 0x563c6:graph563C6();break;case 0x55440:case 0x55452:descriptor(entry);break;case 0x505dc:mix505DC();break;case 0x50503:postmix50503();break;case 0x55293:retire55293();break;default:return external(entry);}return good();}
};
// Optional strict505DC descriptor admission names the actual55440/55452 ABIs;
// defaultfalse preserves historical call dispatch and numeric behavior.
template<class Read,class Calls,class Writes=Journal>Result process(unsigned entry,Registers&r,const Read&read,Writes&w,Calls&calls,bool descriptorsOnly=false)noexcept{
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu)return {Status::invalidInput};if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};auto returned=r;auto pending=w;auto actual=calls;Machine<Read,Writes,Calls> machine{read,pending,returned,actual,descriptorsOnly};machine.call(entry);const auto result=machine.result();if(!result)return result;r=returned;w=pending;calls=actual;return result;
}
template<class Read,class Calls,class Writes=Journal>Result processGraph(unsigned entry,unsigned continuation,Registers&r,const Read&read,Writes&w,Calls&calls,unsigned maximumNodes=1024)noexcept{
 if(!maximumNodes||entry>0xffffffu||continuation>0xffffffu)return {Status::invalidInput};for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu)return {Status::invalidInput};if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};auto returned=r;auto pending=w;auto actual=calls;Machine<Read,Writes,Calls>machine{read,pending,returned,actual};unsigned next=entry;for(unsigned i=0;i<maximumNodes;++i){if(next==continuation){r=returned;w=pending;calls=actual;return {Status::applied,next,next};}if(!machine.node(next))return machine.result();next=returned.r[5];}if(next==continuation){r=returned;w=pending;calls=actual;return {Status::applied,next,next};}return {Status::invalidSequence,next};
}

}

namespace virion::ti2::canonical_postmix {
// Native supervisor graph dependency: postmix plus the recovered gain/mix/ramp
// nodes. Unknown descriptor callbacks remain explicit rejected dependencies.
struct Services:canonical_program_supervisor::Reject {
 unsigned maximumNodes=1024;
 template<class Read,class Writes>Status graph(unsigned entry,unsigned continuation,Registers& r,const Read& read,Writes& writes)const noexcept {
  canonical_program_supervisor::Reject callbacks;
  return processGraph(entry,continuation,r,read,writes,callbacks,maximumNodes).status;
 }
};
}

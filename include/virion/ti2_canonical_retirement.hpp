#pragma once
#include "ti2_canonical_part_context.hpp"
#include "ti2_canonical_resource_release.hpp"
namespace virion::ti2::canonical_retirement {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_release::Status;
enum class Entry:unsigned {steal544EE=0x544ee,stealProgram54522=0x54522,stealAll5452E=0x5452e,retireAll5453A=0x5453a,steal54546=0x54546,retire5457D=0x5457d,unlink545AF=0x545af,active545DD=0x545dd,pending547BD=0x547bd,load54416=0x54416,load54419=0x54419,load5441B=0x5441b,save54426=0x54426,mark55FF7=0x55ff7,physical55FFE=0x55ffe,physical53658=0x53658,scan53678=0x53678,gate4FD00=0x4fd00};
namespace detail {
template<class Read,class Writes>struct Visit:canonical_release::Machine<Read,Writes>{
 using Base=canonical_release::Machine<Read,Writes>;using Base::r;using Base::status;using Base::writes;using Base::original;using Base::q;using Base::get;using Base::x;using Base::put;using Base::at;using Base::step;using Base::take;using Base::give;using Base::bits;using Base::word;
 Visit(const Read& read,Writes& output,Registers& registers)noexcept:Base{read,output,registers}{}
 static Word transfer(I value)noexcept{return wave_cache::transfer(value);}
 bool valid()noexcept{
  for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu){status=Status::invalidInput;return false;}
  if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I{1}<<55)||r.a>=(I{1}<<55)||r.b<-(I{1}<<55)||r.b>=(I{1}<<55)){status=Status::invalidInput;return false;}return true;
 }
 void store(Space area,unsigned address,Word value)noexcept{if(status!=Status::applied)return;const auto key=canonical_bus::key(area,address);if(!key){status=Status::invalidAddress;return;}if(!writes.stage(*key,value))status=Status::capacity;}
 bool context(canonical_program_context::Entry entry)noexcept{
  if(status!=Status::applied)return false;const auto result=canonical_program_context::process(entry,r,original,writes);return convert(result);
 }
 bool part(canonical_part_context::Entry entry)noexcept{
  if(status!=Status::applied)return false;const auto result=canonical_part_context::process(entry,r,original,writes);return convert(result);
 }
 bool convert(canonical_program_context::Status value)noexcept{
  switch(value){case canonical_program_context::Status::applied:return true;case canonical_program_context::Status::missingWord:status=Status::missingWord;break;case canonical_program_context::Status::capacity:status=Status::capacity;break;case canonical_program_context::Status::invalidAddress:status=Status::invalidAddress;break;case canonical_program_context::Status::unsupportedAddressing:status=Status::unsupportedAddressing;break;default:status=Status::invalidInput;break;}return false;
 }
 bool loadWork(unsigned from)noexcept{
  if(from)r.r[0]=bits(x(from));r.r[2]=0x1f77;r.a=I(word(r.r[0]))*q;put(0x54135,word(r.r[0]));if(!r.a)return status==Status::applied;
  for(unsigned i=0;i<0x15&&status==Status::applied;++i){r.x0=take(0);give(2,r.x0);}return status==Status::applied;
 }
 bool saveWork()noexcept{
  r.r[0]=bits(x(0x54135));r.r[2]=0x1f77;for(unsigned i=0;i<0x15&&status==Status::applied;++i){r.x0=take(2);give(0,r.x0);}return status==Status::applied;
 }
 bool gate()noexcept{r.a=I(x(at(1,0xd)))*q;if(r.a<0)r.a=0;put(at(1,0xd),transfer(r.a));return status==Status::applied;}
 bool scanPhysical()noexcept{
  r.r[2]=bits(x(0x49237));r.n[2]=0x32;r.a=I(word(r.r[0]))*q;r.b=I(x(0x49236))*q;r.y0=word(r.r[2]);r.x0=1;
  if(r.a!=I(r.y0)*q)return status==Status::applied;
  if(status!=Status::applied)return false;if(r.b<q||r.b>55*q){status=Status::invalidInput;return false;}r.x1=-0x40000;
  for(unsigned visits=0;visits<55&&status==Status::applied;++visits){r.b-=I(r.x0)*q;const bool last=r.b==0;if(last)r.b+=I(r.x0)*q;if(last)break;step(2,-int(r.n[2]));r.a=I(get(Space::y,at(2,0x2c)))*q;if(r.a!=I(r.x1)*q)break;}
  put(0x49237,word(r.r[2]));put(0x49236,transfer(r.b));return status==Status::applied;
 }
 bool physical()noexcept{
  r.r[1]=bits(x(at(0,0x2c)));if(!part(canonical_part_context::Entry::part1D6))return false;put(1,word(r.r[1]));store(Space::y,1,word(r.r[4]));r.b=I(x(at(0,0x30)))*q;r.x0=0;const bool paired=r.b!=0;put(at(0,0x30),r.x0);store(Space::y,at(0,0x30),r.x0);r.r[2]=bits(transfer(r.b));if(paired){put(at(2,0x30),r.x0);store(Space::y,at(2,0x30),r.x0);}
  if(!scanPhysical())return false;r.a=I(get(Space::y,at(0,0x2c)))*q;r.y0=-0x30000;r.x0=-0x40000;const bool counted=r.a>I(r.y0)*q;put(at(0,0x2c),r.x0);store(Space::y,at(0,0x2c),r.x0);if(!counted)return status==Status::applied;
  r.a=I(x(at(1,0x118)))*q;r.y1=0x10000;r.a-=I(r.y1)*q;put(at(1,0x118),transfer(r.a));if(!r.a&&!gate())return false;r.r[1]=bits(x(1));r.r[4]=bits(get(Space::y,1));return status==Status::applied;
 }
 bool mark()noexcept{r.r[5]=bits(x(at(0,0x14)));r.x0=-0x30000;store(Space::y,at(5,0x2c),r.x0);return status==Status::applied;}
 bool physicalCurrent()noexcept{
  r.r[1]=bits(x(0x54132));if(!part(canonical_part_context::Entry::part257))return false;r.r[0]=bits(x(0x1f8b));if(!physical())return false;return part(canonical_part_context::Entry::select24C);
 }
 bool pending()noexcept{
  r.a=I(x(0x54141))*q-q;put(0x54141,transfer(r.a));r.a=I(x(0x1f7a))*q;r.b=I(x(0x1f7b))*q;r.r[1]=bits(transfer(r.a));r.r[2]=bits(transfer(r.b));if(r.a)put(at(1,4),word(r.r[2]));else put(0x1f47,word(r.r[2]));if(r.b)put(at(2,3),word(r.r[1]));else put(0x1f46,word(r.r[1]));return status==Status::applied;
 }
 bool active()noexcept{
  r.a=I(x(0x1f3e))*q-q;put(0x1f3e,transfer(r.a));r.x1=x(0x54135);r.a=I(x(0x1f7a))*q;r.r[2]=bits(x(0x1f7b));r.r[1]=bits(transfer(r.a));
  if(r.a==I(r.x1)*q){r.a=0;put(0x1f3f,0);}else{put(at(2,3),word(r.r[1]));put(at(1,4),word(r.r[2]));r.a=I(x(0x1f44))*q;r.x0=word(r.r[2]);if(r.a==I(r.x1)*q)r.a=I(r.x0)*q;}
  put(0x1f44,transfer(r.a));return status==Status::applied;
 }
 bool unlink()noexcept{
  r.a=I(x(0x1f78))*q;r.r[2]=bits(x(0x1f79));r.r[1]=bits(transfer(r.a));if(r.a)put(at(1,2),word(r.r[2]));else put(0x1f43,word(r.r[2]));r.a=I(word(r.r[2]))*q;if(r.a)put(at(2,1),word(r.r[1]));
  r.a=I(x(0x1f7c))*q;r.r[2]=bits(x(0x1f7d));r.r[1]=bits(transfer(r.a));if(r.a)put(at(1,6),word(r.r[2]));else put(0x54134,word(r.r[2]));r.a=I(word(r.r[2]))*q;if(r.a)put(at(2,5),word(r.r[1]));
  r.b=I(x(0x5412e))*q;r.a=I(x(0x5413c))*q;if(!r.b)r.a=0;put(0x5413c,transfer(r.a));r.a=I(x(0x1f7f))*q;r.x0=0x70000;return r.a==I(r.x0)*q?pending():active();
 }
 bool retire()noexcept{
  r.a=I(x(0x5412e))*q-q;put(0x5412e,transfer(r.a));r.b=I(x(0x1f7e))*q;r.x0=0x10000;r.a=I(x(0x54142))*q;r.y0=get(Space::y,0x16);const bool fading=r.b==I(r.x0)*q;if(fading)r.a-=I(r.y0)*q;put(0x54142,transfer(r.a));
  if(!fading){r.x0=0x20000;r.a=I(x(0x1f3c))*q;if(r.b>I(r.x0)*q)r.a-=I(r.y0)*q;put(0x1f3c,transfer(r.a));r.a=dsp_lab::runtime::detail::floorShiftI64<3>(I(x(0x1f5b))*q);r.x1=x(0x548da);r.a+=I(r.x1)*q;r.b=I(x(0x1f3d))*q-q;put(0x548da,transfer(r.a));put(0x1f3d,transfer(r.b));}
  r.a=I(x(0x1f3a))*q;if(r.a>=I(0x100000)*q&&!physicalCurrent())return false;if(!unlink())return false;r.r[6]=0x1f8a;if(status!=Status::applied)return false;const auto result=canonical_release::process(canonical_release::Entry::chain53BEB,r,original,writes);if(result!=Status::applied){status=result;return false;}r.r[0]=0x1f77;return true;
 }
 bool steal()noexcept{
  r.r[1]=bits(x(at(0,0)));if(!context(canonical_program_context::Entry::select113))return false;r.b=I(x(at(0,7)))*q;r.x0=0x10000;if(r.b==I(r.x0)*q)return status==Status::applied;
  r.a=dsp_lab::runtime::detail::floorShiftI64<3>(I(x(at(1,0x23)))*q);r.x0=x(0x548d9);r.a+=I(r.x0)*q;put(0x548d9,transfer(r.a));r.a=I(x(at(1,4)))*q;r.x0=0x20000;r.x1=get(Space::y,0x16);if(r.b>I(r.x0)*q)r.a-=I(r.x1)*q;put(at(1,4),transfer(r.a));r.a=I(x(at(1,5)))*q-q;put(at(1,5),transfer(r.a));r.a=I(x(0x54142))*q+q;put(0x54142,transfer(r.a));
  r.x0=0x10000;r.a=I(x(at(0,0xd)))*q+I(r.x0)*q;put(at(0,7),r.x0);put(at(0,0xd),transfer(r.a));r.b=I(x(at(0,8)))*q;r.x1=0x50000;r.a=I(x(at(1,8)))*q;r.x0=0x10000;const bool immediate=r.b>=I(r.x1)*q;if(r.b==I(r.x1)*q)r.a-=I(r.x0)*q;put(at(1,8),transfer(r.a));
  if(!immediate){r.a=I(x(0x1f3a))*q;if(r.a>=I(0x100000)*q)return mark();return status==Status::applied;}
  if(!loadWork(0)||!context(canonical_program_context::Entry::load5430B))return false;return retire();
 }
 bool selectSteal()noexcept{
  r.a=0;r.r[0]=0x1f77;r.x0=x(0x54134);put(0x1f7d,r.x0);put(0x34,0);r.x0=get(Space::y,0x17);put(0x35,r.x0);put(0x36,r.x0);bool activity=false,finished=false;
  for(unsigned visit=0;visit<1024&&status==Status::applied;++visit){
   r.a=I(x(at(0,6)))*q;r.x1=0x10000;r.r[0]=bits(transfer(r.a));if(!r.a){finished=true;break;}r.a=I(x(at(0,7)))*q;if(!activity)r.b=I(0x100000)*q;if(r.a==I(r.x1)*q)continue;
   r.a=I(x(at(0,0x10)))*q;if(!activity&&r.a>0&&r.b>r.a)activity=true;
   if(activity){r.b=I(x(0x36))*q;if(r.a>=0&&r.b>=r.a){put(0x36,transfer(r.a));put(0x34,word(r.r[0]));}}
   else{r.r[1]=bits(x(at(0,0)));if(!context(canonical_program_context::Entry::select113))return false;r.a=I(x(at(0,7)))*q;r.x0=x(at(1,0xa));r.a+=I(r.x0)*q;r.x0=x(0x35);if(r.a<=I(r.x0)*q){put(0x35,transfer(r.a));put(0x34,word(r.r[0]));}}
  }
  if(status!=Status::applied)return false;if(!finished){status=Status::invalidChain;return false;}r.a=I(x(0x34))*q;r.r[0]=bits(transfer(r.a));if(r.a&&!steal())return false;r.a=I(x(0x34))*q;return status==Status::applied;
 }
 bool stealProgram(bool global)noexcept{
  if(!global&&!context(canonical_program_context::Entry::select113))return false;r.r[0]=0x1f77;r.x0=global?x(0x54134):x(at(1,0xb));put(global?0x1f7d:0x1f79,r.x0);
  for(unsigned visit=0;visit<1024&&status==Status::applied;++visit){r.a=I(x(at(0,global?6:2)))*q;r.r[0]=bits(transfer(r.a));if(!r.a)return status==Status::applied;if(!steal())return false;}if(status==Status::applied)status=Status::invalidChain;return false;
 }
 bool retireAll()noexcept{
  r.r[0]=0x1f77;r.x0=x(0x1f43);put(0x1f79,r.x0);for(unsigned visit=0;visit<1024&&status==Status::applied;++visit){if(!loadWork(0x1f79))return false;if(!r.a)return true;if(!retire())return false;}if(status==Status::applied)status=Status::invalidChain;return false;
 }
 bool run(Entry entry)noexcept{
  switch(entry){case Entry::steal544EE:return selectSteal();case Entry::stealProgram54522:return stealProgram(false);case Entry::stealAll5452E:return stealProgram(true);case Entry::retireAll5453A:return retireAll();case Entry::steal54546:return steal();case Entry::retire5457D:return retire();case Entry::unlink545AF:return unlink();case Entry::active545DD:return active();case Entry::pending547BD:return pending();case Entry::load54416:return loadWork(0x1f79);case Entry::load54419:return loadWork(0x1f7b);case Entry::load5441B:return loadWork(0);case Entry::save54426:return saveWork();case Entry::mark55FF7:return mark();case Entry::physical55FFE:return physicalCurrent();case Entry::physical53658:return physical();case Entry::scan53678:return scanPhysical();case Entry::gate4FD00:return gate();}status=Status::invalidInput;return false;
 }
};
}
// The resource producer publishes ordered pending DMA commands; completion is
// the separate concrete peripheral/event phase, never inferred by retirement.
template<class Read,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept{
 auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next};if(!visit.valid()||!visit.run(entry))return visit.status;registers=next;writes=pending;return Status::applied;
}
}

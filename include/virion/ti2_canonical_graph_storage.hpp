#pragma once
#include "ti2_canonical_builder_workspace.hpp"
#include "ti2_canonical_geometry.hpp"
#include "ti2_descriptor_compiler.hpp"

namespace virion::ti2::canonical_graph_storage {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;
using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=linked_shrink::Status;
enum class Entry {census54C2A,physical54C72,globals54D3F,controlCensus55196,audioCensus551A2,controlStorage551AA,audioStorage551C2};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;
 using Base::r;using Base::q;using Base::get;using Base::put;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;
 Machine(const Read& read,Writes& writes,Registers& registers)noexcept:Base{read,writes,registers}{}
 bool good()const noexcept{return this->status==Status::applied;}
 static I logic(I value,unsigned mask)noexcept {
  return dsp_lab::sign_extend(std::uint64_t(value)&(0xff000000ffffffULL|(std::uint64_t(mask)<<24)),56);
 }
 void reject()noexcept{if(good())this->status=Status::invalidInput;}
 void censusDefinition()noexcept {
  r.n[0]=2;r.b=I(get(0x1f8d))*q;r.x0=get(0x1f8e);r.r[0]=bits(wave_cache::transfer(r.b));
  if(!good())return;if(r.b>=I(r.x0)*q){reject();return;}
  put(at(0),wave_cache::transfer(r.a));r.a=I(get(r.r[4]))*q;r.a=logic(r.a,0xf80000);
  r.x0=get(0x1f8c);r.x1=stored(r.r[0]);r.a=wrap(r.a-I(r.x0)*q);r.x0=0;r.a=wrap(r.a+I(r.x1)*q);
  put(at(0,1),r.x0);put(r.r[4],wave_cache::transfer(r.a));step(0,int(r.n[0]));put(0x1f8d,stored(r.r[0]));
 }
 void censusReference()noexcept {
  r.r[0]=bits(get(0x1f8d));r.n[0]=2;r.x0=get(0x1f8c);
  for(unsigned visit=0;visit<descriptor_compiler::maximumRows&&good();++visit){
   r.b=I(stored(r.r[0]))*q;const bool invalid=r.b<=I(r.x0)*q;step(0,-int(r.n[0]));r.y1=get(at(0));
   if(invalid){reject();return;}if(r.a!=I(r.y1)*q)continue;
   r.a=I(get(r.r[4]))*q;r.a=logic(r.a,0xf80000);r.x0=get(0x1f8c);r.x1=stored(r.r[0]);r.a=wrap(r.a-I(r.x0)*q);r.x0=0;r.a=wrap(r.a+I(r.x1)*q);
   r.b=wrap(I(get(at(0,1)))*q-q);put(r.r[4],wave_cache::transfer(r.a));put(at(0,1),wave_cache::transfer(r.b));return;
  }
  reject();
 }
 void globalDefinition()noexcept {
  r.r[0]=bits(get(0x54d05));r.n[0]=3;r.a=logic(r.a,0x7ffff);r.b=I(stored(r.r[0]))*q;r.x0=get(0x54d06);
  if(!good())return;if(r.b>=I(r.x0)*q){reject();return;}
  put(at(0),stored(unsigned(std::uint64_t(r.a)>>24)));r.x1=get(0x54d08);r.a=I(r.x1)*q;
  put(at(0,1),r.x1);r.a=wrap(r.a+q);put(at(0,2),r.y1);put(0x54d08,wave_cache::transfer(r.a));step(0,int(r.n[0]));put(0x54d05,stored(r.r[0]));
 }
 void censusGlobal()noexcept {
  r.r[0]=bits(get(0x54d04));r.n[0]=3;
  for(unsigned visit=0;visit<descriptor_compiler::maximumRows&&good();++visit){
   r.x0=get(0x54d05);r.b=I(stored(r.r[0]))*q;r.y0=get(at(0));
   if(!good())return;
   if(r.b>=I(r.x0)*q){r.y1=0;globalDefinition();r.a=wrap(I(stored(0xb00000))*q+I(r.x1)*q);put(r.r[4],wave_cache::transfer(r.a));return;}
   const bool found=r.a==I(r.y0)*q;step(0,int(r.n[0]));if(!found)continue;
   step(0,-int(r.n[0]));r.a=wrap(I(get(at(0,1)))*q+I(stored(0xb00000))*q);put(r.r[4],wave_cache::transfer(r.a));return;
  }
  reject();
 }
 void census()noexcept {
  for(unsigned visit=0;visit<descriptor_compiler::maximumWords&&good();++visit){
   r.y1=get(r.r[4]);step(4,1);r.a=I(0x54c22)*q;if(r.a==I(r.y1)*q)return;
   r.a=logic(I(r.y1)*q,0xc00000);if(r.a!=I(stored(0x800000))*q)continue;
   r.y1=stored(bits(r.y1)&0x7fffff);r.a=wrap(I(0x1f8f)*q+32*I(r.y1));r.r[1]=bits(wave_cache::transfer(r.a));
   r.a=I(r.y1)*q;step(4,-1);r.a=logic(r.a,0x7ffff);r.r[1]=bits(get(r.r[1]));
   const unsigned kind=bits(r.y1)>>19;
   if(!good())return;if(kind>=descriptor_compiler::censusHandlers.size()||r.r[1]!=descriptor_compiler::censusHandlers[kind]){reject();return;}
   if(kind==2||kind==3)censusReference();else if(kind==4||kind==5)censusDefinition();else if(kind==6)censusGlobal();
   step(4,1);
  }
  reject();
 }
 void newPhysical()noexcept {
  r.x0=get(0x1f9b);r.a=wrap(I(r.x0)*q+I(r.x1)*q);put(0x1f9b,wave_cache::transfer(r.a));
  put(at(0,3),r.x1);put(at(0,2),r.y0);put(at(0,1),r.x0);put(at(0),r.y1);
  r.a=I(r.x0)*q;r.y1=get(0x1f9a);r.a=wrap(r.a+I(r.y1)*q);put(r.r[4],wave_cache::transfer(r.a));step(0,int(r.n[0]));put(0x1f98,stored(r.r[0]));
 }
 void physicalDefinition(bool vector)noexcept {
  step(0,int(r.n[0]));r.x1=vector?get(0x1f9d):this->y(0x16);r.y0=get(at(0,1));
  if(!vector){r.b=I(get(0x1f9c))*q;if(r.b){r.r[0]=bits(get(0x1f98));r.n[0]=4;newPhysical();return;}}
  r.r[0]=bits(get(0x1f97));r.n[0]=4;
  for(unsigned visit=0;visit<descriptor_compiler::maximumRows&&good();++visit){
   r.x0=get(0x1f98);r.a=I(stored(r.r[0]))*q;if(!good())return;
   if(r.a>=I(r.x0)*q){newPhysical();return;}
   r.a=I(get(at(0,2)))*q;step(0,int(r.n[0]));if(r.a<0)continue;
   step(0,-int(r.n[0]));r.b=I(get(at(0,3)))*q;const bool small=r.b<I(r.x1)*q;step(0,int(r.n[0]));if(small)continue;
   r.a=I(r.x1)*q;r.x0=this->y(0x16);if(r.a==I(r.x0)*q)r.a=wrap(r.a-r.b);if(r.a<0)continue;
   step(0,-int(r.n[0]));put(at(0,2),r.y0);put(at(0),r.y1);r.a=I(get(at(0,1)))*q;r.y1=get(0x1f9a);r.a=wrap(r.a+I(r.y1)*q);put(r.r[4],wave_cache::transfer(r.a));return;
  }
  reject();
 }
 void physicalReference(bool vector)noexcept {
  r.r[0]=bits(get(0x1f97));r.n[0]=4;r.x1=vector?get(0x1f9d):this->y(0x16);
  for(unsigned visit=0;visit<descriptor_compiler::maximumRows&&good();++visit){
   r.a=I(get(at(0)))*q;const bool found=r.a==I(r.y1)*q;step(0,int(r.n[0]));if(!found)continue;
   step(0,-int(r.n[0]));r.b=wrap(I(get(at(0,2)))*q+q);r.y1=get(0x1f9a);put(at(0,2),wave_cache::transfer(r.b));r.a=wrap(I(get(at(0,1)))*q+I(r.y1)*q);put(r.r[4],wave_cache::transfer(r.a));return;
  }
  reject();
 }
 void physical()noexcept {
  r.a=I(this->y(0x16))*q;r.y0=this->y(0x2c);
  if(!good())return;if(r.y0<0||r.y0>12){reject();return;}
  r.a=wrap(I((std::uint64_t(r.a)<<unsigned(r.y0))&0xffffffffffffffULL));r.a=wrap(r.a+32*q);put(0x1f9d,wave_cache::transfer(r.a));
  for(unsigned visit=0;visit<descriptor_compiler::maximumWords&&good();++visit){
   r.a=I(get(r.r[4]))*q;step(4,1);
   if(r.a>=0){
    r.x0=0x54c22;r.b=I(get(0x1f9c))*q;if(r.a==I(r.x0)*q){r.y0=get(0x1f9b);return;}
    if(r.a==I(0xf83)*q||r.a==I(0x5b702)*q)r.b=I(r.x0)*q;
    if(r.a==I(0xf8d)*q||r.a==I(0x5b714)*q)r.b=0;
    put(0x1f9c,wave_cache::transfer(r.b));continue;
   }
   r.y1=wave_cache::transfer(r.a);r.a=logic(r.a,0xc00000);if(r.a!=I(stored(0x800000))*q)continue;
   r.y1=stored(bits(r.y1)&0x7fffff);r.a=wrap(I(0x1f9e)*q+32*I(r.y1));r.r[1]=bits(wave_cache::transfer(r.a));
   r.a=I(r.y1)*q;step(4,-1);r.a=logic(r.a,0x7ffff);r.r[1]=bits(get(r.r[1]));r.r[0]=bits(stored(unsigned(std::uint64_t(r.a)>>24)));r.y1=stored(r.r[0]);r.n[0]=bits(get(0x1f8c));
   const unsigned kind=(bits(get(r.r[4]))>>19)&7;
   if(!good())return;if(r.r[1]!=descriptor_compiler::physicalHandlers[kind]){reject();return;}
   if(kind==2||kind==3)physicalReference(kind==3);else if(kind==4||kind==5)physicalDefinition(kind==5);else if(kind==6){r.x0=get(0x54d07);r.a=wrap(r.a+I(r.x0)*q);put(r.r[4],wave_cache::transfer(r.a));}
   step(4,1);
  }
  reject();
 }
 void globals()noexcept {
  r.y0=get(0x54d08);r.r[4]=bits(get(0x54d07));r.r[0]=bits(get(0x54d04));r.n[0]=3;
  if(!good())return;if(r.y0<0||unsigned(r.y0)>descriptor_compiler::maximumRows){reject();return;}
  for(unsigned i=0;i<unsigned(r.y0)&&good();++i){r.x0=get(at(0,2));put(r.r[4],r.x0);step(4,1);step(0,int(r.n[0]));}
 }
 void controlCensus()noexcept {r.y0=9;this->sy(0x2c,r.y0);r.r[4]=bits(get(0x1f64));census();r.r[4]=bits(get(0x1f67));census();}
 void audioCensus()noexcept {
  r.y0=44;if(good()){
   const auto result=canonical_geometry::process(canonical_geometry::Entry::initialize181,r,this->original,this->writes);
   using S=canonical_geometry::Status;if(result!=S::applied)this->status=result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:result==S::unsupportedAddressing?Status::unsupportedAddressing:result==S::invalidAddress?Status::invalidAddress:Status::invalidInput;
  }
  r.r[4]=bits(get(0x1f6a));census();
 }
 void controlStorage()noexcept {
  r.x0=0xe00;put(0x1f9a,r.x0);r.y0=9;this->sy(0x2c,r.y0);r.y0=get(0x54d08);r.r[6]=0x1f4e;this->allocate();put(0x54d07,r.y1);
  r.r[4]=bits(get(0x1f64));physical();r.r[4]=bits(get(0x1f67));physical();
 }
 void audioStorage()noexcept {r.y0=8;this->sy(0x2c,r.y0);r.r[4]=bits(get(0x1f6a));physical();globals();}
};
}
// Full CPU/register bodies over actual canonical resources. Handlers are
// authenticated against their original RAM table cells. Missing definitions,
// DEBUG capacity paths and unknown handlers reject the entire transaction.
template<class Read,class Writes>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 if(unsigned(entry)>unsigned(Entry::audioStorage551C2)||!canonical_builder_workspace::detail::valid(registers))return Status::invalidInput;
 auto returned=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,returned};
 switch(entry){
 case Entry::census54C2A:machine.census();break;case Entry::physical54C72:machine.physical();break;case Entry::globals54D3F:machine.globals();break;
 case Entry::controlCensus55196:machine.controlCensus();break;case Entry::audioCensus551A2:machine.audioCensus();break;
 case Entry::controlStorage551AA:machine.controlStorage();break;case Entry::audioStorage551C2:machine.audioStorage();break;
 }
 if(!machine.good())return machine.status;registers=returned;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_graph_storage

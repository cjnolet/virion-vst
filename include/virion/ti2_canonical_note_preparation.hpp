#pragma once
#include <virion/ti2_canonical_clock.hpp>
#include <virion/ti2_canonical_activation.hpp>
#include <virion/ti2_canonical_retirement.hpp>
#include <virion/ti2_canonical_voice_initialization.hpp>
namespace virion::ti2::canonical_note_preparation {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=linked_shrink::Status;
enum class Entry:unsigned {phase5305F=0x5305f,activation52F8A=0x52f8a,activation5CCDB=0x5ccdb,allocate5442F=0x5442f,create54484=0x54484,link544BD=0x544bd,link544D6=0x544d6,admit546A7=0x546a7,physical55FE5=0x55fe5,retriggerPrefix564B4=0x564b4};
struct Result {unsigned continuation=0;bool returned=true;};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;using Base::r;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;
 Machine(const Read&read,Writes&w,Registers&r)noexcept:Base{read,w,r}{}
 static Word transfer(I a)noexcept{return wave_cache::transfer(a);}static I high(I a)noexcept{return canonical_clock::detail::high(a);}static I half(I a)noexcept{return canonical_clock::detail::half(a);}static I left(I a,unsigned n)noexcept{return canonical_clock::detail::shift(a,n);}
 bool good()const noexcept{return this->status==Status::applied;}
 bool context()noexcept {if(!good())return false;const auto s=canonical_program_context::process(canonical_program_context::Entry::load5430B,r,this->original,this->writes);using S=canonical_program_context::Status;if(s!=S::applied)this->status=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return good();}
 bool primitive(unsigned entry)noexcept {if(!good())return false;canonical_voice_initialization::Reject reject;const auto s=canonical_voice_initialization::process(entry,r,this->original,this->writes,reject);using S=canonical_voice_initialization::Status;if(s.status!=S::applied)this->status=s.status==S::missingWord?Status::missingWord:s.status==S::capacity?Status::capacity:s.status==S::unsupportedAddressing?Status::unsupportedAddressing:s.status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return good();}
 bool save()noexcept {if(!good())return false;const auto s=canonical_retirement::process(canonical_retirement::Entry::save54426,r,this->original,this->writes);using S=canonical_retirement::Status;if(s!=S::applied)this->status=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return good();}
 bool phase()noexcept {
  r.r[2]=0x49a62;r.n[2]=5;r.b=0;r.x1=stored(r.r[1]);
  for(unsigned i=0;i<16&&good();++i){r.x0=get(r.r[2]);step(2,1);r.a=I(get(r.r[2]))*q;step(2,-1);if(r.a==I(r.x1)*q&&r.b<I(r.x0)*q){r.b=I(r.x0)*q;r.r[4]=r.r[2];}step(2,int(r.n[2]));}
  r.a=wrap(I(get(0x49a61))*q+2*q);r.r[5]=bits(get(at(0,0x2b)));put(0x49a61,transfer(r.a));r.x0=0;
  if(r.b){put(r.r[4],r.x0);r.x0=get(at(4,2));put(at(0,0x1a),r.x0);r.x0=get(at(4,3));sy(at(0,0x20),r.x0);r.x0=get(at(4,4));put(at(5,5),r.x0);}
  else{if(!primitive(0x4fe7e))return false;r.x0=y(0x46ac3);put(at(0,0x1a),r.x0);if(!primitive(0x4fe7e))return false;r.x0=y(0x46ac3);sy(at(0,0x20),r.x0);if(!primitive(0x4fe7e))return false;r.x0=y(0x46ac3);put(at(5,5),r.x0);}
  if(good())this->mapPart();return good();
 }
 bool activation(bool global)noexcept {
  if(!global){r.a=I(get(at(1,0xf)))*q;if(r.a||!good())return good();sy(0xe,stored(r.r[5]));r.r[2]=bits(y(0x4848f));r.r[5]=0x48490;}
  else{r.r[2]=bits(get(0x5ccea));r.r[5]=0x5cceb;}
  r.a=I(stored(r.r[2]))*q;if(r.a>I(global?0x5ccfa:0x4849f)*q)r.r[2]=r.r[5];if(!global)r.r[5]=bits(y(0xe));r.a=I(get(r.r[2]))*q;step(2,1);if(global)put(0x5ccea,stored(r.r[2]));else sy(0x4848f,stored(r.r[2]));return good();
 }
 bool allocateWork()noexcept {r.a=0;r.r[0]=0x1f77;for(unsigned i=0;i<21&&good();++i){put(r.r[0],transfer(r.a));step(0,1);}r.y0=21;r.r[6]=0x1f8a;this->allocate();put(0x54135,r.y1);return good();}
 bool linkActive()noexcept {r.r[0]=bits(get(0x54135));r.a=I(get(0x1f44))*q;r.r[2]=bits(transfer(r.a));if(r.a){r.r[1]=bits(get(at(2,3)));put(0x1f7b,stored(r.r[2]));put(0x1f7a,stored(r.r[1]));put(at(2,3),stored(r.r[0]));put(at(1,4),stored(r.r[0]));}else{put(0x1f7b,stored(r.r[0]));put(0x1f7a,stored(r.r[0]));}put(0x1f44,stored(r.r[0]));return good();}
 bool linkAll()noexcept {r.a=I(get(0x1f43))*q;r.r[0]=bits(get(0x54135));r.r[2]=bits(transfer(r.a));if(r.a)put(at(2,1),stored(r.r[0]));put(0x1f43,stored(r.r[0]));put(0x1f79,stored(r.r[2]));r.a=I(get(0x54134))*q;r.r[2]=bits(transfer(r.a));if(r.a)put(at(2,5),stored(r.r[0]));put(0x54134,stored(r.r[0]));put(0x1f7d,stored(r.r[2]));return good();}
 bool addCost(bool delayed)noexcept {r.b=dsp_lab::runtime::detail::floorShiftI64<3>(I(get(0x1f5b))*q);r.a=I(get(delayed?0x548db:0x548d8))*q;r.a=wrap(r.a+r.b);r.x0=get(0x548d5);r.y0=transfer(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);put(delayed?0x548db:0x548d8,transfer(r.a));return good();}
 bool pending()noexcept {
  r.x0=get(0x54145);put(0x1f89,r.x0);r.x0=0x70000;put(0x1f7f,r.x0);r.a=wrap(I(get(0x54141))*q+q);put(0x54141,transfer(r.a));r.a=dsp_lab::runtime::detail::floorShiftI64<3>(I(get(0x1f5b))*q);r.x0=get(0x548db);r.a=wrap(r.a+I(r.x0)*q);put(0x548db,transfer(r.a));r.a=I(get(0x1f46))*q;r.r[0]=bits(get(0x54135));r.r[2]=bits(transfer(r.a));if(r.a)put(at(2,4),stored(r.r[0]));else put(0x1f47,stored(r.r[0]));put(0x1f46,stored(r.r[0]));put(0x1f7a,stored(r.r[2]));return save();
 }
 bool admitWork()noexcept {
  r.a=I(get(0x1f3b))*q;r.x0=0x80000;if(r.a>=I(r.x0)*q)return pending();r.a=I(get(0x55248))*q;r.x0=0x7f0000;if(r.a>I(r.x0)*q)return pending();
  r.a=wrap(I(get(0x54145))*q-I(get(0x55865))*q);r.a=dsp_lab::runtime::detail::floorShiftI64<10>(I(high(r.a))*q);r.x0=y(0x2a);const bool delayed=r.a>=I(r.x0)*q;sy(0x34,transfer(r.a));
  if(delayed){r.x0=0x3ff;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;sy(0x34,transfer(r.a));if(!addCost(true))return false;r.x0=0x60000;put(0x1f7f,r.x0);r.a=wrap(I(get(0x1f3e))*q+q);put(0x1f3e,transfer(r.a));r.a=I(get(0x1f52))*q;r.x0=y(0x34);r.a=wrap(r.a+I(r.x0)*q);r.x1=0x600;if(r.a>=I(r.x1)*q)r.a=wrap(r.a-I(r.x1)*q);put(0x1f89,transfer(r.a));if(!linkActive())return false;r.x0=get(0x1f7b);put(0x1f44,r.x0);return save();}
  r.a=I(get(0x54141))*q;if(r.a>0)return pending();r.b=left(I(get(0x548d8))*q,3);r.a=I(get(0x1f5b))*q;r.x1=0x2a0000;r.y0=transfer(r.a);if(r.a>I(r.x1)*q)r.a=I(r.x1)*q;r.b=half(wrap(r.b+r.a));r.a=I(get(0x548d4))*q;r.x1=transfer(r.b);r.x0=0x300000;const bool low=r.a<I(r.x0)*q;r.a=I(get(0x54144))*q;if(low)r.a=wrap(r.a+I(r.x0)*q);if(r.a)r.b=wrap(r.b+I(r.x1)*q);r.b=wrap(r.b+I(r.x1)*q);r.x0=get(0x54142);r.a=left(left(wrap(2*I(r.y0)*r.x0),20),1);r.b=wrap(r.b+r.a);r.x0=get(0x548db);r.b=wrap(r.b+I(r.x0)*q);r.a=I(get(0x55248))*q;r.x0=get(0x545fc);r.a=wrap(r.a-I(r.x0)*q);r.x0=get(0x548cf);r.x1=0x400000;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;r.a=wrap(r.a-I(r.x1)*q);if(r.a>0)r.a=left(r.a,1);r.a=wrap(r.a+I(r.x1)*q);r.a=wrap(r.a+r.b);r.x0=0x7f0000;if(r.a>=I(r.x0)*q)return pending();
  r.a=I(y(0x34))*q;r.b=I(get(0x1f52))*q;if(r.a>=0)r.b=wrap(r.b+r.a);r.x1=0x600;if(r.b>=I(r.x1)*q)r.b=wrap(r.b-I(r.x1)*q);put(0x1f89,transfer(r.b));if(!addCost(false))return false;r.x0=0x50000;put(0x1f7f,r.x0);r.a=wrap(I(get(0x1f3e))*q+q);put(0x1f3e,transfer(r.a));r.x0=0x10000;r.a=wrap(I(get(0x1f40))*q+I(r.x0)*q);put(0x1f40,transfer(r.a));return linkActive()&&save();
 }
 bool create()noexcept {
  r.r[1]=0x1f38;this->admit();if(!good()||!allocateWork())return false;r.x0=get(0x54132);put(0x1f77,r.x0);r.y1=get(0x547d8);put(0x1f80,r.y1);r.y0=get(0x547d9);put(0x1f81,r.y0);r.x0=0x40000;put(0x1f7e,r.x0);r.a=wrap(I(get(0x1f83))*q+q);put(0x1f83,transfer(r.a));r.x0=-1;put(0x1f87,r.x0);r.x0=y(0x17);put(0x1f86,r.x0);if(!activation(true))return false;put(0x1f85,transfer(r.a));r.a=wrap(I(get(0x1f3d))*q+q);r.b=wrap(I(get(0x1f3c))*q+q);put(0x1f3d,transfer(r.a));put(0x1f3c,transfer(r.b));r.a=wrap(I(get(0x5412e))*q+q);put(0x5412e,transfer(r.a));return linkAll()&&admitWork();
 }
 bool physical()noexcept {put(0x547d8,r.y1);put(0x547d9,r.y0);r.r[1]=bits(get(at(1,0x126)));if(!context()||!create())return false;r.r[0]=bits(get(0x54135));r.r[2]=bits(y(2));r.x0=get(2);put(at(0,0x14),r.x0);put(at(2,0x33),stored(r.r[0]));return good();}
 bool retrigger()noexcept {r.r[5]=bits(get(at(5,0x33)));sy(0x34,stored(r.r[1]));if(good()){const auto s=canonical_part_context::process(canonical_part_context::Entry::select24C,r,this->original,this->writes);using S=canonical_part_context::Status;if(s!=S::applied)this->status=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::invalidAddress?Status::invalidAddress:Status::invalidInput;}r.x0=-1;sy(at(5,0x10),r.x0);r.a=I(y(at(5,7)))*q;r.x0=0x20000;if(r.a<=I(r.x0)*q){r.a=wrap(I(get(at(1,4)))*q+q);r.x0=0;sy(at(5,0xd),r.x0);put(at(1,4),transfer(r.a));}r.a=I(y(at(5,8)))*q;r.x0=0x40000;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;sy(at(5,7),r.x0);sy(at(5,8),transfer(r.a));r.r[1]=bits(y(0x34));return good();}
 bool run(Entry entry)noexcept {switch(entry){case Entry::phase5305F:return phase();case Entry::activation52F8A:return activation(false);case Entry::activation5CCDB:return activation(true);case Entry::allocate5442F:return allocateWork();case Entry::create54484:return create();case Entry::link544BD:return linkActive();case Entry::link544D6:return linkAll();case Entry::admit546A7:return admitWork();case Entry::physical55FE5:return physical();case Entry::retriggerPrefix564B4:return retrigger();}this->status=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes,Result&result)noexcept {auto next=registers;auto pending=writes;if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)return Status::invalidInput;detail::Machine<Read,Writes>machine{read,pending,next};if(!machine.run(entry))return machine.status;registers=next;writes=pending;result=entry==Entry::retriggerPrefix564B4?Result{0x564cb,false}:Result{};return Status::applied;}
}

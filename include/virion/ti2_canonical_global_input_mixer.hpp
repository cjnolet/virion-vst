#pragma once
#include <virion/ti2_canonical_postmix.hpp>
namespace virion::ti2::canonical_global_input_mixer {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;
using Space=wave_cache::Space;using Journal=program_context::Journal;
using Status=canonical_program_supervisor::Status;using Result=canonical_program_supervisor::Result;using Reject=canonical_program_supervisor::Reject;
enum class Entry:unsigned {service50565=0x50565,copy50580=0x50580};
namespace detail {
template<class Read,class Writes,class Calls>class Machine:public canonical_postmix::Machine<Read,Writes,Calls>{
 using Base=canonical_postmix::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::q;using Base::get;using Base::y;using Base::put;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::transfer;using Base::good;
 Machine(const Read&read,Writes&writes,Registers&state,Calls&calls):Base{read,writes,state,calls}{}
 bool copy()noexcept {
  r.r[5]=bits(y(at(1,0)));r.n[2]=0x1f;if(!good())return false;
  if(r.r[5]==0x55440||r.r[5]==0x55452)Base::descriptor(r.r[5]);else if(!Base::external(r.r[5]))return false;
  if(!good())return false;step(4,stored(r.n[4]));r.n[6]=bits(y(0x34));r.n[1]=2;r.n[4]=r.n[6];r.r[1]=r.r[0];r.n[0]=r.n[1];r.x1=-8388608;
  r.y0=Base::takeY(6,stored(r.n[6]));r.a=wrap(-2*I(r.x1)*r.y0);step(0,1);
  r.y0=Base::takeY(4,stored(r.n[4]));r.b=wrap(-2*I(r.x1)*r.y0);r.y0=Base::takeY(6,stored(r.n[6]));
  const unsigned count=r.n[2];
  for(unsigned i=0;i<count&&good();++i){
   const auto oldA=transfer(r.a);r.a=wrap(-2*I(r.x1)*r.y0);put(r.r[1],oldA);step(1,stored(r.n[1]));r.y0=Base::takeY(4,stored(r.n[4]));
   const auto oldB=transfer(r.b);r.b=wrap(-2*I(r.x1)*r.y0);put(r.r[0],oldB);step(0,stored(r.n[0]));r.y0=Base::takeY(6,stored(r.n[6]));
  }
  put(r.r[1],transfer(r.a));put(r.r[0],transfer(r.b));r.m[4]=r.m[0];r.m[6]=r.m[0];return good();
 }
 void service()noexcept {
  r.a=I(y(0xb52))*q;if(!good()||!r.a)return;
  r.b=I(y(0x48293))*q;r.r[1]=0x51f00;r.r[2]=0x51f42;if(r.b)r.r[1]=r.r[2];r.r[0]=0x4c200;if(!copy())return;
  r.b=I(y(0x48293))*q;r.r[1]=0x51f03;r.r[2]=0x51f45;if(r.b)r.r[1]=r.r[2];r.r[0]=0x4c240;copy();
 }
};
}
// Actual global input descriptor copy and its two-channel caller. Native
// 55440/55452 providers retain their original physical ring/AGU state; another
// provider requires a concrete native Calls policy. External X-store/Y-read
// ordering must preserve actual shared-memory aliases. Nothing fabricates missing PCM.
template<class Read,class Calls,class Writes=Journal>Result process(Entry entry,Registers& registers,const Read& read,Writes&writes,Calls& calls)noexcept {
 if(entry!=Entry::service50565&&entry!=Entry::copy50580)return {Status::invalidInput};
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return {Status::invalidInput};
 for(auto v:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(v))return {Status::invalidInput};
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto next=registers;auto pending=writes;auto actual=calls;detail::Machine<Read,Writes,Calls> m{read,pending,next,actual};if(entry==Entry::service50565)m.service();else m.copy();const auto result=m.result();if(!result)return result;registers=next;writes=pending;calls=actual;return result;
}
}

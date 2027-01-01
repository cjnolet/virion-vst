#pragma once
#include <virion/ti2_canonical_retirement.hpp>
#include <virion/ti2_canonical_clock.hpp>
namespace virion::ti2::canonical_global_input {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;
using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_release::Status;
enum class Entry:unsigned {scratch530B6=0x530b6,filter52231=0x52231,attenuate5212B=0x5212b,serviceD84=0xd84};
namespace detail {
template<class Read,class Writes>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;
 using Base::r;using Base::q;using Base::status;using Base::x;using Base::get;using Base::put;using Base::store;using Base::step;using Base::bits;using Base::word;using Base::transfer;
 Visit(const Read&read,Writes&writes,Registers&state):Base{read,writes,state}{}
 bool good()const noexcept{return status==Status::applied;}
 static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}
 void scratch()noexcept {
  r.a=0;
  for(unsigned at:{0xb52u,0xb51u,0xb53u}){
   r.a=bits(x(at));const auto low=word(unsigned(std::uint64_t(r.a)&0xffffffu));put(at,transfer(r.a));store(Space::y,at,low);r.a=0;
  }
 }
 void coefficient()noexcept {r.y0=get(Space::y,r.r[4]);step(4,1);}
 void filter()noexcept {
  r.a=I(get(Space::y,0xb52))*q;if(!good()||!r.a)return;
  r.m[0]=2;r.m[1]=2;r.m[4]=6;
  for(unsigned channel=0;channel<2&&good();++channel){
   r.r[2]=channel?0x4c240:0x4c200;r.r[4]=0x482a0;r.r[0]=bits(x(channel?0x482b3:0x482ab));r.r[1]=bits(x(channel?0x482b7:0x482af));r.x1=x(r.r[2]);coefficient();
   for(unsigned sample=0;sample<64&&good();++sample){
    r.a=wrap(2*I(r.x1)*r.y0);r.x0=x(r.r[0]);step(0,1);coefficient();
    for(unsigned tap=0;tap<6&&good();++tap){
     r.a=wrap(r.a+2*I(r.y0)*r.x0);
     if(tap==5)put(r.r[0],r.x1);
     else {const unsigned history=tap<2?0:1;r.x0=x(r.r[history]);if(tap==0||tap==2||tap==3)step(history,1);coefficient();}
    }
    r.x1=x(r.r[2]);coefficient();put(r.r[1],transfer(r.a));put(r.r[2],transfer(r.a));step(2,1);
   }
   put(channel?0x482b3:0x482ab,word(r.r[0]));put(channel?0x482b7:0x482af,word(r.r[1]));
  }
  r.m[0]=r.m[1]=r.m[4]=r.m[2];
 }
 void attenuate()noexcept {
  r.r[1]=0x4c200;r.r[4]=0x4c240;r.a=I(get(Space::y,0xb52))*q;r.y1=x(0x48297);if(!good()||!r.a)return;
  r.x0=x(r.r[1]);
  for(unsigned sample=0;sample<64&&good();++sample){
   r.a=wrap(2*I(r.x0)*r.y1);r.y0=get(Space::y,r.r[4]);r.a=wrap(I(std::uint64_t(r.a)<<6));
   r.b=wrap(2*I(r.y1)*r.y0);r.b=wrap(I(std::uint64_t(r.b)<<6));put(r.r[1],transfer(r.a));step(1,1);
   r.x0=x(r.r[1]);store(Space::y,r.r[4],transfer(r.b));step(4,1);
  }
 }
 void service()noexcept {
  r.a=I(x(0x48298))*q;if(r.a>0&&good())filter();if(!good())return;
  r.a=I(x(0x48297))*q;if(r.a&&good())attenuate();
 }
 void run(Entry entry)noexcept {switch(entry){case Entry::scratch530B6:scratch();break;case Entry::filter52231:filter();break;case Entry::attenuate5212B:attenuate();break;case Entry::serviceD84:service();break;}}
};
}
// Original CPU input conditioning: actual two-channel six-history filter,
// gain arithmetic, all prefetches and AGU histories. No input is synthesized.
template<class Read,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read&read,Writes&writes)noexcept {
 if(entry!=Entry::scratch530B6&&entry!=Entry::filter52231&&entry!=Entry::attenuate5212B&&entry!=Entry::serviceD84)return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next};if(!visit.valid())return visit.status;visit.run(entry);if(!visit.good())return visit.status;registers=next;writes=pending;return Status::applied;
}
}

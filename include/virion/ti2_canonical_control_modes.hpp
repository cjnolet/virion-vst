#pragma once
#include "ti2_canonical_remaining_controls.hpp"

namespace virion::ti2::canonical_control_modes {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Status=canonical_clock::Status;using RejectCalls=canonical_clock::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x51afb||entry==0x53217||entry==0x5143e||entry==0x51474||entry==0x5147e;}
namespace detail {
using namespace canonical_clock::detail;
template<class Read,class Writes,class Calls>bool execute(unsigned entry,Registers& r,IO<Read,Writes>& io,const Calls& calls)noexcept {
 const auto at=[&](unsigned reg,int delta){const auto address=dsp_lab::runtime::advanceDsp56300Address24(r.r[reg],delta<0?-delta:delta,r.m[reg],delta<0?dsp_lab::runtime::AddressDirection::subtract:dsp_lab::runtime::AddressDirection::add);if(!address){io.status=Status::invalidAddress;return 0u;}return *address;};
 const auto call=[&](unsigned target){
  const auto read=[&](Space area,unsigned address){return io.read(area,address);};
  if(target==0x50c42||target==0x50b3c){
   // These authentic external-memory entry words are RTS in this image.
   // A changed live word requires its actual native owner, never a no-op.
   if(io.get(Space::x,target)==0xc)return io.status==Status::applied;
   return canonical_clock::detail::external(target,r,io,calls);
  }
  const auto result=canonical_remaining_controls::process(target,r,read,io.writes,calls);if(result!=Status::applied)io.status=result;return io.status==Status::applied;
 };
 if(entry==0x5147e){r.x0=0;for(unsigned address:{0xcd3u,0x49940u,0x49941u,0x4994bu,0x4994fu,0x4994eu})io.put(Space::x,address,0);return io.status==Status::applied;}
 if(entry==0x51474){r.r[1]=bits(io.get(Space::x,0x4994e));if(!call(0x1d6))return false;r.b=I(raw(r.r[1]))*unit;r.a=0;io.put(Space::x,0x4994e,0);r.y0=0;if(!r.b)return io.status==Status::applied;entry=0x5143e;}
 if(entry==0x5143e){
  for(unsigned guard=0;guard<3&&io.status==Status::applied;++guard){
   io.put(Space::x,at(1,0x93),transfer(r.a));io.put(Space::x,at(1,0x115),raw(r.r[1]));if(r.a!=I(0x20000)*unit)r.a=0;if(!call(0x535af))return false;
   r.a=wrap(I(io.get(Space::x,at(1,0x93)))*unit-I(0x40000)*unit);
   if(r.a>=0){r.y0=transfer(r.a);r.a=wrap(I(0x51f8c)*unit+256*I(r.y0));r.x0=0x51f8e;const bool tooHigh=r.a>I(r.x0)*unit;r.r[2]=bits(transfer(r.a));if(tooHigh){r.a=0;continue;}r.x0=io.get(Space::y,r.r[2]);io.put(Space::x,0x4994d,r.x0);}
   r.b=I(io.get(Space::x,0x4994e))*unit;r.x0=raw(r.r[1]);if(!r.b)r.b=I(r.x0)*unit;if(r.b!=I(r.x0)*unit)return io.status==Status::applied;
   r.a=I(io.get(Space::x,at(1,0x93)))*unit;if(!r.a)r.b=0;io.put(Space::x,0x4994e,transfer(r.b));r.r[0]=0x49800;r.x0=32;r.a=0;
   for(unsigned outer=0;outer<32&&io.status==Status::applied;++outer)for(unsigned inner=0;inner<10&&io.status==Status::applied;++inner){io.put(Space::x,r.r[0],0);r.r[0]=at(0,1);}
   return call(0x50c42)&&call(0x50b3c);
  }
  if(io.status==Status::applied)io.status=Status::invalidInput;return false;
 }
 if(entry==0x51afb){
  io.put(Space::x,at(1,0xb1),transfer(r.a));r.y1=0x40000;const bool below=r.a<I(r.y1)*unit;r.a=wrap(r.a-I(r.y1)*unit);r.x0=0x10000;if(below)return io.status==Status::applied;
  r.a=wrap(r.a+I(r.x0)*unit);r.y0=transfer(r.a);
 }
 if(entry==0x51afb||entry==0x53217){
  r.a=wrap(I(0x48575)*unit+256*I(r.y0));r.x0=0x4858a;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.r[2]=bits(transfer(r.a));r.a=I(io.get(Space::x,r.r[2]))*unit;
  if(entry==0x51afb){r.a=wrap(r.a+I(r.y1)*unit);io.put(Space::x,at(1,0xb1),transfer(r.a));}return io.status==Status::applied;
 }
 io.status=Status::unsupportedEntry;return false;
}
}
template<class Read,class Writes,class Calls=RejectCalls>Status process(unsigned entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={})noexcept {
 if(!supports(entry))return Status::unsupportedEntry;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;canonical_clock::detail::IO<Read,Writes> io{read,pending};if(!detail::execute(entry,next,io,calls)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;
 registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_control_modes

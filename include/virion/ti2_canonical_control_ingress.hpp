#pragma once
#include "ti2_canonical_receiver_services.hpp"

namespace virion::ti2::canonical_control_ingress {
using Word=wave_cache::Word;using I=std::int64_t;using Space=wave_cache::Space;
using Registers=canonical_registers::State;using Status=canonical_clock::Status;
using ReturnStack=canonical_registers::ReturnStack;
namespace detail {
template<class Read,class ProgramRead,class Writes>struct Machine {
 Registers& r;canonical_clock::detail::IO<Read,Writes> io;const ProgramRead& program;
 const ReturnStack* stack;std::optional<unsigned> loopAddress;
 static constexpr I unit=0x1000000;
 Word get(Space s,unsigned at)noexcept{return io.get(s,at);}
 void put(Space s,unsigned at,Word value)noexcept{io.put(s,at,value);}
 static Word word(I v)noexcept{return canonical_clock::detail::raw(v);}
 static Word transfer(I v)noexcept{return wave_cache::transfer(v);}
 void move(unsigned index,int displacement)noexcept{
  if(io.status!=Status::applied)return;
  const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],displacement,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!next){io.status=Status::invalidAddress;return;}r.r[index]=*next;
 }
 bool receive()noexcept{
  if(io.status!=Status::applied)return false;
  const auto result=canonical_receiver_services::receiveFromEntry(r,io.original,io.writes,stack,loopAddress);
  if(result!=canonical_receiver_services::Status::applied)io.status=Status::unsupportedCall;
  return io.status==Status::applied;
 }
 bool run()noexcept{
  r.y1=get(Space::x,r.r[2]);move(2,1);r.r[0]=unsigned(get(Space::x,r.r[2]))&0xffffffu;move(2,-1);
  r.a=I(r.y0)*unit;put(Space::x,r.r[2],r.y0);move(2,1);
  if(io.status!=Status::applied)return false;
  const auto physical=canonical_memory::Owner::key(canonical_memory::Area::p,r.r[0]);if(!physical){io.status=Status::invalidAddress;return false;}
  auto instruction=io.writes.latest(*physical);if(!instruction)instruction=program(r.r[0]);if(!instruction||!wave_cache::word(*instruction)){io.status=Status::missingWord;return false;}
  r.b=I(*instruction)*unit;r.x1=word(r.r[2]);if(!r.b)return receive();
  r.b=I(get(Space::x,r.r[1]+0xb1))*unit;if(!r.b)return receive();
  r.r[0]=0x49951;r.n[0]=7;r.r[5]=0;r.n[5]=2;r.b=I(0x7f0000)*unit;
  bool matched=false;
  for(unsigned i=0;i<16&&io.status==Status::applied;++i){
   r.a=I(get(Space::x,r.r[0]))*unit;move(0,1);r.x0=word(r.r[1]);
   if(!r.a){r.y1=get(Space::x,r.r[0]);if(r.b>I(r.y1)*unit){r.r[5]=r.r[0];r.b=I(r.y1)*unit;}}
   move(0,1);r.a=I(get(Space::x,r.r[0]))*unit;move(0,1);
   const bool owner=r.a==I(r.x0)*unit;r.a=I(get(Space::x,r.r[0]))*unit;move(0,-1);move(0,-1);move(0,-1);
   if(owner&&r.a==I(r.x1)*unit){r.r[5]=r.r[0];matched=true;break;}move(0,int(r.n[0]));
  }
  if(!matched){
   r.a=I(word(r.r[5]))*unit;const bool empty=!r.a;r.a=I(r.y0)*unit;if(empty)return receive();
   move(5,1);put(Space::x,r.r[5],word(r.r[1]));move(5,1);put(Space::x,r.r[5],word(r.r[2]));move(5,1);
   put(Space::x,r.r[5],r.y0);move(5,1);put(Space::x,r.r[5],r.y0);move(5,-int(r.n[5]));move(5,-int(r.n[5]));move(5,-1);
  }
  r.a=I(get(Space::x,r.r[5]))*unit;
  r.b=dsp_lab::sign_extend((std::uint64_t(r.b)&0xffffffff000000ULL)|(unsigned(get(Space::y,0x481a1))&0xffffffu),56);
  r.b=canonical_clock::detail::wrap(r.b+1);put(Space::x,r.r[5],word(r.r[5]));move(5,1);
  const auto sequence=word(I(std::uint64_t(r.b)&0xffffffu));put(Space::x,r.r[5],sequence);move(5,int(r.n[5]));put(Space::y,0x481a1,sequence);
  r.b=I(get(Space::x,r.r[1]+0xb1))*unit;
  if(r.b>=I(0x40000)*unit){
   r.a=0;move(5,1);move(5,1);put(Space::x,r.r[5],r.y0);move(5,1);put(Space::x,r.r[5],0);move(5,-int(r.n[5]));
   r.y0=get(Space::x,r.r[5]);r.a=I(r.y0)*unit;return receive();
  }
  move(5,1);r.x0=get(Space::x,r.r[5]);
  if(!r.a){
   r.a=I(r.y0)*unit-I(r.x0)*unit;r.x1=0x20000;
   if((r.a<0?-r.a:r.a)>I(r.x1)*unit){
    r.b=I(get(Space::x,r.r[1]+0xb1))*unit;
    if(r.b==I(0x20000)*unit){r.a=I(r.y0)*unit;r.x1=0x300;r.a+=I(r.x1)*unit;r.x0=transfer(r.a);put(Space::x,r.r[5],r.x0);}
   }
  }
  r.a=I(r.y0)*unit;move(5,1);r.a-=I(r.x0)*unit;put(Space::x,r.r[5],r.y0);move(5,-1);
  r.y1=0x100000;r.x0=transfer(r.a);if(r.a<0)r.a=-r.a;r.b=I(get(Space::y,0x481a5))*unit;
  if(r.a>I(r.y1)*unit)r.a=I(r.y1)*unit;if(r.a<r.b)r.a=r.b;
  // Actual P51AF0, including its receiver-specific minimum and register effects.
  r.b=I(word(r.r[2]))*unit;r.y1=0x4fc0b;
  if(r.b==I(r.y1)*unit){r.b=I(get(Space::y,r.r[4]-2))*unit;r.x1=0x80000;if(!r.b&&r.a<I(r.x1)*unit)r.a=I(r.x1)*unit;}
  put(Space::y,0x481a4,r.x1);r.y0=transfer(r.a);r.a=2*I(r.y0)*r.x0;
  r.a=dsp_lab::runtime::detail::floorShiftI64<6>(r.a);
  r.y0=get(Space::y,r.r[5]);move(5,int(r.n[5]));put(Space::y,r.r[5],transfer(r.a));r.a=I(r.y0)*unit;
  return receive();
 }
};
}
// Native P51A10. ProgramRead supplies the actual first program word at the
// descriptor callback; absent code rejects rather than guessing eligibility.
// All ordered queue/base stores and final CB4 callbacks share one transaction.
template<class Read,class ProgramRead,class Writes>Status process(Registers& registers,const Read& read,const ProgramRead& program,Writes& writes,
 const ReturnStack* stack=nullptr,std::optional<unsigned> loopAddress=std::nullopt)noexcept{
 if((stack&&!stack->valid())||(loopAddress&&*loopAddress>0xffffffu))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,ProgramRead,Writes> m{next,{read,pending},program,stack,loopAddress};
 if(!m.run())return m.io.status;registers=next;writes=pending;return Status::applied;
}
}

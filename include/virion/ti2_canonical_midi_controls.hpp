#pragma once
#include <virion/ti2_canonical_control_ingress.hpp>
namespace virion::ti2::canonical_midi_controls {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=program_context::Journal;using Status=canonical_control_ingress::Status;
enum class Entry:unsigned {controller519BA=0x519ba,alternate519CE=0x519ce,pressure519D6=0x519d6,bend519D9=0x519d9};
namespace detail {
template<class Read,class ProgramRead,class Writes>struct Machine:canonical_control_ingress::detail::Machine<Read,ProgramRead,Writes>{
 using Base=canonical_control_ingress::detail::Machine<Read,ProgramRead,Writes>;
 using Base::r;using Base::io;using Base::get;using Base::move;using Base::transfer;
 static constexpr I q=0x1000000;
 Machine(Registers&r,const Read&read,const ProgramRead&program,Writes&writes,const ReturnStack*stack,std::optional<unsigned>la):Base{r,{read,writes},program,stack,la}{}
 bool good()const noexcept{return io.status==Status::applied;}
 static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 bool run(Entry entry)noexcept {
  if(entry==Entry::pressure519D6){r.r[2]=0x47b4d;return Base::run();}
  if(entry==Entry::bend519D9){r.x0=-0x400000;r.a=wrap(r.a+I(r.x0)*q);r.a=wrap(r.a+2*I(r.y1)*0x10000);r.a=wrap(I(std::uint64_t(r.a)<<1));r.r[2]=0x47b4f;r.y0=transfer(r.a);return Base::run();}
  const bool alternate=entry==Entry::alternate519CE;
  r.a=wrap(I(alternate?0x47c51:0x47b51)*q+512*I(r.y1));r.b=I(get(Space::x,alternate?0x48111:0x4810f))*q;r.r[2]=bits(transfer(r.a));if(!good())return false;
  if(r.b)return Base::run();if(alternate)return good();
  r.r[5]=0x4819b;move(2,1);r.x1=get(Space::x,r.r[2]);move(2,-1);
  for(unsigned i=0;i<6&&good();++i){r.a=I(get(Space::x,r.r[5]))*q;move(5,1);if(r.a==I(r.x1)*q)return Base::run();}
  return good();
 }
};
}
// Actual controller/alternate/pressure/bend MIDI frontends and their native
// 51A10/CB4 continuation. Whitelist, descriptors and program eligibility are
// read live; no portable parameter law or guessed callback is selected.
template<class Read,class ProgramRead,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read&read,const ProgramRead&program,Writes&writes,
 const ReturnStack*stack=nullptr,std::optional<unsigned>loopAddress=std::nullopt)noexcept {
 if((entry!=Entry::controller519BA&&entry!=Entry::alternate519CE&&entry!=Entry::pressure519D6&&entry!=Entry::bend519D9)||(stack&&!stack->valid())||(loopAddress&&*loopAddress>0xffffffu))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 for(auto v:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(v))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,ProgramRead,Writes> machine{next,read,program,pending,stack,loopAddress};if(!machine.run(entry))return machine.io.status;registers=next;writes=pending;return Status::applied;
}
}

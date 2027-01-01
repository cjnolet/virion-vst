#pragma once
#include <virion/ti2_canonical_program_supervisor.hpp>
namespace virion::ti2::canonical_global_programs {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=program_context::Journal;using Status=canonical_program_supervisor::Status;
using Result=canonical_program_supervisor::Result;using Reject=canonical_program_supervisor::Reject;
enum class Entry:unsigned {selected560D8=0x560d8};
namespace detail {
template<class Read,class Writes,class Calls>class Machine:public canonical_program_supervisor::Machine<Read,Writes,Calls>{
 using Base=canonical_program_supervisor::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::q;using Base::get;using Base::y;using Base::at;using Base::bits;using Base::stored;using Base::good;using Base::issue;
 Machine(const Read& read,Writes& writes,Registers& state,Calls& calls):Base{read,writes,state,calls}{}
 void run()noexcept {
  r.r[1]=bits(y(0x48468));if(!good())return;
  const auto status=canonical_part_context::process(canonical_part_context::Entry::select24C,r,this->original,this->writes);using S=canonical_part_context::Status;
  if(status!=S::applied){issue={status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput,0x24c};return;}
  r.a=I(stored(r.r[1]))*q;if(!r.a)return;
  r.a=I(get(at(1,3)))*q;r.x0=0x60000;const bool below=r.a<I(r.x0)*q;r.x0=0x80000;if(!good()||below||r.a>=I(r.x0)*q)return;
  r.x0=get(0x54132);r.a=I(get(0x545fb))*q;if(!good()||r.a==I(r.x0)*q)return;
  if(!Base::context())return;Base::control();
 }
};
}
// Actual selected-program global-control call: real part/program resolution,
// retained-program exclusion and E04 control/graph dispatch. The caller owns
// the graph policy and actual entry SSH/LA. No successful graph is invented.
template<class Read,class Calls,class Writes=Journal>Result process(Entry entry,Registers& registers,const Read& read,Writes& writes,Calls& calls,
 const ReturnStack* stack=nullptr,std::optional<unsigned> la=std::nullopt)noexcept {
 if(entry!=Entry::selected560D8)return {Status::invalidInput};
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return {Status::invalidInput};
 for(auto v:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(v))return {Status::invalidInput};
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=registers;auto pending=writes;auto actual=calls;detail::Machine<Read,Writes,Calls> machine{read,pending,returned,actual};machine.setContext(stack,la);if(machine.good())machine.run();const auto result=machine.result();if(!result)return result;registers=returned;writes=pending;calls=actual;return result;
}
}

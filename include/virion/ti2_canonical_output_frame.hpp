#pragma once
#include "ti2_canonical_input_mixer.hpp"
#include "ti2_canonical_postmix.hpp"
#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <cstdlib>

namespace virion::ti2::canonical_output_frame {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Status=canonical_program_supervisor::Status;using Result=canonical_program_supervisor::Result;
struct Statistics {unsigned active=0,limited=0,doubled=0;};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_postmix::Machine<Read,Writes,canonical_program_supervisor::Reject> {
 using Base=canonical_postmix::Machine<Read,Writes,canonical_program_supervisor::Reject>;
 using Base::r;using Base::q;using Base::get;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::transfer;using Base::good;
 Statistics statistics;
 Machine(const Read& read,Writes& writes,Registers& registers,canonical_program_supervisor::Reject& calls)noexcept:Base{read,writes,registers,calls}{}
 static I shift(I value,unsigned count)noexcept{return dsp_lab::sign_extend((std::uint64_t(value)<<count)&0xffffffffffffffULL,56);}
 static I half(I value)noexcept{return dsp_lab::runtime::detail::floorShiftI64<1>(value);}
 Word checkedTransfer(I value,bool& limited)noexcept {
  const auto conditions=dsp_lab::runtime::classifyDsp56300Accumulator56(std::uint64_t(value)&0xffffffffffffffULL,dsp_lab::runtime::Dsp56300Scaling::none);
  if(!conditions){this->issue={Status::invalidInput,0x552af};return 0;}limited=limited||conditions->extension;return transfer(value);
 }
 bool descriptor()noexcept {
  if(r.r[5]==0x55440||r.r[5]==0x55452){Base::descriptor(r.r[5]);return good();}
  if(r.r[5]!=0x55435){this->issue={Status::unsupportedCall,r.r[5]};return false;}
  const auto status=canonical_input_mixer::process(0x55435,r,this->original,this->writes);using S=canonical_input_mixer::Status;
  if(status!=S::applied)this->issue={status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:Status::invalidInput,0x55435};return good();
 }
 void nonlinear()noexcept {
  r.a=I(y(r.r[6]))*q;
  for(unsigned sample=0;sample<64&&good();++sample){
   r.a=shift(r.a,1);r.x1=0x400000;
   if(std::abs(r.a)>I(r.x1)*q){
    r.b=I(transfer(r.a))*q;r.a=std::abs(r.a);r.a=wrap(r.a-I(r.x1)*q);r.x0=transfer(r.a);r.a=shift(r.a,1);r.a=wrap(r.a-2*I(r.x0)*r.x0);r.a=half(r.a);r.a=wrap(r.a+I(r.x1)*q);if(r.b<0)r.a=wrap(-r.a);
   }
   sy(r.r[6],transfer(r.a));step(6,stored(r.n[6]));r.a=I(y(r.r[6]))*q;
  }
 }
 void doubleInterleaved()noexcept {
  r.b=I(stored(r.n[6]))*q;step(6,stored(r.n[6]));r.b=shift(r.b,1);r.n[4]=bits(transfer(r.b));r.n[6]=bits(transfer(r.b));
  r.a=shift(I(y(r.r[4]))*q,1);r.b=I(y(r.r[6]))*q;sy(r.r[4],transfer(r.a));step(4,stored(r.n[4]));r.b=shift(r.b,1);
  for(unsigned pair=0;pair<31&&good();++pair){
   r.a=shift(I(y(r.r[4]))*q,1);sy(r.r[6],transfer(r.b));step(6,stored(r.n[6]));r.b=shift(I(y(r.r[6]))*q,1);sy(r.r[4],transfer(r.a));step(4,stored(r.n[4]));
  }
  sy(r.r[6],transfer(r.b));step(6,stored(r.n[6]));
 }
 void run()noexcept {
  r.r[1]=bits(y(0x55251));r.n[5]=bits(y(0x55252));r.n[1]=5;
  if(!good())return;if(r.n[5]>1024){this->issue={Status::invalidInput,0x552af};return;}
  const auto rows=r.n[5];
  for(unsigned row=0;row<rows&&good();++row){
   r.a=I(y(at(1,3)))*q;r.r[5]=bits(y(r.r[1]));
   if(r.a){
    if(!descriptor())return;++statistics.active;
    // Original BCLR L precedes this meter. Only actual limiting transfers
    // in its pipelined probes set L; there is no inferred complete SR.
    bool limited=false;r.b=shift(I(stored(r.n[4]))*q,2);r.a=0;r.n[4]=bits(checkedTransfer(r.b,limited));r.b=0;
    for(unsigned pair=0;pair<9&&good();++pair){
     r.x0=checkedTransfer(r.a,limited);r.a=shift(I(y(r.r[4]))*q,2);step(4,stored(r.n[4]));r.x0=checkedTransfer(r.b,limited);r.b=shift(I(y(r.r[4]))*q,2);step(4,stored(r.n[4]));
    }
    r.r[4]=r.r[6];if(limited){++statistics.limited;nonlinear();}else {++statistics.doubled;doubleInterleaved();}
   }
   step(1,stored(r.n[1]));
  }
 }
};
}
// Original P552AF descriptor output epoch in ordinary56, unscaled arithmetic.
// Canonical descriptor, source, ring geometry and addressing state are required.
// The meter retains its real pipelined lookahead reads; the slow path applies
// the original nonlinear law and the fast path doubles the interleaved words.
// No flags beyond the internal original L decision, clock or event are inferred.
template<class Read,class Writes>Result process(Registers& registers,const Read& read,Writes& writes,Statistics& statistics)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return {Status::invalidInput};
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return {Status::invalidInput};
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=registers;auto pending=writes;canonical_program_supervisor::Reject calls;detail::Machine<Read,Writes> machine{read,pending,returned,calls};machine.run();const auto result=machine.result();if(!result)return result;registers=returned;writes=pending;statistics=machine.statistics;return result;
}
} // namespace virion::ti2::canonical_output_frame

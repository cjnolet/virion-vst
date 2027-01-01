#pragma once
#include "ti2_canonical_input_mixer.hpp"
#include "ti2_canonical_postmix.hpp"

namespace virion::ti2::canonical_input_frame {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Status=canonical_program_supervisor::Status;using Result=canonical_program_supervisor::Result;
namespace detail {
struct Descriptors {
 template<class Read,class Writes>Status operator()(unsigned entry,Registers& r,const Read& read,Writes& writes)const noexcept {
  if(entry!=0x55435)return Status::unsupportedCall;
  const auto status=canonical_input_mixer::process(entry,r,read,writes);using S=canonical_input_mixer::Status;
  return status==S::applied?Status::applied:status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;
 }
};
template<class Read,class Writes>struct Machine:canonical_postmix::Machine<Read,Writes,Descriptors> {
 using Base=canonical_postmix::Machine<Read,Writes,Descriptors>;using Base::r;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::bits;using Base::stored;using Base::good;
 Machine(const Read& read,Writes& writes,Registers& registers,Descriptors& descriptors)noexcept:Base{read,writes,registers,descriptors}{}
 void run()noexcept {
  r.a=I(y(0x48293))*q;if(r.a||!good())return;r.a=I(get(0x48299))*q;if(!r.a||!good())return;
  put(0xb52,stored(r.r[1]));sy(0xe,stored(r.m[6]));
  for(unsigned channel=0;channel<2&&good();++channel){
   r.r[1]=channel?0x51ec9:0x51ec4;r.r[0]=channel?0x4c240:0x4c200;r.r[2]=0x48299;r.r[3]=channel?0x4829d:0x4829c;r.n[5]=3;
   if(!this->call(0x505dc))return;
  }
  r.m[6]=bits(y(0xe));r.n[6]=2;
 }
};
}
// Original P5213E: two actual input-buffer mixer visits with retained gain
// histories, descriptor/resource words and caller addressing. This is not a
// replacement signal or silent substitute for absent external-input state.
// The complete call, including both buffers and returned registers, is atomic.
template<class Read,class Writes>Result process(Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return {Status::invalidInput};
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return {Status::invalidInput};
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=registers;auto pending=writes;detail::Descriptors descriptors;detail::Machine<Read,Writes> machine{read,pending,returned,descriptors};machine.run();const auto result=machine.result();if(!result)return result;registers=returned;writes=pending;return result;
}
} // namespace virion::ti2::canonical_input_frame

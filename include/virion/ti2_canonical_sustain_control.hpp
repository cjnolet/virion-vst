#pragma once
#include "ti2_canonical_program_lifecycle.hpp"
#include "ti2_canonical_remaining_controls.hpp"
namespace virion::ti2::canonical_sustain_control {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_program_lifecycle::Status;using Result=canonical_program_lifecycle::Result;using ReturnStack=canonical_program_lifecycle::ReturnStack;using RejectCalls=canonical_program_lifecycle::RejectCalls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x535a3||entry==0x535aa||entry==0x5179c||entry==0x5359a||entry==0x535af||entry==0x517a6||entry==0x53629;}
namespace detail {
template<class Read,class Writes>struct Visit:canonical_release::Machine<Read,Writes>{
 using Base=canonical_release::Machine<Read,Writes>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::get;using Base::x;using Base::put;using Base::at;using Base::bits;using Base::word;
 Visit(const Read& read,Writes& writes,Registers& r)noexcept:Base{read,writes,r}{}
 bool good()const noexcept{return status==canonical_release::Status::applied;}
 bool remaining(unsigned entry)noexcept {if(!good())return false;const auto result=canonical_remaining_controls::process(entry,r,original,writes);switch(result){case canonical_clock::Status::applied:return true;case canonical_clock::Status::missingWord:status=canonical_release::Status::missingWord;break;case canonical_clock::Status::capacity:status=canonical_release::Status::capacity;break;case canonical_clock::Status::invalidAddress:status=canonical_release::Status::invalidAddress;break;default:status=canonical_release::Status::invalidInput;break;}return false;}
 bool dispatch()noexcept {r.b=I(x(at(1,0x95)))*q;if(!r.b)return remaining(0x535af);return arp();}
 bool arp()noexcept {r.b=I(x(at(1,0x95)))*q;if(r.b==0x51607*q)return remaining(0x535af);const auto key=canonical_bus::key(Space::y,at(4,0x95));if(!key){status=canonical_release::Status::invalidAddress;return false;}if(good()&&!writes.stage(*key,wave_cache::transfer(r.a)))status=canonical_release::Status::capacity;r.n[1]=0xa1;return r.a?good():remaining(0x517a6);}
 bool run(unsigned entry)noexcept {
  switch(entry){
  case 0x535af:case 0x517a6:return remaining(entry);
  case 0x535aa:return dispatch();case 0x5179c:return arp();
  case 0x5359a:{r.a=dsp_lab::sign_extend(std::uint64_t(r.a)&(0xff000000ffffffULL|(0x40000ULL<<24)),56);r.b=I(get(Space::y,0x48467))*q;if(r.b){r.b=0x5359e*q;return good();}put(at(1,0x119),wave_cache::transfer(r.a));r.y0=wave_cache::transfer(r.a);return r.a?good():dispatch();}
  case 0x535a3:r.b=I(get(Space::y,0x481a6))*q;if(r.b){r.b=0x535a5*q;return good();}r.b=I(x(at(1,0x119)))*q;put(0x482c6,word(r.r[1]));return r.b?dispatch():good();
  default:status=canonical_release::Status::invalidInput;return false;}
 }
};
}
// Full-State sustain/hold-enable transitions. Panic53629 additionally delegates
// the real lifecycle and requires actual receiver-entry SSH only when a higher
// Single snapshot is reached. No missing work, flags or timing are synthesized.
// Fixed storage and atomic register/journal publication; caller owns backing RAM.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualReceiverStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept {
 if(!supports(entry)||(actualReceiverStack&&!actualReceiverStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return {Status::invalidInput,entry};if(entry==0x53629)return canonical_program_lifecycle::process(canonical_program_lifecycle::Entry::panic53629,registers,read,writes,calls,actualReceiverStack,actualLoopAddress);auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next};
 for(unsigned i=0;i<8;++i)if(next.r[i]>0xffffffu||next.m[i]>0xffffffu||next.n[i]>0xffffffu)return {Status::invalidInput,entry};if(!wave_cache::word(next.x0)||!wave_cache::word(next.x1)||!wave_cache::word(next.y0)||!wave_cache::word(next.y1)||next.a<-(I(1)<<55)||next.a>=(I(1)<<55)||next.b<-(I(1)<<55)||next.b>=(I(1)<<55))return {Status::invalidInput,entry};if(!visit.run(entry))return {canonical_program_lifecycle::detail::convert(visit.status),0};registers=next;writes=pending;return {};
}
namespace adapter {
template<class Calls=RejectCalls>struct Bank {
 Calls actualCalls{};const ReturnStack* actualReceiverStack=nullptr;
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& registers,const Read& read,Writes& writes)const noexcept{return canonical_sustain_control::supports(entry)&&bool(canonical_sustain_control::process(entry,registers,read,writes,actualCalls,actualReceiverStack));}
};
}
template<class Calls=RejectCalls>using ReceiverCalls=adapter::Bank<Calls>;
}

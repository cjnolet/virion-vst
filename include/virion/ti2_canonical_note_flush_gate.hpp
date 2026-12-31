#pragma once
#include "ti2_canonical_note_flush_state.hpp"
namespace virion::ti2::canonical_note_flush_gate {
using namespace canonical_note_flush_state;
namespace detail {
template<class Read,class Writes>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;using Base::r;using Base::q;using Base::x;using Base::get;using Base::store;using Base::at;using Base::transfer;using Base::status;
 bool flushNeeded=false;
 Visit(const Read&read,Writes&w,Registers&r):Base{read,w,r}{}
 bool good()const noexcept{return status==canonical_release::Status::applied;}
 bool run(unsigned entry)noexcept{
  if(entry==0x51a8b){r.a=I(x(at(1,0xb1)))*q;r.y1=0x40000;}
  const I difference=r.a-I(r.y1)*q;r.a=dsp_lab::sign_extend(std::uint64_t(difference)&0xffffffffffffffULL,56);if(difference<0||!good())return good();
  r.x0=transfer(r.a);r.a=I(get(Space::y,at(4,0xb1)))*q;r.b=I(x(0xb54))*q;if(r.a<=0)r.a=I(r.x0)*q;
  r.x1=x(0x46eaf);r.b+=I(r.x1)*q;store(Space::y,at(4,0xb1),transfer(r.a));if(!r.b||!good())return good();
  r.b=I(r.x1)*q;r.x0=1;r.a-=I(r.x0)*q;const bool wasNonzero=r.b!=0;r.b=I(x(0xb57))*q;if(wasNonzero)r.a=0;if(r.b)r.a=0;
  store(Space::y,at(4,0xb1),transfer(r.a));flushNeeded=r.a==0;return good();
 }
};
}
// Actual51A8B admission and tail into51AA9. Entry SSH and previous LA are the
// caller's executing context; the tail branch adds no return frame of its own.
// All scratch/history and actual CB4 work come from Read/pending RAM/Calls.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers&r,const Read&read,Writes&w,const Calls&calls={},const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualPreviousLoopAddress=std::nullopt)noexcept{
 if(entry!=0x51a8b&&entry!=0x51a8e)return Status::invalidInput;
 if((actualEntryStack&&!actualEntryStack->valid())||(actualPreviousLoopAddress&&*actualPreviousLoopAddress>0xffffffu))return Status::invalidInput;
 auto next=r;auto pending=w;detail::Visit<Read,Writes>v{read,pending,next};if(!v.valid()||!v.run(entry))return canonical_note_flush_state::detail::convert(v.status);
 if(v.flushNeeded){const auto s=canonical_note_flush_state::process(next,read,pending,calls,actualEntryStack,actualPreviousLoopAddress);if(s!=Status::applied)return s;}
 r=next;w=pending;return Status::applied;
}
// Backward-compatible entry51A8B. Explicit51A8E resumes after the actual A load
// and Y1 assignment; its incoming A/Y1 are the actual executing register words.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(Registers&r,const Read&read,Writes&w,const Calls&calls={},const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualPreviousLoopAddress=std::nullopt)noexcept{return process(0x51a8b,r,read,w,calls,actualEntryStack,actualPreviousLoopAddress);}
} // namespace virion::ti2::canonical_note_flush_gate

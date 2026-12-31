#pragma once
#include "ti2_canonical_voice_noise.hpp"

namespace virion::ti2::canonical_voice_chain {
using Word=canonical_filter::Word;using I=canonical_filter::I;using Space=canonical_filter::Space;
using Registers=canonical_filter::Registers;using Journal=canonical_filter::Journal;using Status=canonical_filter::Status;
enum class Entry:unsigned {preparedSource=0x56430,firstPass=0x5643a,additionalPass=0x56465};
struct Result {
 unsigned nextEntry=0;
 bool filtersExecuted=false;
};
namespace detail {
template<class Read,class Advance,class WriteJournal=Journal>struct Chain:canonical_filter::detail::NoiseVisit<Read,Advance,WriteJournal> {
 using Base=canonical_filter::detail::NoiseVisit<Read,Advance,WriteJournal>;
 using Base::q;using Base::status;using Base::get;using Base::getAt;using Base::word;
 Chain(const Read& read,const Advance& advance,WriteJournal& writes,Registers& registers)noexcept:Base{read,advance,writes,registers}{}
 static constexpr I unit=I{1}<<24;
 void part(bool expanded)noexcept {
  q.r[0]=program_context::bits(get(expanded?Space::y:Space::x,2));
  q.r[1]=program_context::bits(get(Space::x,0));q.r[4]=program_context::bits(get(Space::y,0));
 }
 bool execute(Entry entry,Result& result)noexcept {
  if(entry==Entry::preparedSource){
   part(true);if(status!=Status::applied||!this->excitation())return false;
   q.r[1]=program_context::bits(get(Space::x,0));q.r[4]=program_context::bits(get(Space::y,0));
   if(status!=Status::applied||!this->noise())return false;
   if(!this->schedule(0x530e1))return false;
  }
  part(true);if(status!=Status::applied||!this->drive())return false;
  q.a=I(getAt(Space::x,1,0x93))*unit;if(status!=Status::applied)return false;
  if(q.a){
   // Actual 51422/51430: copy the executing Y vector to X in pairs,
   // including the original prefetches, AGU updates and accumulator outputs.
   const auto pairs=this->count(0x4856e);if(!pairs)return false;
   if(pairs<2){status=Status::invalidCount;return false;}
   q.a=I(pairs-1)*unit;q.r[2]=q.r[6];q.x0=word(q.a);
   q.a=I(this->post(Space::y,6,1))*unit;q.b=I(this->post(Space::y,6,1))*unit;
   for(unsigned i=1;i<pairs;++i){
    const auto a=word(q.a);q.a=I(this->post(Space::y,6,1))*unit;
    if(!this->put(Space::x,q.r[2],a)||!this->move(2,1))return false;
    const auto b=word(q.b);q.b=I(this->post(Space::y,6,1))*unit;
    if(!this->put(Space::x,q.r[2],b)||!this->move(2,1))return false;
   }
   if(!this->output(Space::x,2,q.a,1)||!this->output(Space::x,2,q.b,1))return false;
  }else{
   part(false);if(status!=Status::applied||!this->firstFilter())return false;
   part(true);if(status!=Status::applied||!this->dispatch())return false;
   part(false);if(status!=Status::applied||!this->secondFilter())return false;
   result.filtersExecuted=true;
  }
  part(false);q.r[2]=program_context::bits(get(Space::y,2));if(status!=Status::applied||!this->vector())return false;
  if(entry!=Entry::additionalPass){
   q.a=I(q.r[6])*unit;if(q.a<I(0xc00)*unit){status=Status::invalidAddress;return false;}
   q.a=I(get(Space::y,0x48570))*unit;result.nextEntry=q.a?0x5645c:0x56482;
  }else{
   q.a=I(get(Space::x,6))*unit-unit;result.nextEntry=q.a>0?0x5645d:0x56482;
  }
  return status==Status::applied;
 }
};
} // namespace detail
// Actual56430/5643A..5645B or56465..56481, including51422/51430 routing.
// preparedSource also executes excitation, noise mixing and530E1 setup.
// Input is the executing oscillator vector and canonical context; no normalized float bus, invented gain or
// copied filter snapshot is accepted. All stage stores forward immediately
// inside this one transaction. The returned nextEntry is an actual original
// continuation; oscillator/control preparation, later passes and graph return
// remain the executing caller's responsibility. Flags/stack are not outputs.
template<class Read,class Advance,class WriteJournal>Status process(Entry entry,Registers& registers,const Read& read,
        WriteJournal& writes,Result& result,const Advance& advance)noexcept {
 if(entry!=Entry::preparedSource&&entry!=Entry::firstPass&&entry!=Entry::additionalPass)return Status::unsupportedEntry;
 auto pending=writes;auto next=registers;Result returned;
 detail::Chain<Read,Advance,WriteJournal> chain{read,advance,pending,next};
 if(!chain.valid()||!chain.execute(entry,returned))return chain.status;
 registers=next;writes=pending;result=returned;return Status::applied;
}
} // namespace virion::ti2::canonical_voice_chain

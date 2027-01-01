#pragma once
#include <virion/ti2_canonical_receiver_services.hpp>
#include <dsp_lab/runtime_accumulator_flags.hpp>
namespace virion::ti2::canonical_control_service {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=program_context::Journal;using Status=canonical_note_flush_state::Status;
enum class Entry:unsigned {snapshotBFB=0xbfb,replayC0E=0xc0e,ordinaryC1C=0xc1c,global51A80=0x51a80};
struct Result {unsigned callbacks=0;};
namespace detail {
template<class Read,class Writes>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;
 using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::get;using Base::put;using Base::store;using Base::at;using Base::step;using Base::bits;using Base::word;using Base::transfer;
 const ReturnStack* entryStack;std::optional<unsigned> previousLoopAddress;Status issue=Status::applied;Result result;
 Visit(const Read& read,Writes& output,Registers& state,const ReturnStack* stack,std::optional<unsigned> la):Base{read,output,state},entryStack(stack),previousLoopAddress(la){}
 bool good()const noexcept{return status==canonical_release::Status::applied&&issue==Status::applied;}
 bool callback()noexcept {
  if(!good())return false;ReturnStack reached;const ReturnStack* supplied=nullptr;
  if(entryStack&&previousLoopAddress){
   if(entryStack->size>60){issue=Status::invalidInput;return false;}
   reached.size=entryStack->size+3;reached.top[0]=0xc44;reached.top[1]=0xc1e;reached.top[2]=*previousLoopAddress;
   for(unsigned i=0;i<entryStack->size;++i)reached.top[i+3]=entryStack->top[i];supplied=&reached;
  }
  issue=canonical_receiver_services::receiveFromEntry(r,original,writes,supplied,0xc4c);
  if(issue==Status::applied)++result.callbacks;return good();
 }
 bool run(Entry entry)noexcept {
  if(entry==Entry::snapshotBFB){
   r.b=I(get(Space::y,0x481a4))*q;if(!good()||!r.b)return good();
   if(entryStack&&entryStack->size>61){issue=Status::invalidInput;return false;}
   r.r[1]=0x49951;r.r[2]=0x499c1;r.r[4]=at(1,1);r.r[5]=at(2,1);r.n[1]=r.n[2]=r.n[4]=r.n[5]=2;
   for(unsigned i=0;i<56&&good();++i){r.x0=x(r.r[1]);step(1,word(r.n[1]));r.y0=get(Space::y,r.r[4]);step(4,word(r.n[4]));put(r.r[2],r.x0);step(2,word(r.n[2]));store(Space::y,r.r[5],r.y0);step(5,word(r.n[5]));}
   return good();
  }
  if(entry==Entry::replayC0E){
   r.a=I(get(Space::y,0x48295))*q;if(!good()||r.a>I(126)*q)return good();
   r.a=I(get(Space::y,0x481a4))*q;r.r[5]=0x499c1;if(!good()||!r.a)return good();
   r.x0=x(0);store(Space::y,0x481a3,r.x0);r.n[5]=2;
  }
  if(entry==Entry::global51A80){r.b=0;r.r[5]=0x49951;r.n[5]=2;store(Space::y,0x481a4,0);store(Space::y,0x481a8,0);store(Space::y,0x481a3,0);}
  // DO saves two actual hardware-stack entries even if every record is idle.
  if(entryStack&&entryStack->size>61){issue=Status::invalidInput;return false;}
  for(unsigned i=0;i<16&&good();++i){
   r.a=I(x(r.r[5]))*q;step(5,word(r.n[5]));r.x0=x(r.r[5]);step(5,1);
   if(r.a){
    r.b=I(get(Space::y,0x481a3))*q;r.r[1]=bits(r.x0);
    if(!r.b||r.b==I(r.x0)*q){
     if(!Base::part(canonical_part_context::Entry::part1D6))return false;
     r.b=I(x(at(1,0xb1)))*q;
     if(r.b<I(0x40000)*q){
      r.r[2]=bits(x(r.r[5]));step(5,1);r.y0=x(r.r[5]);step(5,1);r.x0=x(r.r[5]);step(5,1);r.a=I(x(r.r[5]))*q;step(5,-word(r.n[5]));
      r.y1=get(Space::y,0x4856b);if(!good())return false;
      const auto shifted=dsp_lab::runtime::shiftLeftDsp56300AccumulatorVariable56(std::uint64_t(r.a)&0xffffffffffffffULL,bits(r.y1));
      if(!shifted){issue=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(shifted->accumulator,56);
      const bool descending=shifted->negative!=shifted->overflow;
      r.a=canonical_clock::detail::wrap(r.a+I(r.y0)*q);r.y1=0;r.b=I(0x10000)*q;
      if(descending?r.a<I(r.x0)*q:r.a>I(r.x0)*q)r.a=I(r.x0)*q;
      const bool complete=r.a==I(r.x0)*q;put(r.r[5],transfer(r.a));step(5,-word(r.n[5]));r.y0=transfer(r.a);
      if(complete)r.b=I(r.y1)*q;step(5,-word(r.n[5]));put(r.r[5],transfer(r.b));step(5,1);store(Space::y,0x481a2,word(r.r[5]));
      if(!callback())return false;r.r[5]=bits(get(Space::y,0x481a2));r.n[5]=2;store(Space::y,0x481a4,word(r.r[5]));step(5,word(r.n[5]));
     }
    }
   }
   step(5,word(r.n[5]));step(5,word(r.n[5]));
  }
  return good();
 }
};
}
// Native P51A80/P0C1C smoothing and PBFB/PC0E snapshot/replay CPU bodies.
// Actual descriptor callbacks run natively; this module advances no clock.
// The caller supplies the incoming SSH/LA context when a receiver needs it.
// Pending RAM aliases are forwarded; all outputs roll back on any rejection.
template<class Read,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes,Result& result,
 const ReturnStack* stack=nullptr,std::optional<unsigned> previousLoopAddress=std::nullopt)noexcept {
 if((entry!=Entry::ordinaryC1C&&entry!=Entry::global51A80&&entry!=Entry::snapshotBFB&&entry!=Entry::replayC0E)||(stack&&!stack->valid())||(previousLoopAddress&&*previousLoopAddress>0xffffffu))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next,stack,previousLoopAddress};
 if(!visit.valid()||!visit.run(entry))return visit.issue==Status::applied?canonical_note_flush_state::detail::convert(visit.status):visit.issue;
 registers=next;writes=pending;result=visit.result;return Status::applied;
}
}

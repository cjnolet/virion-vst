#pragma once
#include <virion/ti2_canonical_retirement.hpp>
namespace virion::ti2::canonical_pending_release {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;
using Space=wave_cache::Space;using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,budgetExceeded};
enum class Entry:unsigned {service53632=0x53632,queue53045=0x53045,work5650F=0x5650f};
struct Result {unsigned releases=0,workDecrements=0;};
namespace detail {
template<class Read,class Writes>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;
 using Base::r;using Base::q;using Base::status;using Base::x;using Base::get;using Base::put;using Base::store;using Base::at;using Base::step;using Base::bits;using Base::word;using Base::transfer;
 Result result;Status issue=Status::applied;unsigned remaining;
 Visit(const Read& read,Writes& writes,Registers& state,unsigned maximum):Base{read,writes,state},remaining(maximum){}
 bool good()const noexcept{return status==canonical_release::Status::applied&&issue==Status::applied;}
 Status outcome()const noexcept {
  using S=canonical_release::Status;return status==S::applied?issue:status==S::missingWord?Status::missingWord:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::capacity?Status::capacity:Status::invalidInput;
 }
 void queue()noexcept {
  r.r[2]=0x49a62;r.n[2]=5;r.b=I(0x7f0000)*q;
  for(unsigned i=0;i<16&&good();++i){r.x0=x(r.r[2]);if(r.b>I(r.x0)*q){r.b=I(r.x0)*q;r.r[4]=r.r[2];}step(2,word(r.n[2]));}
  r.a=I(x(0x49a61))*q-q;r.r[5]=bits(x(at(0,0x2b)));put(0x49a61,transfer(r.a));put(r.r[4],transfer(r.a));step(4,1);put(r.r[4],word(r.r[1]));step(4,1);
  r.x0=x(at(0,0x1a));put(r.r[4],r.x0);step(4,1);r.x0=get(Space::y,at(0,0x20));put(r.r[4],r.x0);step(4,1);r.x0=x(at(5,5));put(r.r[4],r.x0);step(4,1);
  if(good())Base::part(canonical_part_context::Entry::part1D6);
 }
 void work()noexcept {
  r.r[5]=bits(x(at(0,0x2b)));store(Space::y,0x34,word(r.r[1]));if(!good()||!Base::part(canonical_part_context::Entry::select24C))return;
  r.r[5]=bits(x(at(5,0x33)));r.x1=0x20000;r.a=I(get(Space::y,at(5,7)))*q;if(!good()||r.a<=I(r.x1)*q)return;
  r.a=I(x(at(1,4)))*q-q;store(Space::y,at(5,7),r.x1);put(at(1,4),transfer(r.a));r.r[1]=bits(get(Space::y,0x34));if(good())++result.workDecrements;
 }
 void service()noexcept {
  for(;;){
   r.r[0]=0x50;r.n[0]=0x32;r.y1=-0x10000;r.y0=-0x20000;r.a=I(x(0x49236))*q;if(!good())return;
   const unsigned count=bits(transfer(r.a));if(count>55){issue=Status::invalidInput;return;}
   bool released=false;
   for(unsigned i=0;i<count&&good();++i){
    r.a=I(get(Space::y,at(0,0x2c)))*q;
    if(r.a==I(r.y1)*q){
     if(!remaining){issue=Status::budgetExceeded;return;}--remaining;
     store(Space::y,at(0,0x2c),r.y0);r.r[1]=bits(x(at(0,0x2c)));
     if(!good()||!Base::part(canonical_part_context::Entry::part1D6))return;queue();if(!good())return;work();if(!good())return;++result.releases;released=true;break;
    }
    step(0,word(r.n[0]));
   }
   if(!good())return;if(!released)break;
  }
  r.r[0]=bits(x(0x4923c));r.b=0;r.a=I(word(r.r[0]))*q;r.x0=-0x10000;if(!good()||!r.a)return;
  r.a=I(get(Space::y,at(0,0x2c)))*q;const bool past=r.a<I(r.x0)*q;put(0x4923c,0);if(!good()||past)return;
  r.a=I(x(at(0,0x30)))*q;store(Space::y,at(0,0x2c),r.x0);r.r[2]=bits(transfer(r.a));if(r.a)store(Space::y,at(2,0x2c),r.x0);
 }
 void run(Entry entry)noexcept {switch(entry){case Entry::service53632:service();break;case Entry::queue53045:queue();break;case Entry::work5650F:work();break;}}
};
}
// Actual physical pending-release phase and both fixed nested owners. Zero
// high-water skips in ordinary SC-clear mode; the physical pool has 55 slots.
// The caller supplies actual part/expanded/work bindings and queue state.
// No release, work address, program count or missing word is synthesized.
template<class Read,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read&read,Writes&writes,Result&result,unsigned maximumReleases=55)noexcept {
 if(entry!=Entry::service53632&&entry!=Entry::queue53045&&entry!=Entry::work5650F)return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Visit<Read,Writes> visit{read,pending,next,maximumReleases};if(!visit.valid())return visit.outcome();visit.run(entry);const auto status=visit.outcome();if(status!=Status::applied)return status;registers=next;writes=pending;result=visit.result;return status;
}
}

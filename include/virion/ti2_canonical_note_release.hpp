#pragma once
#include <virion/ti2_canonical_key_scale.hpp>
#include <virion/ti2_canonical_character_control.hpp>
namespace virion::ti2::canonical_note_release {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,budgetExceeded};
enum class Entry:unsigned {physical5356B=0x5356b,queued53569=0x53569,queued53DF1=0x53df1,enqueue53D44=0x53d44};
struct Result {unsigned releases=0,transients=0;bool queued=false,physical=false;};
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;Status issue=Status::applied;Result result{};unsigned budget;
 static constexpr I q=0x1000000;
 static Word transfer(I value)noexcept{return wave_cache::transfer(value);}static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}static Word word(I value)noexcept{return canonical_clock::detail::raw(value);}static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}
 bool good()const noexcept{return issue==Status::applied&&io.status==canonical_clock::Status::applied;}
 Status outcome()const noexcept{using S=canonical_clock::Status;return io.status==S::applied?issue:io.status==S::missingWord?Status::missingWord:io.status==S::invalidAddress?Status::invalidAddress:io.status==S::capacity?Status::capacity:Status::invalidInput;}
 Word x(unsigned at)noexcept{return io.get(Space::x,at);}Word y(unsigned at)noexcept{return io.get(Space::y,at);}void put(unsigned at,Word value)noexcept{io.put(Space::x,at,value);}void sy(unsigned at,Word value)noexcept{io.put(Space::y,at,value);}
 unsigned at(unsigned index,int delta=0)noexcept{if(!good())return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],delta,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!next){issue=Status::unsupportedAddressing;return 0;}return *next;}
 void step(unsigned index,int delta)noexcept{r.r[index]=at(index,delta);}Word px(unsigned offset)noexcept{return x(at(1,int(offset)));}
 bool part(canonical_part_context::Entry entry)noexcept {const auto status=canonical_part_context::process(entry,r,io.original,io.writes);using S=canonical_part_context::Status;if(status!=S::applied)issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return good();}
 bool enqueue()noexcept {
  r.r[0]=bits(x(0x53c55));r.n[0]=32;put(0x547d8,r.y1);put(0x547d9,r.y0);r.x0=0x123457;sy(r.r[0],r.x0);step(0,int(r.n[0]));sy(r.r[0],r.y1);step(0,int(r.n[0]));sy(r.r[0],r.y0);step(0,int(r.n[0]));
  if(!good())return false;const auto status=canonical_frame_service::process(0x53dab,r,io.original,io.writes);if(status!=canonical_clock::Status::applied){using S=canonical_clock::Status;issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return false;}result.queued=true;return good();
 }
 bool physical()noexcept {
  r.a=I(x(0x485a4))*q;if(!good())return false;
  if(r.a){const auto status=canonical_key_scale::process(canonical_key_scale::Entry::off532AF,r,io.original,io.writes,budget);using S=canonical_key_scale::Status;if(status!=S::applied){issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::invalidAddress?Status::invalidAddress:status==S::budgetExceeded?Status::budgetExceeded:Status::invalidInput;return false;}}
  r.b=0;r.x0=word(r.r[1]);r.a=I(px(0x117))*q;r.x1=-0x10000;if(!r.a)r.b=I(r.x1)*q;r.r[0]=0x50;r.n[0]=0x32;r.x1=transfer(r.b);r.a=I(x(0x49236))*q;if(!good())return false;
  const unsigned count=bits(transfer(r.a));if(count>55){issue=Status::invalidInput;return false;}result.physical=true;
  for(unsigned i=0;i<count&&good();++i){
   r.a=I(x(at(0,0x2c)))*q;
   if(r.a==I(r.x0)*q){r.a=I(x(at(0,0x2e)))*q;
    if(r.a==I(r.y1)*q){r.b=I(y(at(0,0x2c)))*q;
     if(r.b>I(r.x1)*q&&r.b!=I(0x50000)*q){
      if(r.b==I(0x30000)*q){r.y0=0x20000;sy(at(0,0x2c),r.y0);++result.transients;}
      else {sy(at(0,0x2c),r.x1);r.a=I(x(0x4923b))*q;if(r.a)sy(at(0,0x2f),transfer(r.a));++result.releases;}
     }
    }
   }step(0,int(r.n[0]));
  }
  r.x0=0;put(0x4923b,r.x0);return good();
 }
 bool queued()noexcept {
  if(!part(canonical_part_context::Entry::select24C))return false;r.r[5]=0x53df5;
  r.a=I(x(0x53c60))*q;
  if(!r.a&&good()){
   r.a=I(x(0x53c5c))*q;r.x1=x(0x54132);const bool append=r.a==I(r.x1)*q;r.a=I(x(0x53c5d))*q;
   if(append&&!enqueue())return false;
   // The real BSEQ53D44 returns A from53DAB, not the saved selector.
   // This comparison must consume that returned A in the append branch.
   if(r.a==I(r.x1)*q)return good();
  }
  if(!good()||!part(canonical_part_context::Entry::part257))return false;return physical();
 }
 bool run(Entry entry)noexcept{switch(entry){case Entry::physical5356B:return physical();case Entry::queued53569:case Entry::queued53DF1:return queued();case Entry::enqueue53D44:return enqueue();}issue=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes,Result&result,unsigned maximumKeyScaleVisits=4096)noexcept {
 auto next=registers;auto pending=writes;if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)return Status::invalidInput;detail::Machine<Read,Writes> machine{next,{read,pending},Status::applied,{},maximumKeyScaleVisits};if(!machine.run(entry))return machine.outcome();registers=next;writes=pending;result=machine.result;return Status::applied;
}
}

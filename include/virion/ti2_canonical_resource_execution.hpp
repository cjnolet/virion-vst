#pragma once
#include "ti2_canonical_resource_dma.hpp"
#include <type_traits>

namespace virion::ti2::canonical_resource_execution {
using namespace canonical_release;
using Channel=canonical_resource_dma::Channel0;using Clock=canonical_resource_dma::Clock;
enum class Result {applied,invalidInput,memory,capacity,address,clock,peripheral,budget};
// Explicit serialized DSP56362 resource-peripheral execution context. This is
// the native annotation owner for these fixed algorithms, not a DSP opcode
// interpreter. Other peripheral sources require their own composing owner.
struct Execution {
 Clock clock;Channel channel;std::uint64_t instructions=0;
 unsigned mask=3;bool prepared=false,preventInterrupt=false;
 bool validEpoch()const noexcept {
  const auto now=clock.now();
  if(!prepared||!channel.valid()||mask>3||!now||*now>instructions)return false;
  if(!channel.active)return clock.size()==0;
  const auto event=clock.next();
  return clock.size()==1&&event&&event->token==0x18&&event->at==channel.completionAt;
 }
 bool prepareActualDisabled(std::uint64_t actualInstructions,unsigned actualMask,Word dcr,Word dsr,Word ddr,Word dco,bool actualPending,bool actualPrevent)noexcept {
  if(actualMask>3)return false;Execution next;
  if(!next.clock.reset(actualInstructions)||!next.channel.prepareActualDisabled(dcr,dsr,ddr,dco,actualPending))return false;
  next.instructions=actualInstructions;next.mask=actualMask;next.preventInterrupt=actualPrevent;next.prepared=true;*this=next;return true;
 }
};
namespace detail {
struct LegacyPrelude {};
// Merely exposing sharedPrelude() does not authenticate a Session. Reject an
// unknown protocol without instantiating its nonexistent operations or running
// the legacy DMA profile in its place.
template<class Prelude,class Machine,class=void>struct PreludeProtocol:std::false_type{};
template<class Prelude,class Machine>struct PreludeProtocol<Prelude,Machine,std::void_t<
 decltype(std::declval<Prelude&>().before(std::declval<Machine&>())),
 decltype(std::declval<Prelude&>().armed(std::declval<Machine&>()))>>:std::true_type{};
template<class Read,class Writes,class Prelude=LegacyPrelude>class Machine:public canonical_release::Machine<Read,Writes> {
public:
 using Base=canonical_release::Machine<Read,Writes>;using Base::r;using Base::status;using Base::original;using Base::writes;using Base::q;using Base::word;using Base::bits;using Base::low;using Base::x;using Base::get;using Base::put;using Base::at;using Base::step;using Base::take;using Base::give;
 Execution& execution;std::uint64_t remaining;Result error=Result::applied;bool inInterrupt=false;Prelude* sharedPrelude=nullptr;
 Machine(const Read& read,Writes& output,Registers& registers,Execution& actual,std::uint64_t budget)noexcept:Base{read,output,registers},execution(actual),remaining(budget){}
 bool good()const noexcept{return status==Status::applied&&error==Result::applied;}
 void retire()noexcept{if(!good())return;if(!remaining){error=Result::budget;return;}if(execution.instructions==std::uint64_t(-1)){error=Result::clock;return;}--remaining;++execution.instructions;}
 bool peripheral()noexcept {
  if(!good())return false;
  const auto visitor=[&](const auto& event,auto&)noexcept{return canonical_resource_dma::complete(event,execution.channel,writes)==canonical_resource_dma::TransferStatus::applied;};
  if(!execution.clock.advanceTo(execution.instructions,1,visitor)){error=Result::clock;return false;}return true;
 }
 void before()noexcept {
  if(!good()||inInterrupt)return;
  if constexpr(!std::is_same_v<Prelude,LegacyPrelude>){
   if constexpr(!PreludeProtocol<Prelude,Machine>::value){error=Result::clock;return;}
   else {if(sharedPrelude){sharedPrelude->before(*this);return;}error=Result::invalidInput;return;}
  }
  if(execution.preventInterrupt){execution.preventInterrupt=false;return;}
  // A completion found by peripheral execution is queued for the next CPU
  // boundary; it does not preempt the instruction whose prelude found it.
  if(execution.channel.interruptPending&&execution.mask<3){interrupt();execution.preventInterrupt=false;return;}
  peripheral();
 }
 template<class F>void op(F&& action)noexcept{before();if(!good())return;action();retire();}
 void nop()noexcept{op([]()noexcept{});}
 void arm()noexcept {
  if(!good())return;
  if constexpr(!std::is_same_v<Prelude,LegacyPrelude>&&!PreludeProtocol<Prelude,Machine>::value){error=Result::clock;return;}
  // DCR is written before that instruction retires. Within the IRQ, the
  // previous completion has already been consumed; align the now-empty clock
  // explicitly to this real instruction boundary before arming its next DMA.
  if(execution.clock.now()!=execution.instructions&&!peripheral())return;
  using T=canonical_resource_dma::TransferStatus;
  switch(canonical_resource_dma::arm(execution.channel,execution.clock,original,writes)){
  case T::applied:if constexpr(PreludeProtocol<Prelude,Machine>::value){if(sharedPrelude)sharedPrelude->armed(*this);}break;case T::capacity:error=Result::capacity;break;case T::missingWord:error=Result::memory;break;case T::invalidAddress:error=Result::address;break;case T::clock:error=Result::clock;break;default:error=Result::peripheral;break;
  }
 }
 void interrupt()noexcept {
  inInterrupt=true;execution.channel.interruptPending=false;
  // Actual one-word vector18 JSR precedes the first P0DB5 instruction.
  retire();
  op([&]{put(0x5392c,word(r.r[6]));});op([&]{put(0x5392d,word(r.m[6]));});op([&]{r.r[6]=bits(x(0x53b0c));});op([&]{r.m[6]=bits(get(Space::y,0x4c));});
  op([&]{put(0x5392e,Word(dsp_lab::sign_extend((std::uint64_t(r.a)>>48)&0xffu,8)));});op([&]{put(0x5392f,word(unsigned(std::uint64_t(r.a)>>24)));});op([&]{put(0x53930,low(r.a));});
  while(good()){
   op([&]{r.a=I(word(r.r[6]))*q;});op([&]{put(0x53b0b,word(r.r[6]));});bool empty=false;op([&]{empty=r.a==0;r.a=I(take(6))*q;});nop();if(empty)break;
   op([&]{r.a-=3*q;});bool shortBlock=false;op([&]{shortBlock=r.a<0;const auto link=take(6);r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(link),56);});nop();
   if(shortBlock){op([&]{r.r[6]=bits(low(r.a));});nop();continue;}
   op([&]{put(0xffffef,0x4d);});op([&]{put(0xffffee,word(r.r[6]));});op([&]{put(0xffffed,wave_cache::transfer(r.a));});op([&]{put(0xffffec,word(0xd802c1));arm();});op([&]{put(0x53b0c,low(r.a));});break;
  }
  op([&]{r.r[6]=bits(x(0x5392c));});op([&]{r.m[6]=bits(x(0x5392d));});
  op([&]{r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0x00ffffffffffffULL)|(std::uint64_t(unsigned(x(0x5392e))&0xffu)<<48),56);});
  op([&]{r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xff000000ffffffULL)|(std::uint64_t(bits(x(0x5392f)))<<24),56);});
  op([&]{r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(x(0x53930)),56);});nop(); // RTI
  inInterrupt=false;execution.preventInterrupt=true;
 }
 void immediate()noexcept {
  op([&]{put(0x53b07,word(r.r[3]));});op([&]{r.b=I(x(0x53b06))*q;});op([&]{r.b+=I(r.y0)*q;r.r[0]=bits(x(0x53b03));});op([&]{r.r[3]=0x53b03;});op([&]{put(0x53b06,wave_cache::transfer(r.b));});
  while(good()){
   op([&]{r.b=I(word(r.r[0]))*q;});op([&]{r.x0=x(at(3,1));});bool insert=false;op([&]{insert=r.b>=I(r.x0)*q;});nop();
   if(insert){
    op([&]{r.r[0]=bits(x(at(3,1)));});nop();op([&]{r.b=I(word(r.r[0]))*q;});op([&]{r.b+=2*q;});op([&]{step(0,-1);});op([&]{put(at(3,1),wave_cache::transfer(r.b));});op([&]{r.x0=x(at(3,2));});bool full=false;op([&]{full=r.b>I(r.x0)*q;});op([&]{if(full)error=Result::capacity;});
    while(good()){
     op([&]{r.b=I(x(r.r[0]))*q;step(0,-1);});op([&]{r.a=I(x(r.r[0]))*q;step(0,-1);});bool found=false;op([&]{found=r.a<I(r.y1)*q;});nop();if(found)break;
     op([&]{put(at(0,4),wave_cache::transfer(r.b));});op([&]{put(at(0,3),wave_cache::transfer(r.a));});nop();
    }
    op([&]{put(at(0,4),r.y0);});op([&]{put(at(0,3),r.y1);});op([&]{r.r[3]=bits(x(0x53b07));});nop();return;
   }
   op([&]{r.a=I(r.y1)*q;});op([&]{r.a+=I(r.y0)*q;});nop();op([&]{r.x1=wave_cache::transfer(r.a);});op([&]{r.a=I(x(r.r[0]))*q;step(0,1);});bool prepend=false;op([&]{prepend=r.a==I(r.x1)*q;r.b=I(x(r.r[0]))*q;step(0,1);});nop();
   if(prepend){op([&]{r.a-=I(r.y0)*q;});op([&]{r.b+=I(r.y0)*q;});op([&]{put(at(0,-2),wave_cache::transfer(r.a));});op([&]{put(at(0,-1),wave_cache::transfer(r.b));});op([&]{r.r[3]=bits(x(0x53b07));});nop();return;}
   op([&]{r.a+=r.b;});bool joins=false;op([&]{joins=r.a==I(r.y1)*q;});nop();if(!joins)continue;
   op([&]{r.b+=I(r.y0)*q;r.x0=word(r.r[0]);});op([&]{r.a+=I(r.y0)*q;step(0,-1);});op([&]{put(r.r[0],wave_cache::transfer(r.b));});op([&]{r.b=I(x(at(3,1)))*q;});bool last=false;op([&]{last=r.b==I(r.x0)*q;r.b=I(x(r.r[0]))*q;step(0,1);});nop();
   if(!last){
    op([&]{r.y1=x(at(0,0));});bool separate=false;op([&]{separate=r.a<I(r.y1)*q;});nop();
    if(!separate){
     op([&]{r.y0=x(at(0,1));});op([&]{r.b+=I(r.y0)*q;});nop();op([&]{put(at(0,-1),wave_cache::transfer(r.b));});op([&]{r.b=I(x(at(3,1)))*q;});op([&]{r.b-=2*q;});nop();op([&]{put(at(3,1),wave_cache::transfer(r.b));});
     bool more=true;while(more&&good()){op([&]{r.x1=x(at(0,2));});op([&]{r.x0=x(at(0,3));});op([&]{give(0,r.x1);});op([&]{give(0,r.x0);});op([&]{r.x0=word(r.r[0]);});op([&]{more=r.b>I(r.x0)*q;});nop();}
    }
   }
   op([&]{r.r[3]=bits(x(0x53b07));});nop();return;
  }
 }
 void poll()noexcept {
  op([&]{r.r[6]=bits(x(0x53b09));});nop();
  while(good()){
   op([&]{r.a=I(word(r.r[6]))*q;});bool empty=false;op([&]{empty=r.a==0;r.y1=word(r.r[6]);});nop();
   if(empty){op([&]{put(0x53b0a,wave_cache::transfer(r.a));});op([&]{put(0x53b09,wave_cache::transfer(r.a));});nop();return;}
   op([&]{r.x0=x(0x53b0b);});bool busy=false;op([&]{busy=r.a==I(r.x0)*q;r.x1=get(Space::y,0x4d);});nop();
   if(busy){op([&]{put(0x53b09,wave_cache::transfer(r.a));});nop();return;}
   op([&]{r.y0=x(r.r[6]);});op([&]{give(6,r.x1);});op([&]{r.x0=x(r.r[6]);});op([&]{give(6,r.x1);});op([&]{r.r[6]=bits(r.x0);});nop();immediate();nop();
  }
 }
 void chain()noexcept {
  op([&]{put(0x53b0d,word(r.r[6]));});nop();poll();op([&]{r.a=0;r.r[6]=bits(x(0x53b0d));});op([&]{r.r[0]=bits(x(0x53b0a));});op([&]{r.b=I(x(r.r[6]))*q;});bool empty=false;op([&]{empty=r.b==0;put(r.r[6],wave_cache::transfer(r.a));});nop();if(empty){nop();return;}
  op([&]{r.a=I(word(r.r[0]))*q;});bool newQueue=false;op([&]{newQueue=r.a==0;r.r[6]=bits(wave_cache::transfer(r.b));});nop();
  if(!newQueue){
   op([&]{execution.mask=3;});op([&]{r.a=I(x(0x53b0c))*q;});bool idle=false;op([&]{idle=r.a==0;});op([&]{if(idle)r.a=r.b;});op([&]{put(at(0,1),word(r.r[6]));});op([&]{put(0x53b0c,wave_cache::transfer(r.a));});op([&]{execution.mask=0;});nop();
  }else{
   op([&]{put(0x53b09,word(r.r[6]));});op([&]{put(0x53b0b,word(r.r[6]));});
   while(good()){
    op([&]{r.a=I(take(6))*q;});bool shortBlock=false;op([&]{r.a-=3*q;shortBlock=r.a<0;});op([&]{const auto link=take(6);r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(link),56);});nop();
    if(!shortBlock){op([&]{put(0xffffef,0x4d);});op([&]{put(0xffffee,word(r.r[6]));});op([&]{put(0xffffed,wave_cache::transfer(r.a));});op([&]{put(0xffffec,word(0xd802c1));arm();});op([&]{put(0x53b0c,low(r.a));});op([&]{step(6,-1);});op([&]{step(6,-1);});break;}
    op([&]{put(0x53b0b,low(r.a));});op([&]{r.a=I(low(r.a))*q;});op([&]{step(6,-1);});bool end=false;op([&]{end=r.a==0;step(6,-1);});nop();if(end)break;op([&]{r.r[6]=bits(wave_cache::transfer(r.a));});nop();
   }
  }
  bool more=true;while(more&&good()){op([&]{r.a=I(x(at(6,1)))*q;});op([&]{r.x0=word(r.r[6]);});op([&]{r.r[6]=bits(wave_cache::transfer(r.a));});op([&]{more=r.a!=0;});}
  op([&]{put(0x53b0a,r.x0);});nop();
 }
 void free()noexcept {
  op([&]{r.r[6]=0x53b08;});op([&]{r.a=I(r.y0)*q;r.r[0]=bits(r.y1);});bool small=false;op([&]{small=r.a<=32*q;});nop();
  if(small){op([&]{r.x0=get(Space::y,0x4d);});nop();for(unsigned i=0;i<bits(r.y0)&&good();++i)op([&]{give(0,r.x0);});nop();immediate();}
  else{op([&]{r.a=0;give(0,r.y0);});op([&]{put(r.r[6],r.y1);});op([&]{put(r.r[0],wave_cache::transfer(r.a));});nop();chain();}
 }
};
} // namespace detail
// Concrete vector18 -> P0DB5 through RTI, on the actual annotated CPU epoch.
// Admission comes from the shared IRQ policy; this owner executes every native
// handler operation and arm point. Failed/budget-limited calls publish nothing.
template<class Read,class Writes>
Result interrupt0(Registers& registers,Execution& execution,const Read& read,Writes& writes,std::uint64_t maximumInstructions)noexcept {
 if(!execution.prepared||!execution.channel.valid()||!execution.channel.interruptPending||execution.mask>2||execution.preventInterrupt||!maximumInstructions)return Result::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Result::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Result::invalidInput;
 auto pending=writes;auto next=registers;auto actual=execution;detail::Machine<Read,Writes> m{read,pending,next,actual,maximumInstructions};m.interrupt();
 if(m.error!=Result::applied)return m.error;
 if(m.status!=Status::applied)return m.status==Status::missingWord?Result::memory:m.status==Status::capacity?Result::capacity:m.status==Status::invalidAddress||m.status==Status::unsupportedAddressing?Result::address:Result::invalidInput;
 registers=next;execution=actual;writes=pending;return Result::applied;
}
// Runs only the native resource routines and native IRQ0, with explicit
// instruction annotations. The caller supplies the actual entry time/mask and
// channel snapshot, and a finite maximum number of retired instructions.
template<class Read,class Writes>
Result process(Entry entry,Registers& registers,Execution& execution,const Read& read,Writes& writes,std::uint64_t maximumInstructions)noexcept {
 if(!execution.prepared||!execution.channel.valid()||execution.mask>3||!maximumInstructions||(entry!=Entry::free53BDC&&entry!=Entry::chain53BEB&&entry!=Entry::poll53C24))return Result::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Result::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55)||(entry==Entry::free53BDC&&(registers.y0<0||registers.y1<0)))return Result::invalidInput;
 auto pending=writes;auto next=registers;auto actual=execution;detail::Machine<Read,Writes> m{read,pending,next,actual,maximumInstructions};
 if(entry==Entry::free53BDC)m.free();else if(entry==Entry::chain53BEB)m.chain();else m.poll();
 if(m.error!=Result::applied)return m.error;
 if(m.status!=Status::applied)return m.status==Status::missingWord?Result::memory:m.status==Status::capacity?Result::capacity:m.status==Status::invalidAddress||m.status==Status::unsupportedAddressing?Result::address:Result::invalidInput;
 registers=next;execution=actual;writes=pending;return Result::applied;
}
// Optional concrete shared-prelude owner is copied with every mutable owner.
template<class Read,class Writes,class Prelude>
Result processWithPrelude(Entry entry,Registers& registers,Execution& execution,const Read& read,Writes& writes,Prelude& prelude,std::uint64_t maximumInstructions)noexcept {
 if(!execution.prepared||!execution.channel.valid()||execution.mask>3||!maximumInstructions||(entry!=Entry::free53BDC&&entry!=Entry::chain53BEB&&entry!=Entry::poll53C24))return Result::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Result::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55)||(entry==Entry::free53BDC&&(registers.y0<0||registers.y1<0)))return Result::invalidInput;
 auto pending=writes;auto next=registers;auto actual=execution;auto nextPrelude=prelude;detail::Machine<Read,Writes,Prelude> m{read,pending,next,actual,maximumInstructions};m.sharedPrelude=&nextPrelude;
 if(entry==Entry::free53BDC)m.free();else if(entry==Entry::chain53BEB)m.chain();else m.poll();
 if(m.error!=Result::applied)return m.error;
 if(m.status!=Status::applied)return m.status==Status::missingWord?Result::memory:m.status==Status::capacity?Result::capacity:m.status==Status::invalidAddress||m.status==Status::unsupportedAddressing?Result::address:Result::invalidInput;
 registers=next;execution=actual;writes=pending;prelude=nextPrelude;return Result::applied;
}
} // namespace virion::ti2::canonical_resource_execution

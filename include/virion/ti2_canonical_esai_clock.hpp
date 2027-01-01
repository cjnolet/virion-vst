#pragma once
#include <dsp_lab/runtime_event_clock.hpp>
#include <array>
#include <cstdint>
#include <limits>

namespace virion::ti2::canonical_esai_clock {
enum class Source {instructions,cycles};
enum class Status {ready,unknown,invalidInput,overflow,incompleteTick};
struct Counters {std::uint64_t instructions=0,cycles=0;bool prepared=false,actualReset=false;};
struct Divider {unsigned divider=0;int counter=0;};
struct Interface {Divider tx{},rx{};std::uint64_t requestTime=0;bool transmit=false,receive=false;};
// Every field is an actual original-clock fact or a fact established by its
// native reset/configuration history. Default initialization is not evidence.
struct Snapshot {
 Source source=Source::instructions;std::uint64_t lastClock=0,speedHz=0,ratioInstructions=0,ratioCycles=0;
 unsigned period=0,fixedPeriod=0,samplerate=0,pctl=0,externalHz=0,speedPercent=0,instructionsPerCycle=0;
 std::array<Interface,2> interfaces{};unsigned interfaceCount=0;
 bool enabled=false,prepared=false,periodKnown=false,phaseKnown=false,ratioKnown=false;
};
struct Pending {bool any=false;std::array<bool,2> interfaces{};bool complete=false;};
struct Result {Status status=Status::unknown;unsigned delayInstructions=0,transmit=0,receive=0;bool tick=false,waitingRequest=false;};
enum class Register {pctl,samplerate,fixedPeriod,externalHz,speedPercent};

// Native TI2 EsxiClock state transitions. Its pacing reciprocal is recovered
// original behavior, not an invented conversion; both CPU counters are exact
// caller-owned facts. FixedEventClock checks the actual selected-domain slot
// deadline. No decoder, firmware execution, host sample conversion or default
// 2133 period enters this owner.
class Clock {
 Snapshot state_{};Counters observed_{};Pending before_{};
 bool pendingTick_=false;dsp_lab::runtime::FixedEventClock<unsigned,1> deadline_{};
 static std::uint64_t selected(const Snapshot&s,const Counters&c)noexcept{return s.source==Source::cycles?c.cycles:c.instructions;}
 bool counterInput(const Counters&c)const noexcept{return c.prepared&&(!observed_.prepared||c.actualReset||(c.instructions>=observed_.instructions&&c.cycles>=observed_.cycles));}
 Status delay(unsigned cycles,const Counters&c,unsigned&out)noexcept {
  if(state_.source==Source::instructions){out=cycles;return Status::ready;}
  if(!state_.ratioKnown)return Status::unknown;
  if(c.instructions<state_.ratioInstructions){state_.ratioInstructions=c.instructions;state_.ratioCycles=c.cycles;}
  const auto di=c.instructions-state_.ratioInstructions;
  if(di>=16){
   if(c.cycles<state_.ratioCycles)return Status::invalidInput;const auto dc=c.cycles-state_.ratioCycles;
   // ceil(dc/di), without overflowing dc+di-1.
   const auto divisor=dc/di+unsigned(dc%di!=0);const auto bounded=divisor?divisor:1;
   state_.ratioInstructions=c.instructions;state_.ratioCycles=c.cycles;state_.instructionsPerCycle=unsigned(65536u/bounded);
  }
  out=unsigned((std::uint64_t(cycles)*state_.instructionsPerCycle)>>16);return Status::ready;
 }
 Status recompute(const Counters&c)noexcept {
  std::uint64_t period=state_.fixedPeriod;
  if(!period){
   if(!state_.pctl)return state_.periodKnown?Status::ready:Status::unknown;
   const unsigned pd=((state_.pctl>>20)&15u)+1,df=1u<<((state_.pctl>>12)&7u),mf=(state_.pctl&0xfffu)+1;
   state_.speedHz=std::uint64_t(state_.externalHz)*mf/(std::uint64_t(pd)*df);
   period=state_.samplerate?(state_.speedHz/state_.samplerate)>>1:std::uint64_t(mf)*128u/pd;
  }
  // The original uses uint32 multiplication. Admit only its nonwrapping range.
  if(period>std::numeric_limits<unsigned>::max()/state_.speedPercent)return Status::overflow;
  period=period*state_.speedPercent/100;
  if(!period||period>std::numeric_limits<unsigned>::max()/2u)return Status::invalidInput;
  state_.period=unsigned(period);state_.periodKnown=state_.phaseKnown=true;state_.lastClock=selected(state_,c);return Status::ready;
 }
public:
 Status prepareActual(const Snapshot&actual,const Counters&c)noexcept {
  if(!actual.prepared||!actual.periodKnown||!actual.phaseKnown||!c.prepared)return Status::unknown;
  if((actual.source!=Source::instructions&&actual.source!=Source::cycles)||!actual.period||actual.period>std::numeric_limits<unsigned>::max()/2u||actual.pctl>0xffffffu||!actual.externalHz||!actual.speedPercent||actual.interfaceCount>2||!actual.interfaceCount||actual.instructionsPerCycle>65536u)return Status::invalidInput;
  if(actual.source==Source::cycles&&!actual.ratioKnown)return Status::unknown;
  for(unsigned i=0;i<actual.interfaceCount;++i)if(actual.interfaces[i].tx.divider>unsigned(std::numeric_limits<int>::max())||actual.interfaces[i].rx.divider>unsigned(std::numeric_limits<int>::max())||actual.interfaces[i].tx.counter==std::numeric_limits<int>::max()||actual.interfaces[i].rx.counter==std::numeric_limits<int>::max())return Status::invalidInput;
  state_=actual;observed_=c;pendingTick_=false;deadline_.reset(0);return Status::ready;
 }
 // The caller has actually configured and restarted the original clock at c.
 // Derive its period from those genuine registers instead of copying a period
 // estimate. Ratio/history fields still require their own actual evidence.
 Status prepareActualRestart(const Snapshot&configuration,const Counters&c)noexcept {
  if(!configuration.prepared||!configuration.phaseKnown||!c.prepared)return Status::unknown;
  Clock next;next.state_=configuration;next.state_.periodKnown=false;
  if(!configuration.externalHz||!configuration.speedPercent||configuration.pctl>0xffffffu)return Status::invalidInput;
  const auto result=next.recompute(c);if(result!=Status::ready)return result;
  return prepareActual(next.state_,c);
 }
 Status write(Register reg,unsigned value,const Counters&c)noexcept {
  if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(!counterInput(c))return Status::invalidInput;
  auto next=*this;unsigned*field=nullptr;
  switch(reg){case Register::pctl:if(value>0xffffffu)return Status::invalidInput;field=&next.state_.pctl;break;case Register::samplerate:field=&next.state_.samplerate;break;case Register::fixedPeriod:field=&next.state_.fixedPeriod;break;case Register::externalHz:if(!value)return Status::invalidInput;field=&next.state_.externalHz;break;case Register::speedPercent:if(!value)return Status::invalidInput;field=&next.state_.speedPercent;break;default:return Status::invalidInput;}
  if(*field==value){observed_=c;return Status::ready;}*field=value;const auto result=next.recompute(c);if(result!=Status::ready)return result;next.observed_=c;*this=next;return Status::ready;
 }
 Status source(Source source,const Counters&c)noexcept{if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(!counterInput(c)||(source!=Source::instructions&&source!=Source::cycles))return Status::invalidInput;if(source==Source::cycles&&!state_.ratioKnown)return Status::unknown;state_.source=source;observed_=c;return Status::ready;}
 Status restart(const Counters&c)noexcept{if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(!counterInput(c))return Status::invalidInput;state_.lastClock=selected(state_,c);state_.phaseKnown=true;observed_=c;return Status::ready;}
 Status enable(bool enabled,const Counters&c)noexcept{if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(!counterInput(c))return Status::invalidInput;if(state_.enabled!=enabled){state_.enabled=enabled;if(enabled)state_.lastClock=selected(state_,c);}observed_=c;return Status::ready;}
 Status divider(unsigned interface,unsigned tx,unsigned rx)noexcept{if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(interface>=state_.interfaceCount||tx>unsigned(std::numeric_limits<int>::max())||rx>unsigned(std::numeric_limits<int>::max()))return Status::invalidInput;state_.interfaces[interface].tx.divider=tx;state_.interfaces[interface].rx.divider=rx;return Status::ready;}
 Status counter(unsigned interface,int tx,int rx)noexcept{if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(interface>=state_.interfaceCount||tx==std::numeric_limits<int>::max()||rx==std::numeric_limits<int>::max())return Status::invalidInput;state_.interfaces[interface].tx.counter=tx;state_.interfaces[interface].rx.counter=rx;return Status::ready;}
 // An enabled-mask change in either actual TCR/RCR restarts the shared clock.
 // ESAI's own slot reset and synthesized first TX belong to its native owner.
 Status interfaceEnable(unsigned interface,bool transmit,bool receive,bool actualMaskChanged,const Counters&c)noexcept{if(!state_.prepared)return Status::unknown;if(pendingTick_)return Status::incompleteTick;if(interface>=state_.interfaceCount||!counterInput(c))return Status::invalidInput;state_.interfaces[interface].transmit=transmit;state_.interfaces[interface].receive=receive;if(actualMaskChanged)state_.lastClock=selected(state_,c);observed_=c;return Status::ready;}
 Result exec(const Counters&c,const Pending&pending)noexcept {
  if(!state_.prepared||!state_.phaseKnown||!state_.periodKnown)return {};if(pendingTick_)return {Status::incompleteTick};if(!counterInput(c)||!pending.complete)return {Status::invalidInput};
  for(unsigned i=0;i<2;++i)if(pending.interfaces[i]&&(!pending.any||i>=state_.interfaceCount))return {Status::invalidInput};
  auto next=*this;next.observed_=c;Result result{Status::ready};if(!state_.enabled){result.delayInstructions=std::numeric_limits<unsigned>::max();*this=next;return result;}
  const auto now=selected(state_,c);if(now<next.state_.lastClock)next.state_.lastClock=now;const auto diff=now-next.state_.lastClock;
  if(diff<state_.period){result.status=next.delay(unsigned(state_.period-diff),c,result.delayInstructions);if(result.status==Status::ready)*this=next;return result;}
  if(pending.any)for(unsigned i=0;i<state_.interfaceCount;++i)if(pending.interfaces[i]){if(now-state_.interfaces[i].requestTime<state_.period){result.waitingRequest=true;*this=next;return result;}}
  if(!next.deadline_.reset(next.state_.lastClock)||!next.deadline_.scheduleAfter(state_.period,0))return {Status::overflow};
  if(!next.deadline_.advanceTo(now,1,[&](const auto&e,auto&)noexcept{next.state_.lastClock=e.at;return true;}))return {Status::overflow};
  for(unsigned i=0;i<state_.interfaceCount;++i){auto&e=next.state_.interfaces[i];if((e.transmit&&e.tx.counter==std::numeric_limits<int>::max())||(e.receive&&e.rx.counter==std::numeric_limits<int>::max()))return {Status::overflow};const auto advance=[](Divider&d){if(++d.counter>int(d.divider)){d.counter=0;return true;}return false;};if(e.transmit&&advance(e.tx))result.transmit|=1u<<i;if(e.receive&&advance(e.rx))result.receive|=1u<<i;}
  result.tick=true;next.before_=pending;next.pendingTick_=true;
  if(diff<std::uint64_t(state_.period)*2u)result.status=next.delay(unsigned(std::uint64_t(state_.period)*2u-diff),c,result.delayInstructions);
  if(result.status==Status::ready)*this=next;return result;
 }
 Status completeTick(const Pending&after)noexcept{if(!pendingTick_)return Status::invalidInput;if(!after.complete)return Status::unknown;const auto now=selected(state_,observed_);for(unsigned i=0;i<state_.interfaceCount;++i)if(!before_.any||(!before_.interfaces[i]&&after.interfaces[i]))state_.interfaces[i].requestTime=now;pendingTick_=false;return Status::ready;}
 const Snapshot&snapshot()const noexcept{return state_;}bool awaitingTickCompletion()const noexcept{return pendingTick_;}
};
}

#pragma once
#include "ti2_canonical_bus.hpp"
#include <dsp_lab/runtime_event_clock.hpp>

namespace virion::ti2::canonical_dax {
using Word=wave_cache::Word;
enum class Status {applied,unprepared,unknown,invalidInput,invalidClock,overflow,blockedOutput};
struct Snapshot {
 Word control=0,status=0,nonAudio=0,portData=0,portDirection=0,portControl=0,channelA=0,channelB=0;
 std::uint64_t coreHz=0,lastFrameClock=0;unsigned aciHz=0,period=0,frameInBlock=0;
 bool channelBNext=false,framePending=false,pinsEnabled=false,callbackAttached=false,prepared=false,clockKnown=false,phaseKnown=false;
 bool valid()const noexcept{if(!prepared||!clockKnown||!phaseKnown||unsigned(control)>63||unsigned(status)>7||unsigned(portData)>3||unsigned(portDirection)>3||unsigned(portControl)>3||frameInBlock>=192||pinsEnabled!=bool(unsigned(portDirection)&unsigned(portControl)&3u))return false;for(auto value:std::array<Word,3>{{nonAudio,channelA,channelB}})if(!wave_cache::word(value))return false;return true;}
};
struct Capacity {bool prepared=false,available=false;};
struct Frame {Word a=0,b=0,nonAudio=0;};
struct Result {Status status=Status::unprepared;unsigned delay=0,request=0;bool frame=false,published=false;Frame output{};};

// Native DSP56362 digital transmitter. This is distinct from ESAI TX1: both
// FFFFD2 and FFFFD3 write its real alternating A/B register path. The original
// peripheral's period variable is named cycles, but exec uses INSTRUCTIONS.
// That recovered model is explicit here; no hardware cycle conversion follows.
class Transmitter {
 Snapshot state_{};std::uint64_t observed_=0;
 static Word word(unsigned value)noexcept{return Word(dsp_lab::sign_extend(value&0xffffffu,24));}
 static void resetTransmitter(Snapshot&s)noexcept{s.control=s.status=s.channelA=s.channelB=0;s.channelBNext=s.framePending=false;s.frameInBlock=0;s.lastFrameClock=0;}
 static Status updatePeriod(Snapshot&s)noexcept {
  const unsigned source=(unsigned(s.control)>>3)&3u;std::uint64_t rate=0;
  if(source){constexpr unsigned divisor[4]={1,256,384,512};rate=s.aciHz/divisor[source];}else rate=s.coreHz/1024u;
  if(rate>0xffffffffu)return Status::overflow;const auto period=rate?s.coreHz/rate:0;if(period>0xffffffffu)return Status::overflow;s.period=unsigned(period);return Status::applied;
 }
 static void pins(Snapshot&s,std::uint64_t actualInstructions)noexcept {
  const bool enabled=bool(unsigned(s.portControl)&unsigned(s.portDirection)&3u);if(enabled==s.pinsEnabled)return;s.pinsEnabled=enabled;
  if(!enabled)resetTransmitter(s);else{s.frameInBlock=0;s.lastFrameClock=actualInstructions;}
 }
 static unsigned request(const Snapshot&s)noexcept{if((unsigned(s.status)&2u)&&(unsigned(s.control)&2u))return 0x28;if(!(unsigned(s.status)&1u))return 0;if((unsigned(s.status)&4u)&&(unsigned(s.control)&4u))return 0x2a;if(unsigned(s.control)&1u)return 0x2e;return 0;}
public:
 Status prepareActual(const Snapshot&actual,std::uint64_t actualInstructions)noexcept{if(!actual.prepared||!actual.clockKnown||!actual.phaseKnown)return Status::unknown;if(!actual.valid())return Status::invalidInput;if(actual.lastFrameClock>actualInstructions)return Status::invalidClock;state_=actual;observed_=actualInstructions;return Status::applied;}
 // Actual fresh construction initializes XNADR to zero. Later hardware or
 // personal resets retain it, and retain the clock inputs/derived period.
 Status prepareActualConstruction(bool callbackAttached=false)noexcept{Snapshot fresh;fresh.callbackAttached=callbackAttached;fresh.prepared=fresh.clockKnown=fresh.phaseKnown=true;state_=fresh;observed_=0;return Status::applied;}
 Status hardwareReset(std::uint64_t actualInstructions)noexcept{if(!state_.prepared)return Status::unprepared;state_.portData=state_.portDirection=state_.portControl=0;state_.pinsEnabled=false;resetTransmitter(state_);observed_=actualInstructions;return Status::applied;}
 Status clocks(std::uint64_t actualCoreHz,unsigned actualACIHz)noexcept{if(!state_.prepared)return Status::unprepared;if(!state_.clockKnown)return Status::unknown;if(state_.coreHz==actualCoreHz&&state_.aciHz==actualACIHz)return Status::applied;auto next=state_;next.coreHz=actualCoreHz;next.aciHz=actualACIHz;const auto result=updatePeriod(next);if(result!=Status::applied)return result;state_=next;return result;}
 std::optional<Word> read(unsigned address)const noexcept{if(!state_.prepared)return {};switch(address){case 0xffffd0:return state_.control;case 0xffffd4:return state_.status;case 0xffffd5:return state_.portData;case 0xffffd6:return state_.portDirection;case 0xffffd7:return state_.portControl;default:return 0;}}
 Status write(unsigned address,Word value,std::uint64_t actualInstructions)noexcept {
  if(!state_.prepared)return Status::unprepared;if(!wave_cache::word(value))return Status::invalidInput;if(actualInstructions<observed_)return Status::invalidClock;auto next=state_;const unsigned bits=unsigned(value)&0xffffffu;
  switch(address){
  case 0xffffd0:next.control=Word(bits&63u);{const auto result=updatePeriod(next);if(result!=Status::applied)return result;}break;
  case 0xffffd1:next.nonAudio=value;break;
  case 0xffffd2:case 0xffffd3:if(next.channelBNext){next.channelB=value;next.framePending=true;next.status=Word(unsigned(next.status)&~7u);}else next.channelA=value;next.channelBNext=!next.channelBNext;break;
  case 0xffffd5:next.portData=Word(bits&3u);break;
  case 0xffffd6:next.portDirection=Word(bits&3u);pins(next,actualInstructions);break;
  case 0xffffd7:next.portControl=Word(bits&3u);pins(next,actualInstructions);break;
  default:break;
  }
  state_=next;observed_=actualInstructions;return Status::applied;
 }
 Result exec(std::uint64_t actualInstructions,Capacity capacity)noexcept {
  if(!state_.prepared)return {};if(!state_.phaseKnown||!state_.clockKnown)return {Status::unknown};if(actualInstructions<observed_||actualInstructions<state_.lastFrameClock)return {Status::invalidClock};
  Result result{Status::applied};if(!state_.pinsEnabled||!state_.period){result.delay=16384u;observed_=actualInstructions;return result;}
  const auto elapsed=actualInstructions-state_.lastFrameClock;if(elapsed<state_.period){result.delay=unsigned(state_.period-elapsed);observed_=actualInstructions;return result;}
  if(state_.callbackAttached&&(!capacity.prepared||!capacity.available))return {Status::blockedOutput};
  auto next=state_;dsp_lab::runtime::FixedEventClock<unsigned,1> deadline;deadline.reset(next.lastFrameClock);if(!deadline.scheduleAfter(next.period,0))return {Status::overflow};if(!deadline.advanceTo(actualInstructions,1,[&](const auto&e,auto&)noexcept{next.lastFrameClock=e.at;return true;}))return {Status::invalidClock};if(actualInstructions-next.lastFrameClock>=next.period)next.lastFrameClock=actualInstructions;
  if(unsigned(next.control)&32u){next.control=Word(unsigned(next.control)&~32u);next.frameInBlock=0;}
  if(next.framePending)next.framePending=false;else next.status=Word(unsigned(next.status)|2u);
  next.status=Word(unsigned(next.status)|1u);if(next.frameInBlock+1>=192)next.status=Word(unsigned(next.status)|4u);
  result.frame=true;result.published=next.callbackAttached;result.output={next.channelA,next.channelB,next.nonAudio};result.request=request(next);if(++next.frameInBlock>=192)next.frameInBlock=0;result.delay=next.period;state_=next;observed_=actualInstructions;return result;
 }
 const Snapshot&snapshot()const noexcept{return state_;}
};
}

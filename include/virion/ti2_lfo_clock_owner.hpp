#pragma once
#include "ti2_part_control_owner.hpp"

namespace virion::ti2::lfo_clock_owner {
namespace pc=part_control;namespace so=source_owner;namespace lc=lfo_clock;
using Word=std::int32_t;
inline constexpr int base(unsigned lane) noexcept{return -0x27+8*int(lane);}
inline std::optional<so::ClockInputs> clockInputs(const pc::PartSnapshot& part,
 const lc::ServiceInput& actual) noexcept {
 if(!part.valid()||!lc::word(actual.tempo1F74)||actual.executingR6>0xffffffu)return {};
 so::ClockInputs result;result.service=actual;
 for(unsigned i=0;i<3;++i)result.descriptors[i]={part.readX(base(i)+3),part.readX(base(i)+4)};
 return result;
}
struct PhysicalInitialization {
 Word trigger49238=0,voiceControlY30=0,noteX3=0,jitter4923A=0,priorPhaseY2E=0;
};
inline std::optional<std::array<lfo_words::Initialization,3>> initializationInputs(
 const pc::PartSnapshot& part,const PhysicalInitialization& actual) noexcept {
 if(!part.valid())return {};
 for(auto value:{actual.trigger49238,actual.voiceControlY30,actual.noteX3,
                actual.jitter4923A,actual.priorPhaseY2E})if(!lc::word(value))return {};
 std::array<lfo_words::Initialization,3> result;
 for(unsigned i=0;i<3;++i){auto& c=result[i];const auto at=base(i);
  c.trigger=actual.trigger49238;c.voiceControl=actual.voiceControlY30;
  c.noteSource=actual.noteX3;c.jitter=actual.jitter4923A;c.priorPhase=actual.priorPhaseY2E;
  c.keyfollowSource=part.readX(-8);c.partMode=part.readX(0x118);
  c.initialPhase=part.readX(at+6);c.initialPhaseHistory=part.readY(at+6);
  c.initialWaveHistory=part.readX(at+7);c.initialRandomHistory=part.readY(at+7);
  c.keyfollowDepth=part.readY(at+4);
 }
 return result;
}
inline std::optional<so::SharedInitialization> sharedInitialization(
 const pc::PartSnapshot& part,so::State* actualPeer) noexcept {
 if(!part.valid())return {};
 so::SharedInitialization result;result.peer=actualPeer;
 result.phaseOffset=part.readY(-0x28);return result;
}
// P4F701 globals and cache publications, executing-DSP shared across parts.
struct SharedGlobals {
 Word activePartY48468=0,transportX53EBA=0,selectorX4F1C3=0;
 std::uint32_t originalX0=0;
 lc::CountdownInput countdown{};lc::ServiceInput service{};
 std::array<Word,3> cache55FE0{};
 Word cacheXB0E=0,cacheYB0E=0,cacheXB0F=0;
};
enum class SharedStatus {unavailable,skipped,applied};
// The actual global visit, before physical voice visits. Shared template state
// lives in the same canonical PartSnapshot as receiver edits and initialization.
// X0 must name this owner; cross-part restoration needs its own actual owner.
inline SharedStatus serviceShared(pc::PartSnapshot& part,SharedGlobals& g,unsigned shift,
 const lfo_words::Resources& resources) noexcept {
 if(!part.valid()||!lc::word(g.activePartY48468)||!lc::word(g.transportX53EBA)||
    !lc::word(g.selectorX4F1C3)||g.originalX0!=part.originalR1||shift>7)return SharedStatus::unavailable;
 for(auto value:g.cache55FE0)if(!lc::word(value))return SharedStatus::unavailable;
 for(auto value:{g.cacheXB0E,g.cacheYB0E,g.cacheXB0F})if(!lc::word(value))return SharedStatus::unavailable;
 if(g.activePartY48468!=Word(part.originalR1)&&!part.readX(0x115)&&!g.transportX53EBA)
  return SharedStatus::skipped;
 auto next=part;auto globals=g;
 for(unsigned i=0;i<3;++i){const auto at=base(i);const auto index=unsigned(at+0x40);
  lfo_words::Descriptor d{next.readX(at),std::uint32_t(next.readX(at+1))&0xffffffu,
   next.readY(at+2),next.readY(at),std::uint32_t(next.readY(at+1))&0xffffffu,next.readY(at+3)};
  lfo_words::State state{next.readX(at+5),next.readY(at+5),next.readX(at+6),
   next.readY(at+6),next.readX(at+7),next.readY(at+7)};
  lc::DescriptorState ds{next.readX(at+3),next.readX(at+4)};
  const auto result=lc::serviceSharedDescriptor(state,ds,d,globals.countdown,globals.service,shift,resources);
  if(!result)return SharedStatus::unavailable;
  next.x[index+3]=ds.countdown;
  next.x[index+5]=state.rateBasis;next.y[index+5]=state.unusedY0;
  next.x[index+6]=state.phase;next.y[index+6]=state.phaseHistory;
  next.x[index+7]=state.waveHistory;next.y[index+7]=state.randomHistory;
  globals.cache55FE0[i]=result->bipolar;
  if(globals.originalX0==std::uint32_t(globals.activePartY48468)){
   if(i==0)globals.cacheXB0E=result->bipolar;
   if((i==1&&globals.selectorX4F1C3!=0x20000)||
      (i==2&&globals.selectorX4F1C3==0x20000))globals.cacheYB0E=result->bipolar;
   if(i==2)globals.cacheXB0F=result->bipolar;
  }
 }
 part=next;g=globals;return SharedStatus::applied;
}
} // namespace virion::ti2::lfo_clock_owner

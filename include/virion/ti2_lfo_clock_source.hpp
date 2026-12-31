#pragma once
#include "ti2_lfo_word_source.hpp"

namespace virion::ti2::lfo_clock {
using Word=std::int32_t;
namespace lw=lfo_words;
inline bool word(Word v) noexcept{return v>=-0x800000&&v<=0x7fffff;}
inline bool valid(const lw::State& state) noexcept {
 for(auto value:{state.rateBasis,state.unusedY0,state.phase,state.phaseHistory,
                state.waveHistory,state.randomHistory})if(!word(value))return false;
 return true;
}
// Actual Xdescriptor3/4, separately owned from Ydescriptor3 (clock divisor).
struct DescriptorState {Word countdown=0,coefficient=0;};
// P4F630 globals. No host tempo, musical-time conversion or implicit tick.
struct CountdownInput {
 Word dispatch1F3B=0,pulseB54=0,primary46EAF=0,secondaryB57=0,subdivision48573=0;
};
inline bool advanceCountdown(DescriptorState& state,const lw::Descriptor& d,
                             const CountdownInput& c) noexcept {
 if(!word(state.countdown)||!word(state.coefficient)||!word(d.clock)||
    !word(c.dispatch1F3B)||!word(c.pulseB54)||!word(c.primary46EAF)||
    !word(c.secondaryB57)||!word(c.subdivision48573))return false;
 if(!d.clock||c.dispatch1F3B<=0x40000)return true;
 // P63D writes the selected countdown even if the ADD into B is zero.
 auto a=state.countdown<=0?d.clock:state.countdown;
 if(std::int64_t(c.pulseB54)+c.primary46EAF==0){state.countdown=a;return true;}
 --a;
 if(c.primary46EAF!=0||c.secondaryB57!=0)a=0;
 if(c.secondaryB57!=0){a-=c.subdivision48573;a+=d.clock;}
 state.countdown=lw::transfer(std::int64_t(a)*(std::int64_t{1}<<24));
 return true;
}
struct ServiceInput {
 Word tempo1F74=0; // actual coefficient published by original tempo owner
 std::uint32_t executingR6=0; // original callback graph context, NOT voice ID
 std::optional<lw::SourceContext> source{}; // actual shared noise publication
};
// P305 clock branch plus P4F64F retrigger. Random callbacks require the actual
// shared noise publication in ServiceInput. State is transactional.
template<class ResourceView>inline std::optional<lw::Result> serviceWith(lw::State& state,const lw::Descriptor& d,
 const DescriptorState& descriptor,const ServiceInput& c,unsigned shift,
 const ResourceView& resources) noexcept {
 if(!word(c.tempo1F74)||!word(descriptor.countdown)||!word(descriptor.coefficient)||
    c.executingR6>0xffffffu)return {};
 const auto* context=c.source?&*c.source:nullptr;
 if(!d.clock)return lw::serviceWith(state,d,shift,&resources,context);
 if(!word(d.clock))return {};
 auto candidate=state;
 if(descriptor.countdown==0&&c.executingR6==0xc00&&!(d.flags&0x10000u)){
  candidate.phase=-0x800000;
  auto initial=d;initial.contour=Word(c.executingR6);
  if(!lw::dispatchWith(candidate,initial,candidate.phase,0x20u,lw::wrap(d.flags),&resources,context))return {};
 }
 // P30B clears B; P30F clears Ylane1 BEFORE increment accumulation.
 candidate.phaseHistory=0;
 auto effective=d;effective.clock=0;
 effective.rate=lw::transfer(4*std::int64_t(c.tempo1F74)*descriptor.coefficient);
 auto result=lw::serviceWith(candidate,effective,shift,&resources,context);
 if(!result)return {};
 state=candidate;return result;
}
inline std::optional<lw::Result> service(lw::State& state,const lw::Descriptor& d,
 const DescriptorState& descriptor,const ServiceInput& c,unsigned shift,
 const lw::Resources& resources) noexcept {
 return serviceWith(state,d,descriptor,c,shift,resources);
}
// P2FC shared-descriptor entry advances its own actual countdown before P305.
inline std::optional<lw::Result> serviceSharedDescriptor(
 lw::State& state,DescriptorState& descriptor,const lw::Descriptor& d,
 const CountdownInput& clock,const ServiceInput& c,unsigned shift,
 const lw::Resources& resources) noexcept {
 auto next=descriptor;auto source=state;
 if(!advanceCountdown(next,d,clock))return {};
 auto result=service(source,d,next,c,shift,resources);
 if(!result)return {};
 state=source;descriptor=next;return result;
}
struct SharedCopy {
 lw::State* destination=nullptr; // actual Xvoice30 peer, never an owned seed
 Word phaseOffset=0; // Y(part-$28), original shared/unison offset
};
// P4F5A0/P4F5FA waveform initialization, including positive shared owner
// copies and nonzero clock. All six physical fields and the peer's histories
// are staged until every required callback/resource/context has been admitted.
inline bool initialize(lw::State& state,const lw::Descriptor& d,
 const lw::Initialization& c,const lw::Resources& resources,
 SharedCopy shared={},const lw::SourceContext* context=nullptr) noexcept {
 if(c.trigger<0)return true;
 if(!word(d.clock)||d.flags>0xffffffu||!word(shared.phaseOffset))return false;
 for(auto value:{c.trigger,c.voiceControl,c.noteSource,c.keyfollowSource,c.partMode,
                c.jitter,c.priorPhase,c.initialPhase,c.initialPhaseHistory,
                c.initialWaveHistory,c.initialRandomHistory,c.keyfollowDepth})
  if(!word(value))return false;
 const bool copy=c.voiceControl>0&&!(d.flags&0x30000u);
 if(copy&&(!shared.destination||shared.destination==&state))return false;
 auto candidate=state;lw::State peer;
 if(copy)peer=*shared.destination;
 if(c.voiceControl>=0){
  candidate.phase=c.partMode<=(c.voiceControl>0?0x20000:0x10000)||
    (d.flags&0x40000u)||d.clock?c.initialPhase:c.priorPhase;
  candidate.phaseHistory=c.initialPhaseHistory;
  candidate.waveHistory=c.initialWaveHistory;candidate.randomHistory=c.initialRandomHistory;
  if(copy){
   peer.phase=lw::wrap(std::int64_t(candidate.phase)+shared.phaseOffset);
   peer.phaseHistory=candidate.phaseHistory;peer.waveHistory=candidate.waveHistory;
   peer.randomHistory=candidate.randomHistory;
   if(!valid(peer))return false;
  }
 }
 if(d.clock)candidate.rateBasis=0x80000;
 else {
  // The existing independently qualified P5BE law; only its rate result is
  // consumed here. Its callback cannot publish to the canonical physical row.
  auto rate=candidate;auto input=c;input.voiceControl=-1;
  if(!lw::initializeUnshared(rate,d,input,resources,context))return false;
  candidate.rateBasis=rate.rateBasis;
 }
 if(!(d.flags&0x10000u)&&(d.flags&0x20000u)&&d.clock){
  // P5E1 clocked envelope branch performs no waveform dispatch.
  if(!valid(candidate))return false;
  if(copy)*shared.destination=peer;
  state=candidate;return true;
 }
 if(d.flags&0x30000u)candidate.phase=-0x800000;
 if(!lw::dispatch(candidate,d,candidate.phase,
    (std::uint32_t(c.noteSource)&0xffffffu)|((d.flags&0x30000u)?0x20u:0u),
    lw::wrap(d.flags),&resources,context))return false;
 if(copy)*shared.destination=peer;
 state=candidate;return true;
}
} // namespace virion::ti2::lfo_clock

#pragma once
#include "ti2_amp_envelope_owner.hpp"
#include "ti2_shared_noise_owner.hpp"
#include "ti2_lfo_word_source.hpp"
#include "ti2_lfo_clock_source.hpp"
#include "ti2_voice_control.hpp"
#include "ti2_voice_work_owner.hpp"
#include <type_traits>
#include "ti2_matrix_word_source.hpp"

namespace virion::ti2::source_owner {
using Word=std::int32_t;
// P4FE89 -> P922 uses FOUR actual shared noise-buffer words. No default
// seed, OscillatorRandom replacement or private clock is introduced. The
// caller must share these cells with P4FE7E/P4FDF2/P4FE48 at their real phases.
inline std::optional<Word> randomizeFilterSeed(std::array<Word,4>& original) noexcept {
    return shared_noise::randomizeFilterSeed(original);
}

struct State {
    std::array<amp_envelope::State,4> envelopes{};
    std::array<lfo_words::State,3> lfos{};
};
struct Part {
    std::uint32_t originalR1=0;
    // Ordinary descriptors for AMP, FILTER, ENV3, ENV4, respectively. Their
    // original address bases are R1-$40, R1-$3A, R1-$34 and R1-$2E.
    std::array<amp_envelope::Descriptors,4> envelopes{};
    std::array<lfo_words::Descriptor,3> lfos{};
    Word lfo3FadeCoefficient=0; // X(part-$28)
    Word inputFollower=0; // Y(R4+$32), raw166/P4F3B9 -> P296/P4F365
    Word matrixEnabled=0,lfo1Matrix=0,lfo2Matrix=0; // Xpart+B2/CA/CB
};
struct Sources {
    std::array<Word,7> words{}; // actual Y7..YD in original P5648D order
    Word amplitude()const noexcept{return words[0];}
    Word lfo2()const noexcept{return words[5];}
};
// Actual per-part Xdescriptor3/4 and executing-DSP coefficient/graph context.
// The shared global phase owns countdown advancement, never this physical visit.
struct ClockInputs {
    std::array<lfo_clock::DescriptorState,3> descriptors{};
    lfo_clock::ServiceInput service{};
};
struct SharedInitialization {
    State* peer=nullptr; // canonical physical peer named by original Xvoice30
    Word phaseOffset=0; // ONE actual Y(part-$28), reused by all three lanes
};
inline bool word(Word x) noexcept {return x>=-8388608&&x<=8388607;}
inline bool valid(const Part& p) noexcept {
    if(p.originalR1<0x40||p.originalR1>0xffffc0)return false;
    for(unsigned i=0;i<4;++i)if(p.envelopes[i].partR1!=p.originalR1+6*i)return false;
    return word(p.lfo3FadeCoefficient);
}
// Original P4F3CF/DC/E8/F4. All four preserve low level fractions and timers.
// AMP alone seeds high level $1000; the other three seed zero. Negative trigger
// preserves every field; zero changes only descriptor pointer and marker.
inline bool initializeEnvelopes(State& state,const Part& part,Word trigger) noexcept {
    if(!valid(part)||!word(trigger))return false;
    if(trigger<0)return true;
    for(unsigned i=0;i<4;++i) {
        auto& e=state.envelopes[i];
        e.envelope.stage=part.originalR1-0x40+6*i;e.marker=0;
        if(trigger>0)e.envelope.level48=(i?0:std::int64_t{0x1000}<<24)|
            (std::uint64_t(e.envelope.level48)&0xffffffu);
    }
    return true;
}
// Original P563EC..3FA changes all four pointers from the saved owner's marker.
// It never infers release from a native note-off or resets levels/timers.
inline bool release(State& state,const Part& part,const voice_work::Saved& saved) noexcept {
    if(!valid(part))return false;
    if(saved.releasesEnvelopes())for(unsigned i=0;i<4;++i)
        state.envelopes[i].envelope.stage=part.originalR1-0x3c+6*i;
    return true;
}
// P359/P360/P376 deterministic initializers, using actual part,
// physical phase, template and jitter inputs. P376 seeds Yphysical12 BEFORE
// its common initializer, even when a negative trigger leaves other state.
// Explicit shared context enables clocked/positive-peer joins; nullptr retains
// the ordinary unshared API and its rejection of missing clock/shared context.
inline bool initializeLfos(State& state,const Part& part,
        const std::array<lfo_words::Initialization,3>& input,
        const lfo_words::Resources& resources,
        const SharedInitialization* shared=nullptr,
        const lfo_words::SourceContext* source=nullptr) noexcept {
    if(!valid(part))return false;
    auto next=state;
    State peer;if(shared&&shared->peer) {
        if(shared->peer==&state)return false;
        peer=*shared->peer;
    }
    next.lfos[2].unusedY0=-0x100000;
    for(unsigned i=0;i<3;++i) {
        if(shared) {
            if(!lfo_clock::initialize(next.lfos[i],part.lfos[i],input[i],resources,
                 {shared->peer?&peer.lfos[i]:nullptr,shared->phaseOffset},source))return false;
        } else if(!lfo_words::initializeUnshared(next.lfos[i],part.lfos[i],input[i],resources,source))return false;
    }
    if(shared&&shared->peer)*shared->peer=peer;
    state=next;return true;
}
// Complete P5648D source service for the declared original branches. P296's
// input-follower graph and nonzero matrix callback dispatch remain unavailable.
// States, output and descriptors are original words; no native floating voice,
// fixed host tick or externally supplied Y7/YC is used. Call once per actual
// owner partition with its original Y4856B. Rejection is atomic.
// Clocked lanes require the explicit actual ClockInputs; physical source
// visits do not decrement shared descriptor countdowns.
inline std::optional<Sources> service(State& state,const Part& part,unsigned shift,
                                      const lfo_words::Resources& resources,
                                      const ClockInputs* clock=nullptr) noexcept {
    if(!valid(part)||shift>7||part.inputFollower||part.matrixEnabled||part.lfo1Matrix||part.lfo2Matrix)
        return std::nullopt;
    auto next=state;Sources output;
    for(unsigned i=0;i<4;++i) {
        const auto value=amp_envelope::service(next.envelopes[i],part.envelopes[i],shift);
        if(!value)return std::nullopt;
        output.words[i]=*value;
    }
    for(unsigned i=0;i<3;++i) {
        const auto value=clock?lfo_clock::service(next.lfos[i],part.lfos[i],
            clock->descriptors[i],clock->service,shift,resources):
            lfo_words::service(next.lfos[i],part.lfos[i],shift,&resources);
        if(!value)return std::nullopt;
        output.words[i+4]=value->bipolar;
    }
    // P363 retains wide B through the add. Store clamps to Yphysical12;
    // negative B is then zeroed before its transfer to the multiplier X0.
    const auto fade=std::int64_t(next.lfos[2].unusedY0)+
        std::int64_t(part.lfo3FadeCoefficient)*(std::int64_t{1}<<shift);
    next.lfos[2].unusedY0=std::int32_t(std::max(std::int64_t{-8388608},std::min(std::int64_t{8388607},fade)));
    const auto multiplier=std::int32_t(std::max(std::int64_t{0},std::min(std::int64_t{8388607},fade)));
    output.words[6]=lfo_words::transfer(2*std::int64_t(output.words[6])*multiplier);
    state=next;return output;
}
// Complete source service with explicit canonical matrix and receiver owners.
// The receiver policy's complete mutable state must be value-owned. Unknown
// callbacks reject before any source, part, expanded or policy state publishes.
// This does not infer descriptors or current controls from a native Patch.
template<class Receiver,class=void>struct OwnsSourceRows:std::false_type{};
template<class Receiver>struct OwnsSourceRows<Receiver,std::void_t<decltype(Receiver::ownsSourceRows)>>
    :std::bool_constant<Receiver::ownsSourceRows>{};
template<class ActualPart,class Expanded,class Receiver>
inline std::optional<Sources> serviceMatrix(State& state,const Part& part,unsigned shift,
        const lfo_words::Resources& resources,ActualPart& actual,Expanded& expanded,
        matrix_words::Globals& globals,const matrix_words::Inputs& input,
        const matrix_words::Resources& matrixResources,Receiver& receiver,
        const ClockInputs* clock=nullptr)noexcept {
    // A row-owning policy must service its canonical current row directly.
    // A separate State would overwrite callback phase/sustain mutations.
    if constexpr(OwnsSourceRows<Receiver>::value)return {};
    if(!actual.valid()||actual.originalR1!=part.originalR1||
       actual.readX(0xb2)!=part.matrixEnabled||actual.readX(0xca)!=part.lfo1Matrix||
       actual.readX(0xcb)!=part.lfo2Matrix)return {};
    auto next=state;auto ordinary=part;
    ordinary.matrixEnabled=ordinary.lfo1Matrix=ordinary.lfo2Matrix=0;
    const auto source=service(next,ordinary,shift,resources,clock);
    if(!source)return {};
    auto output=*source;
    if(matrix_words::service(actual,expanded,globals,output.words,input,matrixResources,receiver)!=matrix_words::Status::applied)return {};
    state=next;return output;
}
// Publish actual source outputs into the qualified control law. Saved work
// owns fade; source/routing still owns dirty and the complete final X:C00 words.
// This supplies controls, not a fabricated oscillator/filter or admission bus.
inline std::optional<voice_gain::Controls> controls(const Sources& source,
        const voice_control::PreparedControls& prepared,const voice_work::Saved& saved,
        Word originalVoiceControl,std::uint32_t originalEffectiveDirty) noexcept {
    return voice_control::bind(prepared,{source.amplitude(),source.lfo2(),
        originalVoiceControl,saved.fade(),originalEffectiveDirty});
}
// Persistent source/control owner for the qualified physical voice. This is
// not the full singleton backend: the caller still owns phase preparation,
// oscillator/filter initialization, actual graph/ring dispatch and retirement.
class ControlOwner final {
public:
    struct Visit {Sources sources;voice_gain::Controls gain;};
    bool initialize(const State& originalState,const Part& actualPart,
            const voice_control::RawControls& actualControls,unsigned rawVelocity,
            const EnvelopeTables& envelope,const voice_control::PanModulationTable& pan,
            const std::array<lfo_words::Initialization,3>& actualLfoInputs,
            const lfo_words::Resources& resources,Word originalTrigger,
            const SharedInitialization* shared=nullptr,
            const lfo_words::SourceContext* source=nullptr) noexcept {
        const auto prepared=voice_control::prepare(actualControls,rawVelocity,envelope,pan);
        if(!prepared)return false;
        for(const auto& c:actualLfoInputs)if(c.trigger!=originalTrigger)return false;
        auto next=originalState;
        // P564D4..4DC precedes P564F6..501; the intervening source/oscillator
        // helpers remain the actual backend's responsibility, never bypassed
        // by interpreting this source component as complete P564CB.
        if(!initializeLfos(next,actualPart,actualLfoInputs,resources,shared,source)||
           !initializeEnvelopes(next,actualPart,originalTrigger))return false;
        part_=actualPart;prepared_=*prepared;state_=next;initialized_=true;return true;
    }
    // Original live descriptor edits and part controls retain voice histories
    // and the note-latched amplitude-velocity word. Values must be actual
    // dispatched controls; pending Smooth targets are not audible snapshots.
    bool refresh(const Part& actualPart,const voice_control::RawControls& actualControls,
                  const voice_control::PanModulationTable& pan) noexcept {
        if(!initialized_||!valid(actualPart)||actualPart.originalR1!=part_.originalR1)return false;
        auto next=prepared_;
        if(!voice_control::refreshPart(next,actualControls,pan))return false;
        part_=actualPart;prepared_=next;return true;
    }
    // P563EC runs at the GRAPH join, before its partitions. Applying this at
    // every partition would keep restarting a release descriptor incorrectly.
    bool beginGraph(const voice_work::Saved& actualSaved) noexcept {
        return initialized_&&release(state_,part_,actualSaved);
    }
    std::optional<Visit> visit(unsigned originalEnvelopeShift,const voice_work::Saved& actualSaved,
            Word actualVoiceControl,std::uint32_t actualEffectiveDirty,
            const lfo_words::Resources& resources,const ClockInputs* clock=nullptr) noexcept {
        if(!initialized_)return std::nullopt;
        auto next=state_;
        const auto source=service(next,part_,originalEnvelopeShift,resources,clock);
        if(!source)return std::nullopt;
        const auto gain=controls(*source,prepared_,actualSaved,actualVoiceControl,actualEffectiveDirty);
        if(!gain)return std::nullopt;
        state_=next;return Visit{*source,*gain};
    }
    bool initialized()const noexcept{return initialized_;}
    const State& state()const noexcept{return state_;}
    const voice_control::PreparedControls& prepared()const noexcept{return prepared_;}
private:
    bool initialized_=false;
    Part part_{};State state_{};voice_control::PreparedControls prepared_{};
};
} // namespace virion::ti2::source_owner

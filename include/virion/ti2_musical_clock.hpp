#pragma once
#include "ti2_control_cadence.hpp"

namespace virion::ti2_control_smooth {

// Raw inputs to original P5319C/P53141. Phase is the signed high24 and
// unsigned low24 pair Y53EB7/8; controls are Y53EC0 and Y5586B. These are
// firmware words, with deliberately no BPM, PPQ or host-transport conversion.
struct MusicalProducerInput {
    std::int32_t phaseHigh=0;
    std::uint32_t phaseLow=0;
    std::int32_t rateWord=0,scaleWord=0,unitWord=1;
    std::int32_t transportWord=0; // X53EBA (bridged external RAM also addressed in Y)
};
// Value initialization only clears C++ storage; it does not assert the firmware
// startup/event lifecycle. Seed an admitted snapshot or invoke a proved event.
struct MusicalProducerState {
    std::int32_t pulseHistory=0; // Y48574
    std::int32_t secondaryPhase=0,secondaryReset=0; // X/Y B57
    std::int32_t subdivision=0; // Y48573, retained on early returns
    std::int32_t primaryReset=0; // X46EAF, independently written
};

// Upstream P53ED0..P53EF5 phase tracker. Values are the actual signed48
// pairs Y53EB7/8 and Y53EB5/6; nominalRate is Y53EBF. The remaining dispatcher
// smooths separate outputs EC1..EC4 and does not modify these five words for
// internal-clock states P53F00/P53F1A/P00101. MIDI-clock acquisition changes
// nominal/target elsewhere and must supply those original events explicitly.
struct MusicalPhaseState {
    std::int64_t tracked=0,target=0;
    std::int32_t nominalRate=0,rateWord=0;
};
inline bool advanceMusicalPhase(MusicalPhaseState& state) noexcept {
    constexpr auto phaseLimit=std::int64_t{1}<<47;
    constexpr auto one=std::int64_t{1}<<24;
    if(state.tracked< -phaseLimit || state.tracked>=phaseLimit ||
       state.target< -phaseLimit || state.target>=phaseLimit ||
       state.nominalRate< -0x800000 || state.nominalRate>0x7fffff)return false;
    // Original ASL21 wraps a signed56 accumulator before the upper clamp.
    auto correction=dsp_lab::sign_extend(
        (std::uint64_t(state.target-state.tracked)<<21)&
        ((std::uint64_t{1}<<56)-1),56);
    const auto nominal=std::int64_t(state.nominalRate)*one;
    correction=std::min(correction,nominal)+nominal;
    if(correction<0)correction=0;
    state.rateWord=dsp_lab::runtime::floorShiftClampI64x2<24,24>({correction,0})[0];
    auto tracked=state.tracked+correction/one;
    auto target=state.target+state.nominalRate;
    state.tracked=(tracked< -phaseLimit || tracked>=phaseLimit)?0:tracked;
    state.target=(target< -phaseLimit || target>=phaseLimit)?0:target;
    return true;
}

// P53214 -> P53F50 -> P001A8. Raw tempo is the authored Q16 word;
// the two interpolation endpoints must come from the authenticated private
// loader resource at53F7F/80. Never substitute a fitted BPM line or table.
inline std::optional<std::int32_t> singleTempoCoordinate(
    std::int32_t raw,std::int32_t lower,std::int32_t upper) noexcept {
    if(raw<0 || raw>0x7f0000 || lower< -0x800000 || lower>0x7fffff ||
       upper< -0x800000 || upper>0x7fffff)return std::nullopt;
    const auto sum=std::int64_t(lower)*0x1000000+
        std::int64_t(upper-lower)*raw*2;
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({sum,0})[0];
}
// P53F62..P53F6E internal-clock rate setter. sampleRateScale is original Y44
// (loader4F05A for44.1k/4F05E for48k); ratio is retained Y53F82 before the
// setter resets it to its firmware unity word. Return value is Y53EBF/EC1/EC3.
// Reciprocal outputs EBD/EC4 are outside the quantise clock dependency graph.
inline std::optional<std::int32_t> internalMusicalRate(
    std::int32_t coordinate,std::int32_t sampleRateScale,
    std::int32_t ratio) noexcept {
    for(auto word:{coordinate,sampleRateScale,ratio})
        if(word< -0x800000 || word>0x7fffff)return std::nullopt;
    const auto scaled=dsp_lab::runtime::floorShiftClampI64x2<24,24>(
        {std::int64_t(coordinate)*sampleRateScale*256,0})[0];
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>(
        {std::int64_t(scaled)*ratio*4,0})[0];
}

// P5586E..P55884 updates the scale only AFTER the current clock service.
// Its graph inputs are X5413B and Y2A. They are dynamic scheduler words;
// callers must not replace the retained scale with the startup value1023.
inline std::optional<std::int32_t> nextMusicalScale(
    std::int32_t current,std::int32_t graphTarget,std::int32_t graphSpan) noexcept {
    for(auto word:{current,graphTarget,graphSpan})
        if(word< -0x800000 || word>0x7fffff)return std::nullopt;
    const auto target=std::min(std::int64_t(graphTarget)-graphSpan,std::int64_t{1023});
    const auto next=current<=target?std::min(std::int64_t(current)+16,target):
                                    std::max(std::int64_t(current)-16,target);
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({next*0x1000000,0})[0];
}
// P514DE..P514E8 latches the negative part-counter's magnitude. This is a
// producer event distinct from clearing the latch after the musical service.
inline bool latchMusicalPrimary(MusicalProducerState& state,
                                 std::int32_t partCounter) noexcept {
    if(partCounter< -0x800000 || partCounter>0x7fffff)return false;
    state.primaryReset=partCounter>=0?0:
        dsp_lab::runtime::floorShiftClampI64x2<24,24>(
            {-std::int64_t(partCounter)*0x1000000,0})[0];
    return true;
}

// Original reset-secondary P5313A affects only this pair. In particular it
// does not clear pulse history, the primary reset, or the subdivision word.
inline void resetMusicalSecondary(MusicalProducerState& state) noexcept {
    state.secondaryPhase=0;state.secondaryReset=-65536;
}
// P55DF6/P5635F clear only the primary reset after the musical consumer.
inline void clearMusicalPrimary(MusicalProducerState& state) noexcept {
    state.primaryReset=0;
}

// P5319C then P53141, in their actual P53105 order. The caller owns the
// upstream P53ED0 phase/rate producer and service lifecycle. All signed inputs
// and state words must fit signed24; phaseLow must fit unsigned24. Invalid
// input is rejected without mutation. No allocation, implicit reset or time.
inline std::optional<MusicalClockWords> produceMusicalClock(
    MusicalProducerState& state,const MusicalProducerInput& input) noexcept {
    for(auto word:{input.phaseHigh,input.rateWord,input.scaleWord,input.unitWord,
                  input.transportWord,state.pulseHistory,state.secondaryPhase,
                  state.secondaryReset,state.subdivision,state.primaryReset})
        if(word< -0x800000 || word>0x7fffff)return std::nullopt;
    if(input.phaseLow>0xffffff)return std::nullopt;
    constexpr std::int64_t one=std::int64_t{1}<<24;
    const auto product=std::int64_t(input.rateWord)*input.scaleWord*2;
    // DSP fractional MPY followed by arithmetic ASR7, retaining low bits.
    const auto advanced=std::int64_t(input.phaseHigh)*one+input.phaseLow+
        product/128-(product%128<0);
    // P531A9 clears A1 bit22, preserving A0 and accumulator extension.
    const auto folded=dsp_lab::sign_extend(
        std::uint64_t(advanced)&((std::uint64_t{1}<<56)-1)&~(std::uint64_t{1}<<46),56)*2;
    const auto unit=std::int64_t(input.unitWord)*one;
    auto history=std::int64_t(state.pulseHistory)*one-unit;
    if(folded<history)history=folded;else history+=unit*2;
    const bool pulse=folded>=history;
    if(pulse)history=folded;else history-=unit;
    state.pulseHistory=dsp_lab::runtime::floorShiftClampI64x2<24,24>({history,0})[0];

    // P53141 condition codes follow TST X53EBA through the YB57 store:
    // negative transport stores-65536 and returns; a negative saved YB57 with
    // nonnegative transport instead enters the phase-alignment calculation.
    if(std::int64_t(state.secondaryPhase)+state.secondaryReset!=0 || input.transportWord!=0){
        if(input.transportWord<0)state.secondaryReset=-65536;
        else {
            if(state.secondaryReset>0){state.secondaryPhase=0;state.secondaryReset=0;}
            if(state.secondaryReset==-65536)state.secondaryReset=-131072;
            if(state.secondaryReset!=0){
                const auto high=dsp_lab::runtime::floorShiftClampI64x2<24,24>({advanced,0})[0];
                const auto multiple=std::int64_t(0xaaaab)*high*2;
                const auto fraction=std::uint64_t(multiple)&0xffffff;
                // AND7 tests the high word of this original multiplication.
                const auto quotient=std::uint64_t(multiple)>>24;
                if((quotient&7)==0){state.secondaryReset=dsp_lab::runtime::floorShiftClampI64x2<24,24>(
                        {-std::int64_t(state.secondaryReset)*one,0})[0];
                    state.secondaryPhase=state.secondaryReset;}
                state.subdivision=std::int32_t((fraction*24)>>24);
            }
        }
    }
    return MusicalClockWords{pulse?input.unitWord:0,state.primaryReset,state.secondaryPhase};
}
// Compose the verified internal-clock dependency chain in P53105 order.
// Tempo setters update phase.nominalRate without clearing either state object.
// Call nextMusicalScale AFTER this function and before the next service.
inline std::optional<MusicalClockWords> advanceAndProduceMusicalClock(
    MusicalPhaseState& phase,MusicalProducerState& producer,
    std::int32_t retainedScale,std::int32_t unitWord,
    std::int32_t transportWord) noexcept {
    auto nextPhase=phase;auto nextProducer=producer;
    if(!advanceMusicalPhase(nextPhase))return std::nullopt;
    const auto high=std::int32_t(dsp_lab::sign_extend(
        (std::uint64_t(nextPhase.tracked)>>24)&0xffffff,24));
    const auto output=produceMusicalClock(nextProducer,{high,
        std::uint32_t(std::uint64_t(nextPhase.tracked)&0xffffff),
        nextPhase.rateWord,retainedScale,unitWord,transportWord});
    if(!output)return std::nullopt;
    phase=nextPhase;producer=nextProducer;return output;
}
} // namespace virion::ti2_control_smooth

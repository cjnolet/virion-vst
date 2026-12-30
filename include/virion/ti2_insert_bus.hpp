#pragma once
#include "ti2_character_graph.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <algorithm>
#include <dsp_lab/words.hpp>
#include <array>
#include <cstddef>
#include <cstdint>

namespace virion::ti2::insert_bus {
namespace shared=dsp_lab::runtime;
// Original P10D2 ring geometry. X54139 plus Y27 is reduced modulo 0x600;
// the destination is Y memory, which is already a signed24 word per sample.
constexpr std::size_t ringFrames=0x600;
using Ring=std::array<std::int32_t,ringFrames>;
using InsertVector=std::array<std::int32_t,64>;
struct VoiceHistory { std::int32_t previousTarget=-8388608; };

enum class Status { applied,invalidInput };

// P10CC/P10D2 composition, with caller-owned original words and scheduling.
// target and fade are the words at the voice gain pointer and X1F86. This is
// not an API for normalized native audio. Each voice accumulates separately;
// postponing its MACR/memory transfer until after a floating sum changes audio.
// History and the ring are mutated only after all arguments are validated.
// Input holds exactly frames contiguous source words in storage distinct from
// the ring (the caller has applied its original source offset). No allocation,
// latency, reset or clock policy. Ring offset is the already reduced X54139+Y27.
inline Status accumulateVoice(Ring& ring,std::size_t ringOffset,
                              const std::int32_t* input,std::size_t frames,
                              std::int32_t target,std::int32_t fade,
                              unsigned gainShift,VoiceHistory& history) noexcept {
    using character::sampleWord;
    if(!input || !frames || frames>512 || ringOffset>=ringFrames || gainShift>9 ||
       !sampleWord(target)||!sampleWord(fade)||!sampleWord(history.previousTarget))
        return Status::invalidInput;
    for(std::size_t i=0;i<frames;++i)
        if(!sampleWord(input[i])||!sampleWord(ring[(ringOffset+i)%ringFrames]))
            return Status::invalidInput;
    const auto coefficient=shared::roundShiftEvenClampI64x2<23,25,
        shared::IntegerTransferBackend::portable>({std::int64_t(target)*fade,0})[0];
    const auto initial=history.previousTarget==-8388608?coefficient:history.previousTarget;
    constexpr std::int64_t accumulatorUnit=std::int64_t{1}<<24;
    auto current=-std::int64_t(initial)*accumulatorUnit;
    const auto firstIncrement=(std::int64_t(initial)-coefficient)*(std::int64_t{1}<<(24-gainShift));
    const auto laterIncrement=std::int64_t(shared::floorShiftClampI64x2<24,24>({firstIncrement,0})[0])*accumulatorUnit;
    // The MPYR accumulator retains +1.0 for (-1)*(-1); only its history
    // memory transfer limits that endpoint. NEG/ramp computation uses the
    // retained accumulator, not the limited history word.
    history.previousTarget=std::clamp(coefficient,-8388608,8388607);
    for(std::size_t i=0;i<frames;++i) {
        const auto negativeGain=shared::floorShiftClampI64x2<24,24>({current,0})[0];
        auto& destination=ring[(ringOffset+i)%ringFrames];
        // The original constant-gain path P1107..P1137 carries its source
        // prefetch across the ring split. A one-word first span has no paired
        // prefetch: P1126 consequently reuses input[0] on the wrapped span.
        const auto sourceIndex=(initial==coefficient && ringOffset==ringFrames-1 && i)?i-1:i;
        const auto accumulator=std::int64_t(destination)*(std::int64_t{1}<<23)-
                               std::int64_t(input[sourceIndex])*negativeGain;
        destination=shared::roundShiftEvenClampI64x2<23,24,
            shared::IntegerTransferBackend::portable>({accumulator,0})[0];
        // ADD wraps the actual 56-bit accumulator before its next limiting
        // transfer. Longer vectors can cross this boundary.
        current=dsp_lab::sign_extend(
            std::uint64_t(current+(i==0?firstIncrement:laterIncrement))&0xffffffffffffffULL,56);
    }
    return Status::applied;
}
// P5CC0E's observed 64-word global copy, followed by source clear. The main
// graph supplies X54139 on a 64-word boundary; this function does not infer an
// epoch or advance that caller-owned cursor. Output is original X-bus words.
inline Status takeInsertVector(Ring& ring,std::size_t offset,InsertVector& output) noexcept {
    if(offset%output.size() || offset>ringFrames-output.size())return Status::invalidInput;
    for(std::size_t i=0;i<output.size();++i)
        if(!character::sampleWord(ring[offset+i]))return Status::invalidInput;
    for(std::size_t i=0;i<output.size();++i){output[i]=ring[offset+i];ring[offset+i]=0;}
    return Status::applied;
}
} // namespace virion::ti2::insert_bus

#pragma once
#include "ti2_envelope_tables.hpp"
#include "ti2_lfo_word_source.hpp"
namespace virion::ti2 {
// Continuous Saw VALUE at an explicit original signed24 phase. Optional V6
// resource only; old resources remain unavailable, never a guessed inverse.
// No clock/phase mapping or automatic Engine activation is supplied here.
inline std::optional<lfo_words::Result> envelopeSawAtGivenPhase(
    const EnvelopeTables& tables,std::int32_t phase,unsigned rawContour) noexcept {
    if(!tables.hasLfoExponential||!tables.hasLfoSawInverse||rawContour>127)return {};
    const auto raw=std::int32_t(rawContour*65536);
    const auto contour=raw<0x7e0000?raw:std::min(0x7fffff,2*raw-0x7e0000);
    return lfo_words::sawAtGivenPhase(phase,contour,tables.lfoExponential,tables.lfoSawInverse);
}
}

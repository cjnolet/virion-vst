#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <dsp_lab/runtime_fixed_filters.hpp>

namespace virion::ti2_phaser_words {
namespace shared = dsp_lab::runtime;
using Vector = std::array<std::int32_t, 64>;
using Coefficients = shared::FixedSecondOrder24Q22Coefficients;
using HighpassCoefficients = shared::FixedFirstOrder24Q22Coefficients;
using HighpassState = shared::FixedFirstOrder24Q22State;
struct ChannelState {
    std::array<shared::FixedSecondOrder24Q22State, 6> sections{};
    void reset() noexcept { for (auto& section : sections) section.reset(); }
};

// All words (including histories and Q22 coefficients) are signed24, unchecked.
// Caller supplies the LIVE signed feedback word, not a raw UI parameter. HP is
// an independent boundary: positive applies the supplied coefficients; skip
// retains both the vector and HP history. One history per channel. No reset,
// coefficient design, rate, clock or resource policy is inferred here.
inline void highpass(Vector& input, std::int32_t liveFeedback,
                     const HighpassCoefficients& coefficients,
                     HighpassState& state) noexcept {
    if (liveFeedback > 0)
        for (auto& word : input)
            word = shared::fixedFirstOrder24Q22Floor(word, coefficients, state);
}

// One sample transition with an explicit first-in-vector flag; stages in
// [1,6], unchecked. Each
// section accepts its explicit five-tuple (the original observed vectors use
// the same tuple in every active section). Histories are newest first, caller
// owned and independent across channels. Inactive histories remain untouched.
// Input/output may alias. Dry/wet/feedback are original signed24 words, not
// normalized gains. Terminal WET output, before the join, drives feedback.
// No allocation, float, hidden cadence/reset, smoothing or added sample delay.
inline std::int32_t step(std::int32_t x, bool firstInVector,
                         const std::array<Coefficients, 6>& coefficients,
                         std::size_t stages, std::int32_t dry, std::int32_t wet,
                         std::int32_t feedback, ChannelState& state) noexcept {
    const auto terminal = state.sections[stages - 1].output1;
    // A = x*2^22 + 2*feedback*terminal, |A| < 2^48.
    const auto a = std::int64_t(x) * (std::int64_t{1} << 22)
                 + 2 * std::int64_t(feedback) * terminal;
    std::int32_t value;
    if (firstInVector) {
        // Original R24, arithmetic halve, then >>23 transfer.
        value = shared::roundShiftEvenClampI64x2<24, 24,
            shared::IntegerTransferBackend::portable>({a, 0})[0];
    } else {
        // R23 then arithmetic halve is NOT nearest-even at shift24.
        // Rounded quotient fits signed32; do not clamp it to signed24 yet.
        const auto rounded = shared::roundShiftEvenClampI64x2<23, 32,
            shared::IntegerTransferBackend::portable>({a, 0})[0];
        value = shared::floorShiftClampI64x2<1, 24>({rounded, 0})[0];
    }
    for (std::size_t s = 0; s < stages; ++s)
        value = shared::fixedSecondOrder24Q22(value, coefficients[s], state.sections[s]);
    const auto join = std::int64_t(dry) * x + std::int64_t(wet) * value;
    return shared::floorShiftClampI64x2<21, 24>({join, 0})[0];
}

// Exactly 64 steps; caller explicitly chooses every vector boundary. The
// scalar step above also supports a caller's existing cadence without buffering.
inline void process(const Vector& input, Vector& output,
                    const std::array<Coefficients, 6>& coefficients,
                    std::size_t stages, std::int32_t dry, std::int32_t wet,
                    std::int32_t feedback, ChannelState& state) noexcept {
    for (std::size_t n = 0; n < input.size(); ++n)
        output[n] = step(input[n], n == 0, coefficients, stages, dry, wet, feedback, state);
}
} // namespace virion::ti2_phaser_words

#pragma once
#include "ti2_phaser_tables.hpp"
#include "ti2_phaser_control_words.hpp"

namespace virion::ti2_phaser {
namespace words = ti2_phaser_words;
namespace control = ti2_phaser_control_words;

// Virion-specific composition of separately qualified original word boundaries.
// NOT a lifecycle policy. The owner explicitly admits every stereo64 vector,
// supplies phase/reset boundaries and retains the immutable resource lifetime.
// No allocation, conversion to/from float, host clock, inferred note activity,
// Mix-based retirement, buffering, lookahead or synchronization is supplied.
struct State {
    std::int32_t phase = 0;
    std::array<words::ChannelState, 2> channels{};
    std::array<words::HighpassState, 2> highpass{};
    void reset(std::int32_t phaseWord = 0) noexcept {
        phase = phaseWord;
        for (auto& channel : channels) channel.reset();
        for (auto& hp : highpass) hp.reset();
    }
};
struct VectorPlan {
    std::array<std::array<words::Coefficients, 6>, 2> coefficients{};
    words::HighpassCoefficients highpass{};
    words::ControlWords controls{};
    std::int32_t liveFeedback = 0;
};
struct LiveWords {
    std::int32_t frequency, depth, feedback;
};
inline bool eligible(bool imported, bool expanded, bool research,
                     double rate, const words::Tables* tables) noexcept {
    return tables && imported && !expanded && !research && rate == 48000.0;
}
// On false, neither plan nor phase changes. 'admitted' is a caller's decision,
// NOT inferred from raw Mix, nonzero signal or note activity. In particular an
// allocated, matrix-controlled rawMix0 vector is not necessarily dormant.
inline bool beginVector(const words::Tables* tables, bool admitted,
                        const words::RawControls& raw, const LiveWords& live,
                        State& state, VectorPlan& plan) noexcept {
    if (!tables || !admitted) return false;
    const auto c = tables->controls(raw);
    const auto valid = [](std::int32_t x) {return x >= -8388608 && x <= 8388607;};
    if (!c || !valid(live.frequency) || !valid(live.depth) || !valid(live.feedback))
        return false;
    control::WaveformTable waveform{};
    for (unsigned i=0; i<waveform.size(); ++i) waveform[i] = *tables->waveformWord(i);
    auto phase = state.phase;
    const auto tick = control::advanceFree48k(phase, c->rateIncrement,
                                             live.frequency, live.depth, waveform);
    words::CoefficientResult left, right;
    if (!tables->coefficients(tick.effective.left56,c->spread,left) ||
        !tables->coefficients(tick.effective.right56,c->spread,right)) return false;
    VectorPlan next;
    next.controls = *c; next.liveFeedback = live.feedback;
    next.highpass = tables->highpassCoefficients();
    next.coefficients[0].fill(left.coefficients);
    next.coefficients[1].fill(right.coefficients);
    plan = next; state.phase = phase;
    return true;
}
inline bool beginVector(const words::Tables* tables, bool admitted,
                        const words::RawControls& raw,
                        State& state, VectorPlan& plan) noexcept {
    if (!tables) return false;
    const auto c = tables->controls(raw);
    return c && beginVector(tables,admitted,raw,
        {c->frequency,c->depth,c->feedback},state,plan);
}
// index must be0..63. The caller owns cadence across callback splits. LIVE
// positive feedback guards HP; skip retains its histories. Stored feedback
// independently drives the section recurrence. Both channels have own states.
inline std::array<std::int32_t,2> step(std::array<std::int32_t,2> input,
                                      unsigned index, const VectorPlan& plan,
                                      State& state) noexcept {
    for (unsigned ch=0; ch<2; ++ch) {
        auto value=input[ch];
        if (plan.liveFeedback > 0)
            value=words::shared::fixedFirstOrder24Q22Floor(value,plan.highpass,state.highpass[ch]);
        input[ch]=words::step(value,index==0,plan.coefficients[ch],plan.controls.sections,
            plan.controls.dry,plan.controls.wet,plan.controls.feedback,state.channels[ch]);
    }
    return input;
}
inline void process(const std::array<words::Vector,2>& input,
                    std::array<words::Vector,2>& output,
                    const VectorPlan& plan, State& state) noexcept {
    for (unsigned n=0;n<64;++n) {
        const auto value=step({input[0][n],input[1][n]},n,plan,state);
        output[0][n]=value[0]; output[1][n]=value[1];
    }
}
} // namespace virion::ti2_phaser

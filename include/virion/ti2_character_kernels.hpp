#pragma once
#include <dsp_lab/runtime_fixed_filters.hpp>
#include <cstddef>
#include <cstdint>

namespace virion::ti2::character {
namespace shared=dsp_lab::runtime;
using FirstOrderCoefficients=shared::FixedFirstOrder24Q22Coefficients;
using FirstOrderState=shared::FixedFirstOrder24Q22State;
using BiquadCoefficients=shared::FixedSecondOrder24Q22Coefficients;
using BiquadState=shared::FixedSecondOrder24Q22State;

inline std::int32_t firstOrder(std::int32_t input,const FirstOrderCoefficients& c,
                               FirstOrderState& state) noexcept {
    return shared::fixedFirstOrder24Q22(input,c,state);
}
inline std::int32_t biquad(std::int32_t input,const BiquadCoefficients& c,
                          BiquadState& state) noexcept {
    return shared::fixedSecondOrder24Q22(input,c,state);
}

// Original scaled-biquad six-word persistence includes the preceding vector's
// b1/b2 words. These are coefficient histories, never extra audio samples.
struct ScaledBiquadState {
    BiquadState history{};
    std::int32_t previousB1=0,previousB2=0;
    void reset() noexcept {history.reset();previousB1=previousB2=0;}
};

// TI2 P59725: explicit caller-owned even-vector schedule, size>=2 and
// index<size. Coefficients must remain unchanged throughout that vector.
// First/last samples round nearest-even; interior samples floor. First two
// samples consume the retained feedforward coefficients before current ones
// take over. The original intermediate ASR5/ASL5 drops only bits below the
// subsequent floor transfer, so the shared complete-sum floor is identical.
// Arbitrary callback splits are valid if index and state are preserved. No
// buffering, float bridge, coefficient design, hidden clock or added latency.
inline std::int32_t scaledBiquad(std::int32_t input,const BiquadCoefficients& c,
                                ScaledBiquadState& state,std::size_t index,
                                std::size_t size) noexcept {
    auto effective=c;
    if(index==0)effective.b1=state.previousB1;
    if(index<2)effective.b2=state.previousB2;
    const auto output=(index==0 || index+1==size)
        ?shared::fixedSecondOrder24Q22ShiftedFeedforward<5,shared::FixedFilterRounding::nearestEven>(input,effective,state.history)
        :shared::fixedSecondOrder24Q22ShiftedFeedforward<5,shared::FixedFilterRounding::floor>(input,effective,state.history);
    if(index+1==size){state.previousB1=c.b1;state.previousB2=c.b2;}
    return output;
}
} // namespace virion::ti2::character

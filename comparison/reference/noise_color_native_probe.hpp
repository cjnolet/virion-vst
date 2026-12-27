#pragma once
// Research-only TI Noise Color word adapter. No original data or control tables.
// Coefficients are the actual post-preamble Q23 gain/feedback words. The caller
// owns the TI block-start seed and sample clock; this function advances one word.
#include "virion/ti2_filter.hpp"
#include <dsp_lab/runtime_filters.hpp>
#include <cmath>

namespace virion::ti2::research {
struct NoiseColorHistory { std::int32_t input=0,output=0; };
inline std::int32_t noiseColorWord(std::int32_t input,std::int32_t gain,
                                 std::int32_t feedback,bool low,NoiseColorHistory& history) {
    constexpr double Q23=8388608.;
    const double b=2*double(gain)/Q23;
    const double value=dsp_lab::runtime::biquadValue<dsp_lab::runtime::BiquadArithmetic::sequential>(
        input/Q23,b,low?b:-b,0.,-2*double(feedback)/Q23,0.,
        history.input/Q23,0.,history.output/Q23,0.);
    // Original S1 data-word transfer: signed24 floor and saturation, not an
    // output-level limiter. Dyadic products/sums fit exactly in double here.
    const auto output=filterWord(std::llround(value*140737488355328.));
    history={input,output};return output;
}
}

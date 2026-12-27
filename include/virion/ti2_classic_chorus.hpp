#pragma once

#include "ti2_envelope_tables.hpp"

namespace virion::ti2 {
// P:$50C66 and $1B4 use a piecewise-linear equal-power control with
// a neutral center and the usual expanded upper endpoint.
inline std::array<double, 2> classicChorusMix(double mix) {
    constexpr double center = 0x5a7efa / 8388608.0;
    const double raw = mix * 127.0;
    const double coordinate = (raw >= 126.0 ? 2.0 * raw - 126.0 : raw) / 64.0 - 1.0;
    if (coordinate < 0.0)
        return {center - (1.0 - center) * coordinate, center + center * coordinate};
    return {center - center * coordinate, center + (1.0 - center) * coordinate};
}

// Free Classic Chorus rate (P:$50C7A, $4F669, $2F1). The two lookup MACs
// use the unexpanded Y0, and the 64-sample phase step truncates rateWord/2.
inline double classicChorusRateHz(const std::array<std::int32_t, 37>& decay,
                                  unsigned raw, double sampleRate) {
    const auto input = ((127u - std::min(raw, 127u)) * 15u + 128u) * 4096u;
    const auto curve = interpolateEnvelopeWord(decay, input + input / 8u);
    const std::int64_t rateScale = sampleRate == 44100.0 ? 0x4406f7 : 0x3e8000;
    const auto rateWord = std::int64_t(curve) * 40 * rateScale / 8388608;
    return double(rateWord / 2) * sampleRate / (64.0 * 16777216.0);
}
} // namespace virion::ti2

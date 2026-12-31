#pragma once

#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace virion::ti2::filter_lfo_gain {

constexpr std::int32_t scale = 0x800000;
constexpr std::int64_t unit = std::int64_t{1} << 24;

inline std::int32_t depthWord(int depth) noexcept {
    const auto magnitude = std::abs(std::clamp(depth, -64, 63));
    const auto coefficient = (magnitude + std::min(16, magnitude)) * 65536;
    return depth < 0 ? -coefficient : coefficient;
}

// P0B56 target for the ordinary bipolar LFO receiver. The original vector
// ramp and different envelope-source coordinate are outside this portable receiver.
inline std::int32_t target(const std::array<std::int32_t, 33>& curve,
                           std::int32_t bipolar, std::int32_t depth) noexcept {
    const auto transfer = [](std::int64_t accumulator) {
        return dsp_lab::runtime::floorShiftClampI64x2<24, 24>({accumulator, 0})[0];
    };
    if (depth == 0) return scale - 1;
    const auto positive = std::clamp(bipolar + scale / 2, 0, scale - 1);
    const auto unipolar = depth < 0 ? scale - 1 - positive : positive;
    const auto magnitude = std::abs(depth);
    const auto product = 2LL * unipolar * magnitude;
    const auto expanded = transfer(product + 2LL * transfer(product) * (65536 + 512));
    const auto coordinate = 64LL * expanded;
    const auto i = static_cast<unsigned>(coordinate >> 24);
    const auto fraction = static_cast<std::int32_t>((coordinate & 0xffffff) >> 1);
    const auto shaped = dsp_lab::runtime::interpolateSigned24Accumulator(curve[i], curve[i + 1], fraction);
    const auto gain = dsp_lab::runtime::detail::floorShiftI64<1>(shaped) +
        static_cast<std::int64_t>(expanded) * (unit / 2) +
        static_cast<std::int64_t>(scale / 2 - 1 - magnitude) * unit;
    return transfer(std::max<std::int64_t>(0, 2LL * gain));
}

inline double offset(const std::array<std::int32_t, 33>& curve, double normalizedLfo, std::int32_t depth) noexcept {
    const auto bipolar = static_cast<std::int32_t>(
        std::floor(std::clamp(normalizedLfo, -1., 1.) * (scale / 2 - 0.5)));
    return target(curve, bipolar, depth) / static_cast<double>(scale) - 1.;
}

} // namespace virion::ti2::filter_lfo_gain

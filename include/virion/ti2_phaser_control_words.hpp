#pragma once
#include <array>
#include <cstdint>
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>

namespace virion::ti2_phaser_control_words {
using WaveformTable = std::array<std::int32_t, 10>;
struct Coordinates {
    std::int64_t left56;
    std::int64_t right56;
};
struct Tick {
    std::int64_t lfo56;
    Coordinates effective;
};

// Original TI2 channel setup, before the separate coefficient-generator clock
// correction/clamp. Inputs: original signed A56 and live signed24 F/D words.
// Outputs: signed A56 coordinates, NOT raw controls or normalized floats. The
// right path discards the left low tail before adding its 0x020000 offset.
inline Coordinates effectiveCoordinates(std::int64_t lfo56, std::int32_t frequency,
                                        std::int32_t depth) noexcept {
    namespace rt = dsp_lab::runtime;
    const auto shifted = rt::floorShiftClampI64x2<24, 24>({
        lfo56 + std::int64_t{0x400000} * 0x1000000, 0})[0];
    const auto left = std::int64_t(frequency) * 0x1000000
                    + 2 * std::int64_t(shifted) * depth;
    const auto rightWord = rt::floorShiftClampI64x2<24, 24>({left, 0})[0];
    return {left, (std::int64_t(rightWord) + 0x020000) * 0x1000000};
}

// One CALLER-ADMITTED stereo64-vector tick, qualified original 48k FREE branch
// only: X43=0x040000, clock=4, callback334, fixed shape=0x400000, no offset.
// Caller owns signed24 phase, increment (authenticated positive78..2240000),
// live signed24 F/D and immutable signed24 table. Preconditions unchecked.
// The table is the caller's original10-word callback table; no private resource
// is embedded. No initialization/reset, admission, sync, sample clock, resource
// policy, control interpolation, allocation, float ingress or Engine scheduling.
inline Tick advanceFree48k(std::int32_t& phase, std::int32_t increment,
                           std::int32_t frequency, std::int32_t depth,
                           const WaveformTable& table) noexcept {
    namespace rt = dsp_lab::runtime;
    const auto delta = rt::floorShiftClampI64x2<1, 24>({increment, 0})[0];
    phase = static_cast<std::int32_t>(dsp_lab::sign_extend(
        (static_cast<std::uint64_t>(phase) + static_cast<std::uint64_t>(delta))
        & 0xffffff, 24));
    constexpr std::int64_t unit = 0x1000000;
    constexpr std::int64_t center = 0x400000 * unit;
    const auto u56 = std::int64_t(phase) * 0x800000 + center;
    std::int64_t lfo56 = 0; // Exact-center original equal branch.
    if (u56 != center) {
        const bool below = u56 < center;
        // Negate the FULL accumulator before transfer: odd positive phases
        // differ by one word if the transfer is done before the fold.
        const auto folded = below ? u56 : 0x800000 * unit - u56;
        const auto v = rt::floorShiftClampI64x2<24, 24>({folded, 0})[0];
        const std::int64_t coordinate = 2 * std::int64_t(below ? 0x3fffff : 0x400000) * 16;
        const auto index = static_cast<std::size_t>(coordinate / unit);
        const auto fraction = (coordinate % unit) / 2;
        const auto interpolation = std::int64_t(table[index]) * unit
            + 2 * (std::int64_t(table[index + 1]) - table[index]) * fraction;
        const auto gain = rt::floorShiftClampI64x2<24, 24>({interpolation, 0})[0];
        const auto product = 2 * std::int64_t(gain) * v * 65536;
        const auto word = rt::floorShiftClampI64x2<24, 24>({product, 0})[0];
        lfo56 = (std::int64_t(word) - 0x400000) * unit;
    }
    return {lfo56, effectiveCoordinates(lfo56, frequency, depth)};
}
} // namespace virion::ti2_phaser_control_words

#pragma once

#include <cstdint>
#include <optional>

namespace virion::ti2_filterbank {

// Stored coordinates produced by the original TI2 Filter Bank receivers.
// These are words, not Hz/Q/wet fractions. In particular the original Mix and
// Shape receivers expand 127 to the positive signed24 rail; Frequency,
// Resonance and Slope retain 127*65536. Converting every axis through /127.0
// loses this distinction. Model-specific coefficient and audio consumers are
// separate and are not approximated by this adapter.
struct RawControls {
    unsigned type=0;
    unsigned mix=0;
    unsigned frequency=64;
    unsigned resonance=64;
    unsigned shapeLeft=64;
    unsigned shapeRight=64;
    unsigned slope=0;
};

struct StoredControls {
    std::int32_t type=0;
    std::int32_t mix=0;
    std::int32_t frequency=0;
    std::int32_t resonance=0;
    std::int32_t shapeLeft=0;
    std::int32_t shapeRight=0;
    std::int32_t slope=0;
};

// Exact receiver-body law for a signed24 Y0 coordinate, including fractional
// coordinates between seven-bit raw values. This specifies that body only;
// it does not claim the original automation producer supplies every word.
// The original ASL applies only at/above126*65536, before a saturating A move.
inline std::optional<std::int32_t> expandedReceiverWord(std::int32_t coordinate) noexcept {
    if(coordinate < -0x800000 || coordinate > 0x7fffff)return std::nullopt;
    if(coordinate<0x7e0000)return coordinate;
    const auto expanded=coordinate*2-0x7e0000;
    return expanded>0x7fffff?std::int32_t{0x7fffff}:expanded;
}

inline std::optional<StoredControls> storedControls(const RawControls& raw) noexcept {
    if(raw.type>11 || raw.mix>127 || raw.frequency>127 || raw.resonance>127 ||
       raw.shapeLeft>127 || raw.shapeRight>127 || raw.slope>127)
        return std::nullopt;
    const auto ordinary=[](unsigned value){return std::int32_t(value*65536u);};
    const auto endpoint=[&](unsigned value){return *expandedReceiverWord(ordinary(value));};
    return StoredControls{ordinary(raw.type),endpoint(raw.mix),ordinary(raw.frequency),
        ordinary(raw.resonance),endpoint(raw.shapeLeft),endpoint(raw.shapeRight),ordinary(raw.slope)};
}

// Original templates 5..11 contain no Mix receiver in their audio join. This
// describes model topology, not permission to admit an approximate processor.
inline constexpr bool isSeriesType(unsigned type) noexcept {return type>=5 && type<=11;}
inline constexpr bool usesMix(unsigned type) noexcept {return type>=1 && type<=4;}

} // namespace virion::ti2_filterbank

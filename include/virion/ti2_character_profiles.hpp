#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2::character {
// Topology only, recovered from the original TI2 fixed Character templates.
// These identifiers name distinct original kernels; they do not authorize
// substitution with a floating-point biquad or a generic tone approximation.
enum class Section : std::uint8_t { scaledBiquad, biquad, firstOrder };
struct FixedTopology {
    unsigned selector;
    unsigned sections;
    std::array<Section,3> chain;
    bool postGain;
};

// The fixed templates never read Character Amount or Tune. Each coefficient
// generator still depends on the original sample-rate state/tables. Runtime
// kernels, private coefficients and their initialization must be qualified
// separately before these descriptors can be used to process sound.
constexpr std::optional<FixedTopology> fixedTopology(unsigned selector) noexcept {
    using S=Section;
    switch(selector) {
    case 1:return FixedTopology{1,2,{{S::scaledBiquad,S::biquad,S::biquad}},false};
    case 2:return FixedTopology{2,2,{{S::scaledBiquad,S::firstOrder,S::firstOrder}},false};
    case 4:return FixedTopology{4,3,{{S::scaledBiquad,S::scaledBiquad,S::scaledBiquad}},false};
    case 5:return FixedTopology{5,3,{{S::scaledBiquad,S::scaledBiquad,S::firstOrder}},false};
    case 6:return FixedTopology{6,3,{{S::scaledBiquad,S::scaledBiquad,S::scaledBiquad}},true};
    default:return std::nullopt;
    }
}
} // namespace virion::ti2::character

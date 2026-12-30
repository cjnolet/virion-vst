#pragma once
#include <array>
#include <cstdint>

namespace virion::ti2::canonical_registers {
// TI2 canonical voice/scheduler call carrier. Fields represent the actual
// executing register words, not synthesized defaults. Value initialization
// alone does not establish a valid original entry context. Each owner states
// which returned scratch registers it qualifies; flags and stack state remain
// with their concrete caller and are deliberately absent from this carrier.
// R/M/N are stored unsigned24; data words are signed24; A/B are signed56 with
// 24 fractional bits. This value type owns no RAM, resources or executable code.
struct State {
 std::array<unsigned,8> r{},m{},n{};
 std::int32_t x0=0,x1=0,y0=0,y1=0;
 std::int64_t a=0,b=0;
};
} // namespace virion::ti2::canonical_registers

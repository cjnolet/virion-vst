#pragma once
#include <cstdint>
// Original EQ bytes are authoritative. Physical fields are legacy/display
// carriers, including the non-injective Low Frequency and capped Mid Frequency.
#define VIRION_TI_EQUALIZER_FIELDS(X) \
 X(bool, ti2EqualizerRawValid, false, 0, 1) \
 X(std::uint8_t, ti2EqLowGainRaw, 64, 0, 127) \
 X(std::uint8_t, ti2EqLowFrequencyRaw, 42, 0, 127) \
 X(std::uint8_t, ti2EqMidGainRaw, 64, 0, 127) \
 X(std::uint8_t, ti2EqMidFrequencyRaw, 72, 0, 127) \
 X(std::uint8_t, ti2EqMidQRaw, 61, 0, 127) \
 X(std::uint8_t, ti2EqHighGainRaw, 64, 0, 127) \
 X(std::uint8_t, ti2EqHighFrequencyRaw, 76, 0, 127)
namespace virion {
inline constexpr unsigned ti2EqualizerFieldCount=8;
}

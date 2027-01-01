#pragma once
#include <cstdint>
// Lossless original distortion coordinates. Keep the historical Quality pair
// first for older dense presets; the appended raw bank is separate from the
// former 1..4 oversampling carrier and the extended FX field group.
#define VIRION_TI_DISTORTION_FIELDS(X) \
 X(bool, ti2DistortionQualityValid, false, 0, 1) \
 X(std::uint8_t, ti2DistortionQualityRaw, 127, 0, 127) \
 X(bool, ti2DistortionRawValid, false, 0, 1) \
 X(std::uint8_t, ti2DistortionDriveRaw, 0, 0, 127) \
 X(std::uint8_t, ti2DistortionMixRaw, 0, 0, 127) \
 X(std::uint8_t, ti2DistortionTrebleRaw, 0, 0, 127) \
 X(std::uint8_t, ti2DistortionHighCutRaw, 127, 0, 127) \
 X(std::uint8_t, ti2DistortionToneRaw, 64, 0, 127)

namespace virion {
inline constexpr unsigned ti2DistortionFieldCount=8;
inline constexpr unsigned ti2DistortionLegacyFieldCount=2;
}

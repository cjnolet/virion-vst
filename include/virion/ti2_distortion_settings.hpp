#pragma once
#include <cstdint>
// Lossless original reducer Quality. Keep separate from the historical 1..4
// native oversampling selector and from the all-or-none extended FX group.
#define VIRION_TI_DISTORTION_FIELDS(X) \
 X(bool, ti2DistortionQualityValid, false, 0, 1) \
 X(std::uint8_t, ti2DistortionQualityRaw, 127, 0, 127)

namespace virion {
inline constexpr unsigned ti2DistortionFieldCount=2;
}

#pragma once
#include "ti2_matrix_target.hpp"
#include <algorithm>
#include <cmath>
#include <dsp_lab/words.hpp>
namespace virion::ti2 {
// Original source30's low-nine-masked Q23 publication reconstructed from the
// existing doubled native Arp Input carrier. Preserve the existing carrier for
// every other receiver. Static raw signed depth uses the recovered endpoint.
// The returned signed Q16 delta must travel as an integer: normalizing through
// 127 and multiplying back can change a half-axis tie under contraction.
inline std::int32_t arpPhaserFrequencyDeltaQ16(double nativeSource,int depth) noexcept {
    if(!std::isfinite(nativeSource))return 0;
    const auto supplied=std::clamp(std::llround(std::clamp(nativeSource,-2.,2.)*4194304.),-8388608LL,8388607LL);
    const auto source=std::int32_t(dsp_lab::sign_extend(std::uint32_t(supplied)&0xfffe00u,24));
    return dsp_lab::runtime::floorShiftClampI64x2<24,32>({2*std::int64_t(source)*matrixDepthWord(depth),0})[0];
}
} // namespace virion::ti2

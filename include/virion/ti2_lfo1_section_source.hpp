#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace virion::ti2 {
// P4F549 publishes the signed held-noise word after arithmetic ASR1.
// P1E7 then clears the bottom nine source bits before the assigned-LFO
// Matrix MAC. The source is Q23 half scale, not a normalized +/-1 LFO.
inline std::int32_t lfo1SampleHoldMatrixSourceWord(std::int32_t noiseQ23) noexcept {
 const auto bounded=std::clamp(noiseQ23,-8388608,8388607);
 const auto half=dsp_lab::runtime::floorShiftClampI64x2<1,24>({bounded,0})[0];
 return std::int32_t(dsp_lab::sign_extend(std::uint32_t(half)&0xfffe00u,24));
}
// Native held noise/depth coordinates are finite normalized signed values.
// Retain the explicit original Q23 word boundary before the source MAC;
// this does not replace the native noise history or original owner cadence.
inline std::int32_t assignedLfoNormalizedQ23Word(double value) noexcept {
 if(!std::isfinite(value))return 0;
 return std::int32_t(std::clamp(std::floor(value*8388608.),-8388608.,8388607.));
}
inline double lfo1SampleHoldSectionOffsetAtWords(std::int32_t noiseQ23,std::int32_t depthQ23) noexcept {
 const auto source=lfo1SampleHoldMatrixSourceWord(noiseQ23);
 const auto depth=std::clamp(depthQ23,-8388608,8388607);
 // Both factors are exact words. The product has <=46 significant bits,
 // so this power-of-two scaling retains the complete given-word MAC product.
 return double(std::int64_t(source)*depth)/70368744177664.;
}
inline double lfo1SampleHoldSectionOffset(double heldNoise,double depth) noexcept {
 return lfo1SampleHoldSectionOffsetAtWords(assignedLfoNormalizedQ23Word(heldNoise),
                                          assignedLfoNormalizedQ23Word(depth));
}
} // namespace virion::ti2

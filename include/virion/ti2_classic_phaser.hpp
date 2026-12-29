#pragma once
#include "ti2_oscillator_mix.hpp"
#include "ti2_filter.hpp"

namespace virion::ti2 {
// Original control-domain words, not a replacement for the Phaser processor.
// The dry coefficient is stored at quarter scale by P:$50B64-$50B72;
// the audio loop restores that headroom after its wet/dry accumulation.
inline std::array<int32_t,2> classicPhaserMixWords(unsigned raw) {
    constexpr int64_t unit=int64_t{1}<<24;
    constexpr int32_t center=0x5a7efa;
    const auto coordinate=oscillatorMixCoordinate(int32_t(std::min(raw,127u)*65536u));
    const auto drySlope=coordinate<0?center-8388608:-center;
    const auto wetSlope=coordinate<0?center:8388608-center;
    return {{filterWord(filterFloor(int64_t(center)*unit+2*int64_t(drySlope)*coordinate,4)),
             filterWord(int64_t(center)*unit+2*int64_t(wetSlope)*coordinate)}};
}
// A216 is a raw control coordinate, not a cutoff-Hz setter. A215 scales
// the remaining coordinate distance with the unexpanded depth input.
inline int32_t classicPhaserFrequencyWord(unsigned raw) {
    return int32_t(std::min(raw,127u)*65536u);
}
inline int32_t classicPhaserDepthWord(unsigned frequency,unsigned depth) {
    return filterWord(2*int64_t(0x7fffff-classicPhaserFrequencyWord(frequency))*
                      classicPhaserFrequencyWord(depth));
}
// A217 uses the ordinary bipolar setter, unlike the expanded Mix setter.
inline int32_t classicPhaserFeedbackWord(unsigned raw) {
    return filterWord(2*int64_t(int32_t(std::min(raw,127u)*131072u)-8388608)*0x780000);
}
inline int32_t classicPhaserSpreadWord(unsigned raw) {
    return filterWord(2*int64_t(0x800000-classicPhaserFrequencyWord(raw))*0x500000);
}
// P:$50A49-$50A86. The original Phaser table starts 64 words before the
// classic-filter feedback table; it must not be replaced by the latter's
// row zero. Caller supplies private original tables, never distributed here.
// cutoff is the already rate-corrected generator coordinate, 0..7935.
// spread is the stored signed24 A218 word, 0..0x500000.
inline std::array<int32_t,5> classicPhaserSection(const std::array<int32_t,352>& feedback,
                                                const std::array<int32_t,32>& frequency,
                                                unsigned cutoff,int32_t spread) {
    cutoff=std::min(cutoff,7935u);spread=std::clamp(spread,0,0x500000);
    constexpr int64_t unit=int64_t{1}<<24;
    const unsigned column=cutoff>>8,r=unsigned(spread)>>12,row=(r>>3)&0xfe0;
    const int64_t fraction=(cutoff&255u)<<15,spreadFraction=(r&255u)<<15;
    const unsigned base=row+column;
    int64_t a=int64_t(feedback[base])*unit+2*fraction*(feedback[base+1]-feedback[base]);
    const int64_t next=int64_t(feedback[base+32])*unit+2*fraction*(feedback[base+33]-feedback[base+32]);
    a+=2*spreadFraction*filterWord(next-a);a=-a;
    const auto curve=filterWord(int64_t(frequency[column])*unit+
        2*fraction*(frequency[column+1]-frequency[column]));
    const auto width=filterWord(int64_t{0x400000}*unit-a);
    const int64_t middle=2*int64_t(curve)*width;
    return {{filterWord(-a),filterWord(-middle),0x400000,filterWord(middle),filterWord(a)}};
}
} // namespace virion::ti2

#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2_filterbank {
// Original P59990 resonance/frequency surface and P5A6AA frequency curve.
// Setup-owned private tables; no captured coefficient contexts are embedded.
struct BiquadDenominatorTables {
    std::array<std::int32_t,26*129> resonance{};
    std::array<std::int32_t,129> frequency{};
    std::array<std::int32_t,2> rateWords{}; // original 44100 / 48000 contexts
};
struct BiquadDenominatorResult {std::int32_t f1=0,f2=0;};

// P595BD..P595F0, R4=0: all arguments are signed24 raw DSP words.
// Shape is stored for the later feedforward helpers, but cannot affect f1/f2.
// The caller supplies the original live Y43 rate word, not Hertz. No state,
// allocation, smoothing, update scheduling or latency is introduced here.
template<class Tables>inline std::optional<BiquadDenominatorResult> denominatorWith(
    std::int32_t frequency,std::int32_t resonance,std::int32_t shape,
    std::int32_t rateWord,const Tables& tables) noexcept {
    namespace rt=dsp_lab::runtime;
    const auto word=[](std::int32_t v){return v>=-0x800000&&v<=0x7fffff;};
    if(!word(frequency)||!word(resonance)||!word(shape)||!word(rateWord))return std::nullopt;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    const auto limited=rt::floorShiftClampI64x2<24,24>({(std::int64_t(frequency)+rateWord)*unit,0})[0];
    const auto f=std::max<std::int32_t>(0,limited);
    const auto r=std::clamp<std::int32_t>(resonance-0x100000,0,0x640000);
    // ASR16/18 create the coordinates. LSL changes A1/B1 ONLY; the
    // following full56 ASR preserves floor(address), halving low24 to Q23.
    const auto fi=unsigned(f)/65536;
    const auto ff=std::int64_t(unsigned(f)%65536)*128;
    const auto ri=unsigned(r)/262144;
    const auto rf=std::int64_t(unsigned(r)%262144)*32;
    const auto interpolate=[&](std::int32_t a,std::int32_t b,std::int64_t fraction){
        return rt::roundShiftEvenClampI64x2<24,24>({std::int64_t(a)*unit+
            2*fraction*(std::int64_t(b)-a),0})[0];
    };
    const auto at=ri*129+fi;
    const auto low=interpolate(tables.resonance[at],tables.resonance[at+1],ff);
    const auto high=rf?interpolate(tables.resonance[at+129],tables.resonance[at+130],ff):low;
    const auto f2=interpolate(low,high,rf);
    const auto curve=interpolate(tables.frequency[fi],tables.frequency[fi+1],ff);
    const auto f1=rt::roundShiftEvenClampI64x2<24,24>({2*(std::int64_t(0x400000)-f2)*curve,0})[0];
    return BiquadDenominatorResult{f1,f2};
}
inline std::optional<BiquadDenominatorResult> denominator(
    std::int32_t frequency,std::int32_t resonance,std::int32_t shape,
    std::int32_t rateWord,const BiquadDenominatorTables& tables) noexcept {
    return denominatorWith(frequency,resonance,shape,rateWord,tables);
}
} // namespace virion::ti2_filterbank

#pragma once
#include <dsp_lab/runtime_fixed_filters.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2_filterbank {
using XFadeCoefficients=dsp_lab::runtime::FixedSecondOrder24Q22Coefficients;
using XFadeHistory=dsp_lab::runtime::FixedSecondOrder24Q22State;
using XFadeStereo=std::array<std::int32_t,2>;
// Values written by a successful coefficient visit, never a second DSP owner.
struct CoefficientWrites {std::int32_t shapeY34=0;XFadeCoefficients row{};};

// Original P57943/P57995/P579E1/P57A33 graphs. The names "1 Pole" and
// "2 Pole" both instantiate ONE P5969B second-order section per channel.
// The control graph supplies a common coefficient row to every section.
constexpr unsigned xfadeSections(unsigned selector) noexcept {
    return selector==5 || selector==6?1:selector==7?2:selector==8?3:0;
}

// Callable audio portion of the instantiated graph, in original signed24
// sample/coefficient words. Construction clears precisely the four histories
// allocated by each P59690 initializer. Coefficient updates retain histories.
// Caller owns original vector/control cadence, bus conversion and lifecycle.
// This deliberately does NOT design coefficients from knobs or synthesize a
// float scaling convention. Mix and ShapeRight have no ports in these graphs.
class XFadeGraph final {
public:
    bool construct(unsigned selector,const XFadeCoefficients& coefficients) noexcept {
        if(!xfadeSections(selector)||!valid(coefficients))return false;
        selector_=selector;coefficients_=coefficients;
        for(auto& stage:history_)for(auto& channel:stage)channel.reset();
        return true;
    }
    bool coefficients(const XFadeCoefficients& next) noexcept {
        if(!selector_||!valid(next))return false;
        coefficients_=next;return true;
    }
    std::optional<XFadeStereo> step(XFadeStereo input) noexcept {
        if(!selector_||!word(input[0])||!word(input[1]))return std::nullopt;
        for(unsigned stage=0;stage<xfadeSections(selector_);++stage)
            for(unsigned channel=0;channel<2;++channel)
                input[channel]=dsp_lab::runtime::fixedSecondOrder24Q22(
                    input[channel],coefficients_,history_[stage][channel]);
        return input;
    }
    const auto& histories()const noexcept{return history_;}
    unsigned selector()const noexcept{return selector_;}
    static constexpr bool word(std::int32_t v)noexcept{return v>=-0x800000 && v<=0x7fffff;}
    static bool valid(const XFadeCoefficients& c)noexcept {
        return word(c.b0)&&word(c.b1)&&word(c.b2)&&word(c.f1)&&word(c.f2);
    }
private:
    unsigned selector_=0;
    XFadeCoefficients coefficients_{};
    std::array<std::array<XFadeHistory,2>,3> history_{};
};

// Exact numerator mixer P59674 after the original denominator generator.
// Inputs are its three original basis weights and Y3B/Y3C feedback words.
// Accumulators retain fractions until each indicated original transfer;
// this is not a sum of individually rounded floating-point biquads.
inline std::optional<XFadeCoefficients> xfadeNumerator(
    std::array<std::int32_t,3> weights,std::int32_t f1,std::int32_t f2) noexcept {
    for(auto v:weights)if(!XFadeGraph::word(v))return std::nullopt;
    // VariSlope cooldown stages can generate positive feedback2. Preserve
    // the original full56 ASL8/add/sub transfers before signed24 publication.
    if(!XFadeGraph::word(f1)||!XFadeGraph::word(f2))return std::nullopt;
    namespace rt=dsp_lab::runtime;
    constexpr std::int64_t half=0x400000;
    const auto a0=std::int64_t(weights[0])*(half-f2-f1);
    const auto b0=std::int64_t(weights[2])*(half-f2+f1);
    // MPY/MAC double every product, so the first two ASRs are exact.
    const auto middle=rt::floorShiftClampI64x2<24,24>({a0-b0,0})[0];
    const auto sum=a0+b0;
    const auto sumHalf=sum/2-std::int64_t(sum<0 && sum%2!=0);
    const auto wrap=[](std::int64_t value){return dsp_lab::sign_extend(std::uint64_t(value)&0xffffffffffffffULL,56);};
    const auto band=wrap(std::int64_t(weights[1])*(half+f2)*512);
    const auto first=rt::floorShiftClampI64x2<24,24>({wrap(sumHalf+band),0})[0];
    const auto last=rt::floorShiftClampI64x2<24,24>({wrap(sumHalf-band),0})[0];
    return XFadeCoefficients{std::int32_t(first),std::int32_t(middle),std::int32_t(last),f1,f2};
}
} // namespace virion::ti2_filterbank

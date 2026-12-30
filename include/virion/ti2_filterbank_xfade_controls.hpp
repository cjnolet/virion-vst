#pragma once
#include "ti2_filterbank_controls.hpp"
#include "ti2_filterbank_xfade.hpp"
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <cstdlib>
#include <istream>

namespace virion::ti2_filterbank {
// Private original lookup values, loaded at setup. No firmware data is built
// into the plugin. Index32 in attenuation represents original Y:P5A75F.
struct XFadeControlTables {
    std::int32_t frequencyBias=0,shapeGain=0,denominatorShape=0,slopeScale=0;
    std::array<std::int32_t,4> slopeGain{};
    std::int32_t weightScale=0;
    std::array<std::int32_t,65> attenuation{};
    std::array<std::int32_t,34> morph{};
    std::array<std::array<std::int32_t,3>,3> onePoleShape{};
    bool valid()const noexcept {
        if(!XFadeGraph::word(frequencyBias)||slopeScale<=0||slopeScale>0x400000||
           shapeGain<=0||!XFadeGraph::word(shapeGain)||!XFadeGraph::word(denominatorShape)||
           weightScale<=0||weightScale>0x200000)return false;
        for(auto x:slopeGain)if(x<=0||!XFadeGraph::word(x))return false;
        for(auto x:attenuation)if(!XFadeGraph::word(x))return false;
        for(auto x:morph)if(!XFadeGraph::word(x))return false;
        for(auto row:onePoleShape)for(auto x:row)if(!XFadeGraph::word(x))return false;
        return true;
    }
};
struct XFadeControlResult {
    std::int32_t frequency=0,slope=0,denominatorShape=0;
    std::array<std::int32_t,3> weights{}; // low, band, high
};

inline std::optional<XFadeControlResult> xfadeControls(
    const StoredControls& raw,const XFadeControlTables& table)noexcept {
    namespace rt=dsp_lab::runtime;
    if(!table.valid()||raw.type%65536||!xfadeSections(unsigned(raw.type/65536))||
       raw.frequency<0||raw.frequency>0x7fffff||raw.slope<0||raw.slope>0x7fffff||
       raw.shapeLeft<0||raw.shapeLeft>0x7fffff)return std::nullopt;
    constexpr std::int64_t unit=std::int64_t{1}<<24,half=0x400000;
    const unsigned selector=unsigned(raw.type/65536);
    XFadeControlResult result;
    result.frequency=rt::floorShiftClampI64x2<24,24>({(std::int64_t(raw.frequency)+table.frequencyBias)*unit,0})[0];
    // P5AB4F: original signed immediate FA0000, two distinct word transfers.
    const auto temporary=rt::floorShiftClampI64x2<24,24>({-393216*unit+
        2*std::int64_t(raw.slope)*table.slopeScale,0})[0];
    result.slope=rt::floorShiftClampI64x2<24,24>({half*unit+2*std::int64_t(temporary)*table.slopeGain[selector-5],0})[0];
    result.denominatorShape=table.denominatorShape;
    std::array<std::int32_t,3> shape{};
    if(selector==5) {
        // P5BA4C's length2 piecewise tables, including LSL-A1/ASR fraction.
        const std::int64_t coordinate=4*std::int64_t(raw.shapeLeft);
        const auto index=unsigned(coordinate/unit);
        const auto fraction=(std::uint64_t(coordinate)&0xffffffu)>>1;
        if(index>=2)return std::nullopt;
        for(unsigned axis=0;axis<3;++axis) {
            const auto& row=table.onePoleShape[axis];
            shape[axis]=rt::floorShiftClampI64x2<24,24>({std::int64_t(row[index])*unit+
                2*std::int64_t(fraction)*(std::int64_t(row[index+1])-row[index]),0})[0];
        }
    }else {
        // P5BB95's center-distance pair; the table spans32 intervals.
        const auto distance=std::min<std::int64_t>(0x7fffff,2*std::abs(half-raw.shapeLeft));
        const std::array<std::int64_t,2> coordinates{{32*unit-64*distance,64*distance}};
        std::array<std::int32_t,2> gain{};
        for(unsigned axis=0;axis<2;++axis) {
            const auto coordinate=coordinates[axis];const auto index=unsigned(coordinate/unit);
            const auto fraction=(std::uint64_t(coordinate)&0xffffffu)>>1;
            const auto interpolated=std::int64_t(table.morph[index])*unit+
                2*std::int64_t(fraction)*(std::int64_t(table.morph[index+1])-table.morph[index]);
            const auto word=rt::floorShiftClampI64x2<24,24>({interpolated,0})[0];
            gain[axis]=rt::floorShiftClampI64x2<24,24>({2*std::int64_t(word)*table.shapeGain,0})[0];
        }
        shape={raw.shapeLeft>half?0:gain[1],raw.shapeLeft<half?0:gain[1],gain[0]};
    }
    // Template shape order is low, high, band. P5ABAA attenuates low/high,
    // P5ABDA attenuates band with a distinct coordinate and output scale.
    for(unsigned axis=0;axis<3;++axis) {
        std::int64_t coordinate=2*std::int64_t(table.weightScale)*(half-result.slope);
        if(axis==2)coordinate+=(std::int64_t(result.slope)-half)*unit;
        // ASR16 before the branch clamps and before table-base addition.
        const auto shifted=coordinate/65536-std::int64_t(coordinate<0&&coordinate%65536!=0);
        coordinate=axis==2?std::max<std::int64_t>(0,shifted):std::min<std::int64_t>(0,shifted);
        const auto integral=coordinate/unit-std::int64_t(coordinate<0&&coordinate%unit!=0);
        const auto index=std::int64_t(32)+integral;
        if(index<0||index>=64)return std::nullopt;
        const auto fraction=(std::uint64_t(coordinate)&0xffffffu)>>1;
        const auto interpolated=std::int64_t(table.attenuation[std::size_t(index)])*unit+
            2*std::int64_t(fraction)*(std::int64_t(table.attenuation[std::size_t(index+1)])-table.attenuation[std::size_t(index)]);
        const auto coefficient=rt::floorShiftClampI64x2<24,24>({interpolated,0})[0];
        const auto product=2*std::int64_t(shape[axis])*(std::int64_t(coefficient)+0x4000)*(axis==2?1:512);
        result.weights[axis==0?0:axis==1?2:1]=rt::floorShiftClampI64x2<24,24>({product,0})[0];
    }
    return result;
}
} // namespace virion::ti2_filterbank

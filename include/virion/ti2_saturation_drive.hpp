#pragma once
#include "virion/ti2_filter.hpp"

namespace virion::ti2 {
// TI2 digital-saturation control law. The unsigned Oscillator Volume
// carrier is Q16, bounded to the original positive signed-word domain. Preserve
// fractional modulation through the nine-node pre/post gain interpolation.
// No source evaluation, histories, coefficient application or clocks live here.
inline HardVoiceSaturationDrive voiceSaturationDriveAtControl(
    const FilterTables& tables,unsigned mode,int32_t rawQ16) noexcept {
    if(mode<1 || mode>6)return {};
    const auto& post=mode<=3?tables.softerOutputGain[mode-1]:
        mode==4?tables.hardOutputGain:mode==5?tables.digitalOutputGain:tables.shaperOutputGain;
    constexpr int64_t span=8*65536;
    const auto raw=std::clamp(rawQ16,0,0x7fffff);
    const auto coordinate=std::max(raw-0x400000,0);
    const auto index=std::size_t(coordinate/span);
    const auto fraction=int64_t(coordinate)%span;
    const auto lookup=[&](const std::array<int32_t,9>& nodes) {
        return int32_t(filterFloor(span*nodes[index]+
            fraction*(int64_t(nodes[index+1])-nodes[index]),span));
    };
    return {lookup(tables.hardInputGain),lookup(post)};
}
// Rectifier Q16 producer preserves integral controls and the recovered
// fractional control-prefix law, including the raw126/127 expansion.
inline RectifierVoiceSaturationDrive rectifierVoiceSaturationDriveQ16(
    std::int64_t rawQ16) noexcept {
    const auto bounded=std::clamp<std::int64_t>(rawQ16,0,0x7fffff);
    if((bounded&65535)==0)
        return rectifierVoiceSaturationDrive(unsigned(bounded/65536));
    const auto adapted=bounded+std::max<std::int64_t>(bounded-126*65536,0);
    const auto depth=std::max<std::int64_t>(adapted-64*65536,0);
    constexpr std::int64_t transferUnit=std::int64_t{1}<<24;
    return {filterWord((64*65536+depth)*transferUnit),
            filterWord((128*65536-4*depth)*transferUnit)};
}
} // namespace virion::ti2

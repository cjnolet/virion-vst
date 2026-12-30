#pragma once
#include "ti2_envelope_tables.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <optional>

namespace virion::ti2 {
enum class ChannelVolumeStatus { nativeAuthored, originalCoefficientLaw, missingResource, invalidResource };

// Original P:$233 -> $1B9/$1A8, used by Channel Volume and Patch Volume.
// Input is the unexpanded nonnegative controller Q16 word. The original
// receiver transfers the expanded saturated high word before constructing the table
// address. Keep the lookup's complete accumulator until its caller transfers
// it to a signed24 word. The private sustain table is not embedded here.
inline std::optional<std::int64_t> channelVolumeAccumulator(const EnvelopeTables& tables,
                                                           std::int32_t rawQ16) noexcept {
    if(rawQ16<0 || rawQ16>0x7fffff)return std::nullopt;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    const auto coordinate=std::uint32_t(std::min(std::int64_t{0x7fffff},std::int64_t(rawQ16)*66052/65536));
    const auto index=coordinate>>18;
    const auto fraction=coordinate&0x3ffffu;
    return std::int64_t(tables.sustain[index])*unit+
           std::int64_t(fraction)*64*(tables.sustain[index+1]-tables.sustain[index]);
}
inline std::optional<std::int32_t> channelVolumeWordAtControl(const EnvelopeTables& tables,
                                                            std::int32_t rawQ16) noexcept {
    const auto value=channelVolumeAccumulator(tables,rawQ16);
    if(!value)return std::nullopt;
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({*value,0})[0];
}
inline std::int32_t channelVolumeWord(const EnvelopeTables& tables,unsigned raw) noexcept {
    return *channelVolumeWordAtControl(tables,std::int32_t(std::min(raw,127u)*65536));
}
// Compatibility bridge: the existing native bus is normalized to CC7=127.
// This ratio uses original coefficient words without fitting audio; it is NOT
// the original complete part-gain/sample processing or lifecycle contract.
// A missing/degenerate resource is unavailable, never a guessed volume taper.
inline std::optional<double> channelVolumeGainAtControl(const EnvelopeTables& tables,
                                                       std::int32_t rawQ16) noexcept {
    const auto value=channelVolumeWordAtControl(tables,rawQ16);
    const auto full=channelVolumeWord(tables,127);
    if(!value || full<=0)return std::nullopt;
    return double(*value)/full;
}

// Exact static P:$504B8-$504D7 coefficient composition. The last two input
// names retain their firmware field offsets: their full controller ownership
// is independent of recovering this arithmetic. No native gain calibration or
// float input bridge is included in this original-word boundary.
struct PartVolumeControls {
    std::int32_t channelVolumeQ16=0x7f0000,patchVolumeQ16=0x7f0000;
    std::int32_t field2aQ16=0x7f0000,field29Q16=0x7f0000;
    bool modeBit22=false;
};
struct PartVolumeTrace {
    std::int32_t channel,patch,channelPatch,field2a,with2a,field29,with29,beforeFinal,output;
};
inline std::optional<PartVolumeTrace> partVolumeTrace(const EnvelopeTables& tables,
                                                    PartVolumeControls input) noexcept {
    const auto channel=channelVolumeWordAtControl(tables,input.channelVolumeQ16);
    const auto patch=channelVolumeWordAtControl(tables,input.patchVolumeQ16);
    const auto a=channelVolumeAccumulator(tables,input.field2aQ16);
    const auto b=channelVolumeAccumulator(tables,input.field29Q16);
    if(!channel || !patch || !a || !b)return std::nullopt;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    const auto ca=std::min(std::int64_t{0x7fffff},std::int64_t(input.field2aQ16)*66052/65536);
    const auto cb=std::min(std::int64_t{0x7fffff},std::int64_t(input.field29Q16)*66052/65536);
    // P:$244 adds half the expanded control to half the lookup accumulator.
    const auto aWord=dsp_lab::runtime::floorShiftClampI64x2<25,24>({*a+ca*unit,0})[0];
    const auto bWord=dsp_lab::runtime::floorShiftClampI64x2<25,24>({*b+cb*unit,0})[0];
    const auto channelPatch=dsp_lab::runtime::floorShiftClampI64x2<23,24>({std::int64_t(*channel)* *patch,0})[0];
    const auto with2a=dsp_lab::runtime::floorShiftClampI64x2<23,24>({std::int64_t(channelPatch)*aWord,0})[0];
    const auto with29=dsp_lab::runtime::floorShiftClampI64x2<23,24>({std::int64_t(with2a)*bWord,0})[0];
    const auto beforeFinal=input.modeBit22?with29:
        dsp_lab::runtime::floorShiftClampI64x2<23,24>({std::int64_t(with29)*0x5a7efa,0})[0];
    const auto output=dsp_lab::runtime::floorShiftClampI64x2<23,24>({std::int64_t(beforeFinal)*0x5a7efa,0})[0];
    return PartVolumeTrace{*channel,*patch,channelPatch,aWord,with2a,bWord,with29,beforeFinal,output};
}
inline std::optional<std::int32_t> partVolumeWord(const EnvelopeTables& tables,
                                                PartVolumeControls input) noexcept {
    const auto trace=partVolumeTrace(tables,input);
    return trace?std::optional<std::int32_t>{trace->output}:std::nullopt;
}
} // namespace virion::ti2

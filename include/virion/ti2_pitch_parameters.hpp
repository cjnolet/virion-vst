#pragma once
#include "patch.hpp"

namespace virion::ti2::pitch_parameters {
enum class Axis : unsigned { coarse1, coarse2, fine, transpose, unisonDetune, panorama, unisonSpread, coarse3 };
inline constexpr std::array<unsigned,8> ordinals{{20,25,26,93,505,10,506,171}};

inline unsigned migratedByte(double value,unsigned fallback) noexcept {
    return std::isfinite(value) ? unsigned(std::clamp(std::round(value),0.,127.)) : fallback;
}

// Physical carriers are read only while migrating an explicitly legacy Patch.
// Once native coordinates exist, neither transpose nor a rounded host display
// may be used to infer the independently authored original coarse byte.
inline unsigned parameter(const Patch& patch,Axis axis) noexcept {
    switch(axis) {
    case Axis::coarse1: case Axis::coarse2: {
        const unsigned source=axis==Axis::coarse2;
        return patch.ti2PitchControls ? patch.ti2CoarseRaw[source] :
            migratedByte(64.+(source ? patch.oscillator2Semitones : patch.oscillator1Semitones),64);
    }
    case Axis::fine:
        return patch.ti2PitchControls ? patch.ti2FineRaw : migratedByte(patch.detuneCents*1.27,0);
    case Axis::transpose: return patch.ti2PitchControls ? patch.ti2TransposeRaw : 64;
    case Axis::unisonDetune:
        return patch.ti2PitchControls ? patch.ti2UnisonDetuneRaw : migratedByte(patch.unisonDetuneCents*1.27,0);
    case Axis::panorama:
        return patch.ti2UnisonMix ? patch.ti2PanRaw : migratedByte(64.+64.*patch.pan,64);
    case Axis::unisonSpread:
        return patch.ti2UnisonMix ? patch.ti2UnisonSpreadRaw : migratedByte(127.*patch.unisonStereoSpread,127);
    case Axis::coarse3:
        if(patch.ti2PitchControls && patch.ti2OriginalParameters.present)
            return patch.ti2OriginalParameters.values[171];
        return migratedByte(64.+patch.oscillator3Semitones-
            (patch.ti2PitchControls ? int(patch.ti2TransposeRaw)-64 : 0),64);
    }
    return 0;
}

inline void migratePitch(Patch& patch) noexcept {
    if(patch.ti2PitchControls)return;
    const auto first=parameter(patch,Axis::coarse1),second=parameter(patch,Axis::coarse2);
    const auto fine=parameter(patch,Axis::fine),detune=parameter(patch,Axis::unisonDetune);
    patch.ti2CoarseRaw={{std::uint8_t(first),std::uint8_t(second)}};
    patch.ti2FineRaw=std::uint8_t(fine);
    patch.ti2UnisonDetuneRaw=std::uint8_t(detune);
    patch.ti2TransposeRaw=64;
    patch.ti2PitchControls=true;
}

inline bool setParameter(Patch& patch,Axis axis,unsigned raw) noexcept {
    const unsigned index=unsigned(axis);
    if(index>=ordinals.size() || raw>127)return false;
    if(axis==Axis::panorama || axis==Axis::unisonSpread) {
        const auto pan=parameter(patch,Axis::panorama),spread=parameter(patch,Axis::unisonSpread);
        patch.ti2PanRaw=std::uint8_t(pan);
        patch.ti2UnisonSpreadRaw=std::uint8_t(spread);
        patch.ti2UnisonMix=true;
    }
    const auto third=parameter(patch,Axis::coarse3);
    migratePitch(patch);
    const int previousTranspose=int(patch.ti2TransposeRaw)-64;
    switch(axis) {
    case Axis::coarse1: patch.ti2CoarseRaw[0]=std::uint8_t(raw); break;
    case Axis::coarse2: patch.ti2CoarseRaw[1]=std::uint8_t(raw); break;
    case Axis::fine: patch.ti2FineRaw=std::uint8_t(raw); break;
    case Axis::transpose: patch.ti2TransposeRaw=std::uint8_t(raw); break;
    case Axis::unisonDetune: patch.ti2UnisonDetuneRaw=std::uint8_t(raw); break;
    case Axis::panorama: patch.ti2PanRaw=std::uint8_t(raw); break;
    case Axis::unisonSpread: patch.ti2UnisonSpreadRaw=std::uint8_t(raw); break;
    case Axis::coarse3: patch.oscillator3Semitones=int(raw)-64+previousTranspose; break;
    }
    // Keep old serialized/display fields coherent with the native receiver
    // inputs. These conversions do not define the processor's pitch/pan laws.
    const int transpose=int(patch.ti2TransposeRaw)-64;
    if(axis==Axis::transpose)patch.oscillator3Semitones=int(third)-64+transpose;
    patch.oscillator1Semitones=int(patch.ti2CoarseRaw[0])-64+transpose;
    patch.oscillator2Semitones=int(patch.ti2CoarseRaw[1])-64+transpose;
    patch.detuneCents=100.*patch.ti2FineRaw/127.;
    patch.unisonDetuneCents=100.*patch.ti2UnisonDetuneRaw/127.;
    if(patch.ti2UnisonMix) {
        patch.pan=(int(patch.ti2PanRaw)-64)/64.;
        patch.unisonStereoSpread=patch.ti2UnisonSpreadRaw/127.;
    }
    patch.ti2OriginalParameters.write(ordinals[index],raw);
    return true;
}
} // namespace virion::ti2::pitch_parameters

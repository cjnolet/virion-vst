#pragma once
#include "patch.hpp"

namespace virion::ti2_phaser {
// Order matches the recovered processor's RawControls. Original Single bytes
// remain authoritative; physical fields are migration/display carriers only.
inline constexpr std::array<unsigned,7> parameterOrdinals{{216,215,218,214,213,217,212}};
inline unsigned parameter(const EffectsSettings& input,unsigned axis) noexcept {
    if(axis>=7)return 0;
    const auto fx=sanitized(input);
    if(fx.ti2PhaserRawValid && !(axis==0 && fx.ti2PhaserFrequencyEdited)) {
        const std::array<unsigned,7> raw{{fx.ti2PhaserFrequencyRaw,fx.ti2PhaserDepthRaw,
            fx.ti2PhaserSpreadRaw,fx.ti2PhaserRateRaw,fx.ti2PhaserMixRaw,
            fx.ti2PhaserFeedbackRaw,fx.ti2PhaserStageRaw}};
        return raw[axis];
    }
    const std::array<double,7> carrier{{12.7*std::log2(fx.phaserFrequencyHz/20.),
        fx.phaserDepth*127.,fx.phaserSpread*127.,
        std::log(fx.phaserRateHz/.01)/std::log(2000.)*127.,
        fx.phaserMix*127.,fx.phaserFeedback/.95*64.+64.,double(fx.phaserStages)-1.}};
    return unsigned(std::clamp(std::llround(carrier[axis]),0LL,axis==6?5LL:127LL));
}
inline bool setParameter(EffectsSettings& fx,unsigned axis,unsigned raw) noexcept {
    if(axis>=7 || raw>(axis==6?5u:127u))return false;
    std::array<unsigned,7> values{};
    for(unsigned i=0;i<7;++i)values[i]=parameter(fx,i);
    values[axis]=raw;
    fx.ti2PhaserRawValid=true;fx.ti2PhaserFrequencyEdited=false;
    fx.ti2PhaserFrequencyRaw=std::uint8_t(values[0]);fx.ti2PhaserDepthRaw=std::uint8_t(values[1]);
    fx.ti2PhaserSpreadRaw=std::uint8_t(values[2]);fx.ti2PhaserRateRaw=std::uint8_t(values[3]);
    fx.ti2PhaserMixRaw=std::uint8_t(values[4]);fx.ti2PhaserFeedbackRaw=std::uint8_t(values[5]);
    fx.ti2PhaserStageRaw=std::uint8_t(values[6]);
    fx.phaserFrequencyHz=std::min(18000.,20.*std::exp2(10.*values[0]/127.));
    fx.phaserDepth=values[1]/127.;fx.phaserSpread=values[2]/127.;
    fx.phaserRateHz=.01*std::pow(2000.,values[3]/127.);fx.phaserMix=values[4]/127.;
    fx.phaserFeedback=.95*(int(values[5])-64)/64.;fx.phaserStages=std::uint8_t(values[6]+1);
    return true;
}
inline bool setParameter(Patch& patch,unsigned axis,unsigned raw) noexcept {
    const bool migrateFrequency=patch.effects.ti2PhaserFrequencyEdited;
    if(!setParameter(patch.effects,axis,raw))return false;
    patch.ti2OriginalParameters.write(parameterOrdinals[axis],raw);
    if(migrateFrequency && axis!=0)
        patch.ti2OriginalParameters.write(216,patch.effects.ti2PhaserFrequencyRaw);
    return true;
}
// A fresh dry effect needs no tables. Also admit possible live Mix receivers,
// including zero-base assignments that can become wet without a patch change.
inline bool required(const Patch& patch) noexcept {
    if(!patch.effects.ti2PhaserRawValid)return false;
    if(parameter(patch.effects,4)>0)return true;
    const auto& ti=patch.tiModulation;
    if(ti.enabled) {
        for(auto id:ti.softDestinations)if(id==94)return true;
        for(unsigned i=0;i<2;++i)if(ti.lfos[i].destination==102)return true;
    }
    if(usesTIMatrix(patch))for(const auto& slot:ti.slots)if(slot.source)
            for(auto id:slot.destinations)if(id==102)return true;
    return false;
}
} // namespace virion::ti2_phaser

#pragma once
#include "patch.hpp"

namespace virion::ti2::character {
inline constexpr std::array<unsigned,2> parameterOrdinals{{225,226}};
inline unsigned parameter(const EffectsSettings& fx,unsigned axis)noexcept {
    if(axis>1)return 0;
    if(fx.ti2CharacterRawValid)return axis?fx.ti2CharacterTuneRaw:fx.ti2CharacterAmountRaw;
    const auto safe=sanitized(fx);
    return unsigned(std::clamp(std::llround(axis?127.*std::log(safe.characterTuneHz/20.)/std::log(50.):
                                          127.*safe.characterAmount),0LL,127LL));
}
inline bool setParameters(EffectsSettings& fx,unsigned amount,unsigned tune)noexcept {
    if(amount>127||tune>127)return false;
    fx.ti2CharacterRawValid=true;
    fx.ti2CharacterAmountRaw=std::uint8_t(amount);fx.ti2CharacterTuneRaw=std::uint8_t(tune);
    // Display/old-state carriers only. The word processor reads the raw bytes.
    fx.characterAmount=amount/127.;fx.characterTuneHz=20.*std::pow(50.,tune/127.);
    return true;
}
inline bool setParameter(Patch& patch,unsigned axis,unsigned raw)noexcept {
    if(axis>1||raw>127)return false;
    const bool migrating=!patch.effects.ti2CharacterRawValid;
    auto amount=parameter(patch.effects,0),tune=parameter(patch.effects,1);
    (axis?tune:amount)=raw;
    if(!setParameters(patch.effects,amount,tune))return false;
    if(migrating||axis==0)patch.ti2OriginalParameters.write(225,amount);
    if(migrating||axis==1)patch.ti2OriginalParameters.write(226,tune);
    return true;
}
inline bool analogBoostRequired(const EffectsSettings& fx)noexcept {
    return fx.ti2CharacterRawValid&&fx.characterType==0&&fx.ti2CharacterAmountRaw!=0;
}
} // namespace virion::ti2::character

#pragma once
#include "patch.hpp"
#include <limits>

namespace virion::ti2::equalizer {
inline constexpr std::array<unsigned,7> parameterOrdinals{{223,173,220,221,222,224,174}};
inline constexpr std::array<unsigned,64> lowFrequencyLabels{{
    32,33,35,36,38,40,41,43,45,47,49,51,53,56,58,61,
    63,66,69,72,75,78,82,85,89,93,97,101,105,110,114,119,
    124,130,135,141,147,153,160,167,174,182,189,198,206,215,224,234,
    244,254,265,277,288,301,314,327,341,356,371,387,404,421,439,458}};
inline double gainDisplay(unsigned raw)noexcept {
    raw=std::min(raw,127u);return .25*(int(raw==127?128:raw)-64);
}
inline double lowFrequencyDisplay(unsigned raw)noexcept{return lowFrequencyLabels[std::min(raw,127u)/2];}
inline double display(unsigned axis,unsigned raw)noexcept {
    if(axis==0||axis==2||axis==5)return gainDisplay(raw);
    if(axis==1)return lowFrequencyDisplay(raw);
    if(axis==3)return std::min(20000.,20.*std::exp2(10.*raw/127.));
    if(axis==4)return .1*std::pow(120.,raw/127.);
    return axis==6?1000.*std::pow(20.,raw/127.):0.;
}
inline unsigned parameter(const EffectsSettings& fx,unsigned axis)noexcept {
    if(axis>=7)return 0;
    if(fx.ti2EqualizerRawValid) {
        const std::array<unsigned,7> raw{{fx.ti2EqLowGainRaw,fx.ti2EqLowFrequencyRaw,
            fx.ti2EqMidGainRaw,fx.ti2EqMidFrequencyRaw,fx.ti2EqMidQRaw,fx.ti2EqHighGainRaw,fx.ti2EqHighFrequencyRaw}};
        return raw[axis];
    }
    const auto safe=sanitized(fx);
    const std::array<double,7> physical{{safe.eqLowGainDb,safe.eqLowFrequencyHz,safe.eqMidGainDb,
        safe.eqMidFrequencyHz,safe.eqMidQ,safe.eqHighGainDb,safe.eqHighFrequencyHz}};
    if(axis==1) {
        unsigned nearest=0;
        for(unsigned i=1;i<lowFrequencyLabels.size();++i)
            if(std::abs(physical[1]-lowFrequencyLabels[i])<std::abs(physical[1]-lowFrequencyLabels[nearest]))nearest=i;
        return nearest*2;
    }
    const auto value=physical[axis];
    const auto raw=(axis==0||axis==2||axis==5)?64.+4.*value:
        axis==3?12.7*std::log2(value/20.):axis==4?127.*std::log(value/.1)/std::log(120.):
        127.*std::log(value/1000.)/std::log(20.);
    return unsigned(std::clamp(std::llround(raw),0LL,127LL));
}
inline unsigned parameter(const Patch& patch,unsigned axis)noexcept {
    if(axis>=7)return 0;
    if(!patch.effects.ti2EqualizerRawValid && patch.ti2OriginalParameters.present) {
        const auto raw=patch.ti2OriginalParameters.values[parameterOrdinals[axis]];
        const std::array<double,7> carrier{{patch.effects.eqLowGainDb,patch.effects.eqLowFrequencyHz,
            patch.effects.eqMidGainDb,patch.effects.eqMidFrequencyHz,patch.effects.eqMidQ,
            patch.effects.eqHighGainDb,patch.effects.eqHighFrequencyHz}};
        // Old states may retain original provenance alongside newer portable
        // edits. Reuse a byte only when its carrier still agrees; a matching
        // Low Frequency pair keeps its exact odd/even source coordinate.
        const auto expected=display(axis,raw);
        if(std::isfinite(carrier[axis]) && std::abs(carrier[axis]-expected)<=
           8.*std::numeric_limits<float>::epsilon()*std::max(1.,std::abs(expected)))return raw;
    }
    return parameter(patch.effects,axis);
}
inline bool setParameters(EffectsSettings& fx,const std::array<unsigned,7>& raw)noexcept {
    for(auto value:raw)if(value>127)return false;
    fx.ti2EqualizerRawValid=true;
    fx.ti2EqLowGainRaw=std::uint8_t(raw[0]);fx.ti2EqLowFrequencyRaw=std::uint8_t(raw[1]);
    fx.ti2EqMidGainRaw=std::uint8_t(raw[2]);fx.ti2EqMidFrequencyRaw=std::uint8_t(raw[3]);
    fx.ti2EqMidQRaw=std::uint8_t(raw[4]);fx.ti2EqHighGainRaw=std::uint8_t(raw[5]);
    fx.ti2EqHighFrequencyRaw=std::uint8_t(raw[6]);
    fx.eqLowGainDb=display(0,raw[0]);fx.eqLowFrequencyHz=display(1,raw[1]);
    fx.eqMidGainDb=display(2,raw[2]);fx.eqMidFrequencyHz=display(3,raw[3]);
    fx.eqMidQ=display(4,raw[4]);fx.eqHighGainDb=display(5,raw[5]);fx.eqHighFrequencyHz=display(6,raw[6]);
    return true;
}
inline bool setParameter(Patch& patch,unsigned axis,unsigned raw)noexcept {
    if(axis>=7||raw>127)return false;
    const bool migrating=!patch.effects.ti2EqualizerRawValid;
    std::array<unsigned,7> values{};
    for(unsigned i=0;i<7;++i)values[i]=parameter(patch,i);
    values[axis]=raw;
    if(!setParameters(patch.effects,values))return false;
    for(unsigned i=0;i<7;++i)if(migrating||i==axis)patch.ti2OriginalParameters.write(parameterOrdinals[i],values[i]);
    return true;
}
inline constexpr unsigned lowBand=1u,midBand=2u,highBand=4u;
inline unsigned enabledBands(const EffectsSettings& fx)noexcept {
    // The original EQ has seven receivers, with64 as neutral gain. Virion's
    // former master/band switches are legacy state, never native receiver
    // inputs. In particular they cannot bypass resource admission, suppress
    // gain modulation, or retire the running original histories.
    if(fx.ti2EqualizerRawValid)return lowBand|midBand|highBand;
    if(!fx.eqEnabled)return 0;
    return (fx.eqLowEnabled?lowBand:0u)|(fx.eqMidEnabled?midBand:0u)|(fx.eqHighEnabled?highBand:0u);
}
inline unsigned processingParameter(const EffectsSettings& fx,unsigned axis)noexcept {
    const unsigned band=axis==0?lowBand:axis==2?midBand:axis==5?highBand:0u;
    return band && !(enabledBands(fx)&band)?64u:parameter(fx,axis);
}
inline bool wet(const EffectsSettings& fx)noexcept {
    return fx.ti2EqualizerRawValid &&
        (processingParameter(fx,0)!=64 || processingParameter(fx,2)!=64 || processingParameter(fx,5)!=64);
}
inline bool required(const Patch& patch)noexcept {
    if(!patch.effects.ti2EqualizerRawValid)return false;
    if(wet(patch.effects))return true;
    if(!(enabledBands(patch.effects)&midBand))return false;
    // Frequency and Q alone cannot wake a neutral EQ; Mid Gain can.
    if(patch.tiModulation.enabled) {
        for(auto target:patch.tiModulation.softDestinations)if(target==112)return true;
        for(unsigned lane=0;lane<2;++lane)if(patch.tiModulation.lfos[lane].destination==117)return true;
    }
    if(usesTIMatrix(patch))for(const auto& slot:patch.tiModulation.slots)if(slot.source)
        for(auto target:slot.destinations)if(target==117)return true;
    return false;
}
} // namespace virion::ti2::equalizer

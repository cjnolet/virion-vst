#pragma once
#include "patch.hpp"

namespace virion::ti2 {
inline constexpr std::array<unsigned,2> modulationEnvelopeSlopeOrdinals{{339,344}};
inline bool setModulationEnvelopeSlope(Patch& patch,unsigned envelope,unsigned raw) noexcept {
    if(envelope>=modulationEnvelopeSlopeOrdinals.size() || raw>127)return false;
    patch.modulationEnvelopeSlopes[envelope]=std::uint8_t(raw);
    patch.ti2OriginalParameters.write(modulationEnvelopeSlopeOrdinals[envelope],raw);
    return true;
}

inline unsigned amplitudeVelocityParameter(const Patch& patch) noexcept {
    if(patch.ti2AmplitudeVelocity)return patch.ti2AmplitudeVelocityDepth;
    const double raw=64.+64.*patch.amplitudeVelocityAmount;
    return std::isfinite(raw)?unsigned(std::clamp(std::round(raw),0.,127.)):64u;
}
inline bool setAmplitudeVelocityParameter(Patch& patch,unsigned raw) noexcept {
    if(raw>127)return false;
    patch.ti2AmplitudeVelocity=true;
    patch.ti2AmplitudeVelocityDepth=std::uint8_t(raw);
    patch.amplitudeVelocityAmount=(int(raw)-64)/64.;
    patch.ti2OriginalParameters.write(188,raw);
    return true;
}
// Original parameter coordinates. Seconds below are compatibility carriers for
// old state/readouts, never the control domain or the recovered timing law.
inline unsigned envelopeParameter(const Patch& patch,bool amplitude,unsigned stage) noexcept {
    if(stage>4)return 0;
    if(amplitude ? patch.ti2Amplitude : patch.ti2FilterEnvelope)
        return amplitude ? patch.ti2AmplitudeControls[stage] :
            stage==3 ? patch.filterEnvelopeSlope : patch.ti2FilterEnvelopeControls[stage];
    if(stage==3)return amplitude ? patch.ti2AmplitudeControls[3] : patch.filterEnvelopeSlope;
    const auto& settings=amplitude ? patch.amplitude : patch.filterEnvelope;
    const double carrier=stage==0 ? settings.attack : stage==1 ? settings.decay :
        stage==2 ? settings.sustain : settings.release;
    const double raw=stage==2 ? carrier*127. : std::log2(1.+std::max(0.,carrier)*1000.)*127./14.;
    return std::isfinite(raw) ? unsigned(std::clamp(std::round(raw),0.,127.)) : 0;
}
inline bool setEnvelopeParameter(Patch& patch,bool amplitude,unsigned stage,unsigned raw) noexcept {
    if(stage>4 || raw>127)return false;
    auto& controls=amplitude ? patch.ti2AmplitudeControls : patch.ti2FilterEnvelopeControls;
    // Convert the other stages once when entering native control mode from an
    // older portable patch; do not replace them with the default raw array.
    if(!(amplitude ? patch.ti2Amplitude : patch.ti2FilterEnvelope))
        for(unsigned i=0;i<5;++i)controls[i]=std::uint8_t(envelopeParameter(patch,amplitude,i));
    controls[stage]=std::uint8_t(raw);
    (amplitude ? patch.ti2Amplitude : patch.ti2FilterEnvelope)=true;
    if(!amplitude && stage==3)patch.filterEnvelopeSlope=std::uint8_t(raw);
    auto& settings=amplitude ? patch.amplitude : patch.filterEnvelope;
    const double carrier=stage==2 ? raw/127. : (std::exp2(14.*(raw/127.))-1.)*.001;
    if(stage==0)settings.attack=carrier;
    else if(stage==1)settings.decay=carrier;
    else if(stage==2)settings.sustain=carrier;
    else if(stage==4)settings.release=carrier;
    // Absent original provenance stays absent; never invent the other bytes.
    patch.ti2OriginalParameters.write((amplitude ? 59u : 54u)+stage,raw);
    return true;
}
} // namespace virion::ti2

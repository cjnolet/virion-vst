#pragma once
#include "../../../include/virion/engine.hpp"
#include <array>
#include <cmath>
#include <limits>

namespace virion_patch_complexity {

// The score describes estimated occupancy at the reference note duration.
// The note limit comes from the same capacity model used by the allocator.
struct Estimate {
    double relativeCost=1,capacityPercent=100;
    unsigned noteLimit=unsigned(virion::Engine::maxPolyphonicNotes),globalEffects=0;
};

// Estimate the time from a full-level note-off to the ordinary AMP retirement
// level. This uses the recovered release coefficient when the engine has its
// tables. The continuous ratio approximates the high-word recurrence; the
// mixer, other envelopes and live matrix edits do not enter this estimate.
inline double ampReleaseSeconds(const virion::Patch& patch,
                                const virion::ti2::EnvelopeTables* tables,
                                double sampleRate) noexcept {
    if (!tables || !patch.ti2Amplitude) return patch.amplitude.release;
    const auto parameters = virion::ti2::envelopeParameters(*tables,patch.ti2AmplitudeControls,
        sampleRate == 44100 ? 0x4406f7 : 0x3e8000);
    // Each 16-sample update adds twice the level times the Q24 coefficient
    // after shifting the coefficient left by two in the ordinary AMP stage.
    constexpr double coefficientScale = 2097152.0;
    const auto fraction = -double(parameters.release)/coefficientScale;
    if (fraction <= 0.) return std::numeric_limits<double>::infinity();
    const auto quietLevel = double(parameters.releaseRetirementLevel)/parameters.attackTarget;
    const auto updates = fraction >= 1. ? 1. : std::ceil(std::log(quietLevel)/std::log1p(-fraction));
    return (updates+1)*16/sampleRate;
}

// Settled, unmodulated module admission only. Shared FX are counted separately
// from per-note work, never multiplied by active voices or Unison. Live tails,
// modulated mixes, resources and scheduling require runtime measurements.
inline unsigned globalEffectCount(const virion::Patch& patch,bool researchModels=false,
                                  bool analogBoostReady=false) noexcept {
    using virion::Effects;
    unsigned mask=0;
    if(patch.tiModulation.enabled) {
        for(auto id:patch.tiModulation.softDestinations)mask|=Effects::tiLegacyModuleForSoftDestination(id);
        for(unsigned i=0;i<2;++i)mask|=Effects::tiLegacyModuleForMatrixDestination(patch.tiModulation.lfos[i].destination);
    }
    if(virion::usesTIMatrix(patch))
        for(const auto& slot:patch.tiModulation.slots)if(slot.source && slot.source<40)
            for(auto id:slot.destinations)mask|=Effects::tiLegacyModuleForMatrixDestination(id);
    const auto route=[&](unsigned id){return (mask&Effects::tiLegacyModuleForMatrixDestination(id))!=0;};
    const auto& fx=patch.effects;
    const bool extended=fx.expanded||researchModels;
    const bool original=patch.tiModulation.enabled&&!extended;
    const bool tiVariSlope=original&&fx.filterBankType==virion::ti2::bpVariSlopeType;
    const bool tiCarrierBank=original&&(fx.filterBankType==1 || fx.filterBankType==2);
    const bool tiCabinet=original&&fx.characterType==8&&(fx.distortionType==0 || fx.distortionType==20);
    const bool tiAnalogBoost=original&&analogBoostReady&&fx.characterType==0&&fx.characterAmount>=.5/127.;
    const double chorusMix=original&&fx.chorusType==6?fx.chorusSecondaryMix:fx.chorusMix;
    const std::array<bool,9> admitted{{
        fx.distortionEnabled&&fx.distortionType&&fx.distortionMix>0,
        fx.ti2CharacterRawValid&&fx.characterType==0?virion::ti2::character::analogBoostRequired(fx):
            (extended||tiCabinet||tiAnalogBoost)&&fx.characterEnabled&&(fx.characterType!=0||fx.characterAmount>0),
        fx.ti2EqualizerRawValid?virion::ti2::equalizer::wet(fx):
            fx.eqEnabled&&(std::abs(fx.eqLowGainDb)>1e-10||std::abs(fx.eqMidGainDb)>1e-10||std::abs(fx.eqHighGainDb)>1e-10),
        fx.filterBankEnabled&&fx.filterBankType&&(tiVariSlope||((extended||tiCarrierBank||route(78))&&fx.filterBankMix>0)),
        fx.chorusEnabled&&fx.chorusType&&chorusMix>0,
        fx.ti2PhaserRawValid?virion::ti2_phaser::parameter(fx,4)>0:
            (extended||route(102))&&fx.phaserEnabled&&fx.phaserMix>0,
        fx.delayEnabled&&(fx.delayType||fx.delayMode)&&fx.delayMix>0,
        fx.reverbEnabled&&fx.reverbMode&&fx.reverbMix>0,
        extended&&fx.atomizerEnabled&&fx.atomizerMode&&fx.atomizerMix>0
    }};
    unsigned count=0;
    for(const bool active:admitted)count+=active?1u:0u;
    return count;
}

inline unsigned noteLimit(virion::KeyMode keyMode,const virion::PolyphonyBudget& capacity,
                          bool adaptivePolyphony) noexcept {
    return virion::monophonic(keyMode)?1u:
        unsigned(adaptivePolyphony?virion::Engine::adaptiveNoteLimit(capacity):
            virion::Engine::hardSynthesisNoteLimit(capacity.unisonVoicesPerNote));
}

// Requires a sanitized patch. Global FX admission remains a separate fact;
// Access does not publish numeric per-effect capacity penalties to apply here.
inline Estimate estimate(const virion::Patch& patch,bool adaptivePolyphony,
                         bool researchModels=false,const virion::ti2::EnvelopeTables* tables=nullptr,
                         double sampleRate=48000,bool analogBoostReady=false) noexcept {
    const auto capacity=virion::estimatePolyphonyBudget(patch);
    // One second held is the reference. At that keying rate a polyphonic
    // patch with a one-second release occupies twice as much of the pool.
    constexpr double referenceNoteSeconds=1.;
    const double release=virion::monophonic(patch.keyMode)?0.:ampReleaseSeconds(patch,tables,sampleRate);
    const double score=std::min(128.,capacity.relativeComplexity()*(1.+release/referenceNoteSeconds));
    return {score,100/score,noteLimit(patch.keyMode,capacity,adaptivePolyphony),
            globalEffectCount(patch,researchModels,analogBoostReady&&sampleRate==48000.)};
}

} // namespace virion_patch_complexity

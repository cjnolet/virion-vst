#pragma once
#include "dsp.hpp"
#include "key_mode.hpp"
#include "ti_modulation.hpp"
#include "arp_settings.hpp"
#include "extended_effect_fields.hpp"
#include "ti2_phaser_settings.hpp"
#include "ti2_equalizer_settings.hpp"
#include "ti2_character_settings.hpp"
#include "ti2_distortion_settings.hpp"
#include "ti2_original_parameters.hpp"

namespace virion {
enum class FmMode { off, linear, exponential };
enum class SubWaveform { sine, square, triangle };
enum class Oscillator3Routing { legacy, off, slave, classic };
enum class UnisonCount { one = 1, two, three, four, five, six, seven, eight };
enum class FilterRouting { serial, parallel, serial6, split };
enum class MatrixMode { automatic, ti, native };
enum class ModSource { none, lfo1, lfo2, filterEnvelope, envelope1, envelope2,
                       velocity, key, modWheel, aftertouch, amplitudeEnvelope, arpeggiator };
enum class ModDestination { pitch, cutoff1, cutoff2, pulseWidth, oscillatorMix, amplitude, pan,
    wavetablePosition1, wavetablePosition2, wavetablePosition3, classicShape1, classicShape2, classicShape3, none };
inline constexpr bool hasNativeMatrixDestination(ModDestination destination) noexcept {
    return destination >= ModDestination::pitch && destination <= ModDestination::none &&
        destination != ModDestination::wavetablePosition3 && destination != ModDestination::classicShape3;
}
struct ModMatrixTarget {
    ModDestination destination = ModDestination::none;
    double amount = 0.0;
};
struct ModMatrixSlot {
    ModSource source = ModSource::none;
    std::array<ModMatrixTarget,3> targets{};
};
// The TI added targets to the six slots of the earlier matrix. Retain the
// original routing evaluation order for patches imported by earlier Virion.
inline constexpr std::array<std::size_t,6> tiMatrixOriginalTargetCounts{{1,2,3,1,1,1}};
using ModMatrix = std::array<ModMatrixSlot,tiMatrixOriginalTargetCounts.size()>;
struct EffectsSettings {
    double drive = 1.0, distortionMix = 0.0;
    double chorusRateHz = 0.3, chorusDepthMs = 3.0, chorusMix = 0.0;
    double delaySeconds = 0.375, delayFeedback = 0.35, delayMix = 0.0;
    bool delaySync = false;
    double delayBeats = 0.75;
    double reverbSize = 0.7, reverbDamping = 0.4, reverbMix = 0.0;
#define VIRION_DECLARE_FX(type,name,value,low,high) type name=value;
    VIRION_EXTENDED_EFFECT_FIELDS(VIRION_DECLARE_FX)
    VIRION_TI_PHASER_FIELDS(VIRION_DECLARE_FX)
    VIRION_TI_EQUALIZER_FIELDS(VIRION_DECLARE_FX)
    VIRION_TI_CHARACTER_FIELDS(VIRION_DECLARE_FX)
    VIRION_TI_DISTORTION_FIELDS(VIRION_DECLARE_FX)
#undef VIRION_DECLARE_FX
};
inline LfoWave tiLfoWaveform(LfoWave basic, unsigned extra) {
    return extra == 0 ? basic : LfoWave(std::min(extra,63u)+4);
}

struct Patch {
    ti2::OriginalParameters ti2OriginalParameters;
    KeyMode keyMode = KeyMode::poly;
    // Authored A153 target. Runtime queue/current history is not patch state.
    std::uint8_t ti2ControlSmoothMode=0;
    // Original A91 coordinate and provenance; gain remains the native level.
    bool ti2PatchVolumeControls=false;
    std::uint8_t ti2PatchVolumeRaw=127;
    Waveform oscillator1 = Waveform::saw, oscillator2 = Waveform::saw;
    double oscillatorMix = 0.5, detuneCents = 7.0, pulseWidth = 0.5;
    double oscillator1Semitones = 0.0, oscillator2Semitones = 0.0, pulseWidth2 = 0.5;
    double subLevel = 0.0, noiseLevel = 0.0;
    SubWaveform subWaveform = SubWaveform::sine;
    Waveform oscillator3 = Waveform::saw;
    // Native presets written before the mode selector used an independent
    // source and its level alone. Keep that playback when the field is absent.
    Oscillator3Routing oscillator3Routing = Oscillator3Routing::legacy;
    std::array<std::uint8_t, 3> wavetableIds{}, classicWaveIds{};
    std::array<double, 3> classicShapes{},classicWaveBlends{};
    std::array<double,2> classicKeyFollow{{1,1}};
    std::array<bool,2> classicKeyFollowOverride{};
    std::array<double, 3> wavetablePositions{};
    std::array<bool, 3> wavetableInterpolation{{true, true, true}};
    bool ti2OutputHighpass=false,ti2WaveBootstrap=false,ti2ClassicPulseWidth=false;
    bool ti2LevelCalibration=false,ti2OscillatorMix=false,ti2ClassicSourceGain=false;
    // Opt-in captured 48-kHz coupled spectral-source profile; raw UI renderer
    // eligibility has not yet been recovered for automatic SysEx selection.
    bool ti2ClassicCoupled=false;
    bool ti2PitchControls=false;
    // Fixed-phase TI sum/pan/taper adapter; full bus scheduling remains separate.
    bool ti2UnisonMix=false;
    std::uint8_t ti2PanRaw=64,ti2UnisonSpreadRaw=127;
    std::uint8_t ti2TransposeRaw=64,ti2FineRaw=32,ti2UnisonDetuneRaw=0;
    std::array<std::uint8_t,2> ti2CoarseRaw{{64,64}},ti2KeyfollowRaw{{96,96}};
    bool ti2WavePhase=false;
    std::array<std::uint8_t,3> ti2GrainMode{},ti2GrainSpread{},ti2GrainShift{},ti2GrainDetune{};
    std::array<bool,3> ti2WavePWM{};
    std::array<std::uint8_t,3> ti2WavePWMWidth{},ti2WavePWMDetune{};
    std::uint8_t ti2WaveFmAmount=0,ti2WaveFmMode=0,ti2OscInitPhase=0;
    std::array<bool,3> ti2HyperSaw{};
    std::array<std::uint8_t,3> hyperDensity{},hyperSpread{},hyperSync{};
    std::array<std::uint8_t, 3> wavetableSharpness{}; // Original continuous TI index control.
    double oscillator3Level = 0.0, oscillator3Semitones = 0.0, oscillator3DetuneCents = 0.0;
    double ringModLevel = 0.0, oscillator12Level = 1.0;
    double oscillatorSectionGain = 1.0;
    FmMode fmMode = FmMode::off;
    double fmAmount = 0.0;
    bool oscillatorSync = false;
    UnisonCount unison = UnisonCount::one;
    double unisonDetuneCents = 12.0, unisonStereoSpread = 0.7, unisonPhaseSpread = 0.75;
    double cutoffHz = 5000.0, resonanceQ = 0.707, gain = 0.18;
    // Optional original carrier retained across the legacy18kHz host knob.
    // Zero means absent (native/older state). This does not widen automation.
    double ti2Filter1CarrierHz=0;
    double amplitudeVelocityAmount = 1.0;
    bool ti2AmplitudeVelocity=false;
    std::uint8_t ti2AmplitudeVelocityDepth=64;
    FilterMode filter1Mode = FilterMode::lowpass12;
    FilterMode filter2Mode = FilterMode::bypass;
    // Bits 0/1 select the stored LP/HP slope instead of the TI routing default.
    std::uint8_t filterSlopeOverrides=0;
    double cutoff2Hz = 1200.0, resonance2Q = 0.707;
    FilterRouting filterRouting = FilterRouting::serial;
    double filterBalance = 0.5;
    bool ti2ClassicFilters=true,ti2Serial6=false,ti2ParallelMix=false;
    std::uint8_t analogDriveRaw=64;
    // Cutoff modulation units are octaves; key tracking 1 follows semitones 1:1.
    double filterEnvelopeOctaves = 0.0, keyTracking = 0.0, velocityToCutoff = 0.0;
    double filter1EnvelopeOctaves=0,filter2EnvelopeOctaves=0;
    bool filter1EnvelopePositive=true,filter2EnvelopePositive=true;
    double filter1KeyTracking=0,filter2KeyTracking=0;
    std::uint8_t filterKeytrackBase=60;
    bool filterCutoffLink=false;
    double filter2OffsetSemitones=0;
    double filter1VelocityEnvelope=0,filter2VelocityEnvelope=0;
    double filter1VelocityResonance=0,filter2VelocityResonance=0;
    // Retained TI controls awaiting their corresponding DSP implementations.
    std::uint8_t filterEnvelopeSlope=64,filterSaturation=0;
    double pan = 0.0;
    EnvelopeSettings amplitude;
    // Imported raw amplitude controls: attack, decay, sustain, slope, release.
    // Used when the host installs the user's TI2 envelope resource.
    bool ti2Amplitude=false;
    std::array<std::uint8_t,5> ti2AmplitudeControls{{0,0,127,64,0}};
    bool ti2FilterEnvelope=false;
    // Raw54,55,56,58 use slots0,1,2,4. Slot3 is reconstructed from the
    // existing serialized filterEnvelopeSlope field, preserving its MPC ID.
    std::array<std::uint8_t,5> ti2FilterEnvelopeControls{{0,0,0,64,0}};
    EnvelopeSettings filterEnvelope{0.005, 0.25, 0.0, 0.2};
    std::array<EnvelopeSettings, 2> modulationEnvelopes{};
    std::array<std::uint8_t, 2> modulationEnvelopeSlopes{{64,64}};
    std::array<LfoSettings, 2> lfos{};
    TIModulationSettings tiModulation;
    EffectsSettings effects;
    ArpSettings arpeggiator;
    MatrixMode matrixMode = MatrixMode::automatic;
    ModMatrix modulationMatrix{};
};

inline bool usesTIMatrix(const Patch& patch) noexcept {
    return patch.matrixMode==MatrixMode::ti ||
        (patch.matrixMode==MatrixMode::automatic && patch.tiModulation.enabled);
}

inline bool independentOscillator3(const Patch& patch) noexcept {
    return patch.oscillator3Routing==Oscillator3Routing::classic || patch.oscillator3Routing==Oscillator3Routing::legacy;
}

inline bool hyperSaw1ReceivesCommonSync(const Patch& patch) noexcept {
    return patch.oscillatorSync && patch.ti2HyperSaw[0] && patch.oscillator1==Waveform::saw;
}

inline constexpr bool ti2WaveFmDestination(unsigned id) noexcept {return id==16 || id==18 || id==53;}
inline constexpr bool ti2WaveFmSoftDestination(unsigned id) noexcept {return id==39 || id==65;}

inline bool usesTI2WaveFm(const Patch& patch) noexcept {
    if(patch.fmMode!=FmMode::off || hyperSaw1ReceivesCommonSync(patch))return false;
    const auto& ti=patch.tiModulation;
    if(patch.ti2WaveFmAmount || ti.filterFmDepth || ti.velocityFmDepth)return true;
    if(ti.enabled && (ti.lfo2Depths[1] ||
       std::any_of(ti.softDestinations.begin(),ti.softDestinations.end(),ti2WaveFmSoftDestination) ||
       ti2WaveFmDestination(ti.lfos[0].destination) || ti2WaveFmDestination(ti.lfos[1].destination)))
        return true;
    return usesTIMatrix(patch) && std::any_of(ti.slots.begin(),ti.slots.end(),[](const TIMatrixSlot& slot) {
        return slot.source &&
            std::any_of(slot.destinations.begin(),slot.destinations.end(),ti2WaveFmDestination);
    });
}

inline bool ti2WavetableOscillator(const Patch& patch,unsigned source,unsigned sourceMask=0) noexcept {
    const std::array<Waveform,3> waves{{patch.oscillator1,patch.oscillator2,patch.oscillator3}};
    if(source>=waves.size() || (source==2 && patch.oscillator3Routing!=Oscillator3Routing::legacy) ||
       waves[source]!=Waveform::wavetable)
        return false;
    // Older imported programs can retain these controls without the newer
    // global phase flag. The host mask covers explicitly selected native modes.
    return (sourceMask&(1u<<source)) || patch.ti2OriginalParameters.present ||
        patch.ti2PitchControls || patch.ti2WavePhase || patch.ti2WaveBootstrap ||
        patch.ti2WavePWM[source] || patch.ti2GrainMode[source]>=4 ||
        (source==1 && usesTI2WaveFm(patch));
}

inline bool oscillator2AcceptsHardSync(const Patch& patch) noexcept {
    return !(patch.oscillator2==Waveform::saw && patch.ti2HyperSaw[1]) && !ti2WavetableOscillator(patch,1);
}

inline bool oscillator3LevelInUse(const Patch& patch) noexcept {
    if (patch.oscillator3Level > 0) return true;
    const auto& ti = patch.tiModulation;
    // A volume Soft Knob can raise the base level directly.
    constexpr unsigned softKnobVolume = 89;
    if (std::find(ti.softDestinations.begin(),ti.softDestinations.end(),softKnobVolume) != ti.softDestinations.end())
        return true;
    // Matrix and assignable LFO depths can themselves be modulated.
    constexpr unsigned volumeDestination = 97;
    if (ti.enabled && (ti.lfos[0].destination==volumeDestination || ti.lfos[1].destination==volumeDestination))
        return true;
    return usesTIMatrix(patch) && std::any_of(ti.slots.begin(),ti.slots.end(),[&](const TIMatrixSlot& slot) {
        return slot.source &&
            std::find(slot.destinations.begin(),slot.destinations.end(),volumeDestination) != slot.destinations.end();
    });
}

inline void restrictClassicOscillator3(Patch& patch) noexcept {
    if (patch.oscillator3Routing!=Oscillator3Routing::classic) return;
    if (patch.oscillator3==Waveform::wavetable) patch.oscillator3=Waveform::classic;
    patch.ti2HyperSaw[2]=false;
    patch.ti2WavePWM[2]=false;
    patch.ti2GrainMode[2]=0;
}

// Imported OSC3 Pulse and the pulse component of its Classic continuation
// share oscillator 2's duty/modulation bus. Native-authored routes stay intact.
inline unsigned classicWidthSource(bool narrow, bool originalMix, Waveform third,
                                   unsigned oscillator) noexcept {
    return oscillator==1 || (oscillator==2 && narrow && originalMix &&
        (third==Waveform::pulse || third==Waveform::classic)) ? 1u : 0u;
}
inline unsigned classicWidthSource(const Patch& patch,unsigned oscillator) noexcept {
    return classicWidthSource(patch.ti2ClassicPulseWidth,patch.ti2OscillatorMix,
                              patch.oscillator3,oscillator);
}

inline void sanitize(EnvelopeSettings& env) {
    env.attack = bounded(env.attack, 0.0, 30.0, 0.01);
    env.decay = bounded(env.decay, 0.0, 30.0, 0.15);
    env.sustain = bounded(env.sustain, 0.0, 1.0, 0.65);
    env.release = bounded(env.release, 0.0, 30.0, 0.25);
}
inline EffectsSettings sanitized(EffectsSettings fx) {
    fx.drive = bounded(fx.drive, 1.0, 20.0, 1.0);
    fx.distortionMix = bounded(fx.distortionMix, 0.0, 1.0, 0.0);
    fx.chorusRateHz = bounded(fx.chorusRateHz, 0.01, 10.0, 0.3);
    fx.chorusDepthMs = bounded(fx.chorusDepthMs, 0.0, 8.0, 3.0);
    fx.chorusMix = bounded(fx.chorusMix, 0.0, 1.0, 0.0);
    fx.delaySeconds = bounded(fx.delaySeconds, 0.001, 2.0, 0.375);
    fx.delayFeedback = bounded(fx.delayFeedback, 0.0, 0.95, 0.35);
    fx.delayMix = bounded(fx.delayMix, 0.0, 1.0, 0.0);
    fx.delayBeats = bounded(fx.delayBeats, 0.03125, 16.0, 0.75);
    fx.reverbSize = bounded(fx.reverbSize, 0.0, 1.0, 0.7);
    fx.reverbDamping = bounded(fx.reverbDamping, 0.0, 0.95, 0.4);
    fx.reverbMix = bounded(fx.reverbMix, 0.0, 1.0, 0.0);
#define VIRION_SANITIZE_FX(type,name,value,low,high) fx.name=static_cast<type>(bounded(double(fx.name),low,high,value));
    VIRION_EXTENDED_EFFECT_FIELDS(VIRION_SANITIZE_FX)
    VIRION_TI_PHASER_FIELDS(VIRION_SANITIZE_FX)
    VIRION_TI_EQUALIZER_FIELDS(VIRION_SANITIZE_FX)
    VIRION_TI_CHARACTER_FIELDS(VIRION_SANITIZE_FX)
    VIRION_TI_DISTORTION_FIELDS(VIRION_SANITIZE_FX)
#undef VIRION_SANITIZE_FX
    return fx;
}
inline unsigned commonOscillatorFmAmount(const Patch& patch) noexcept {
    if(patch.oscillator2==Waveform::wavetable)return patch.ti2WaveFmAmount;
    if(patch.oscillator2==Waveform::saw && patch.ti2HyperSaw[1])return patch.hyperSync[1];
    return patch.tiModulation.classicFmAmount;
}

inline bool hyperSawNeedsPitchWarp(const Patch& patch,unsigned index) noexcept {
    if(index>=2 || (!index && !hyperSaw1ReceivesCommonSync(patch)))return patch.hyperSync[index]!=0;
    const auto raw=index?patch.hyperSync[1]:commonOscillatorFmAmount(patch);
    const auto& settings=patch.tiModulation;
    if(raw || settings.filterFmDepth!=0 || settings.velocityFmDepth!=0)return true;
    const auto fmDestination=[](unsigned destination){
        // Destination 53 changes the fixed LFO2 FM depth.
        return destination==16 || destination==18 || destination==53;
    };
    if(settings.enabled && (settings.lfo2Depths[1]!=0 || fmDestination(settings.lfos[0].destination) ||
                           fmDestination(settings.lfos[1].destination)))return true;
    return usesTIMatrix(patch) && std::any_of(settings.slots.begin(),settings.slots.end(),[&](const TIMatrixSlot& slot){
        return slot.source && std::any_of(slot.destinations.begin(),slot.destinations.end(),fmDestination);
    });
}
inline bool hasTI2VoiceFilterProvenance(const Patch& patch) noexcept {
    return patch.ti2OscillatorMix && patch.tiModulation.enabled;
}
inline FilterMode ti2ClassicFilterShape(FilterMode mode) noexcept {
    if(mode==FilterMode::lowpass24)return FilterMode::lowpass12;
    if(mode==FilterMode::highpass24)return FilterMode::highpass12;
    return mode;
}
inline bool independentTI2RingMix(const Patch& patch) noexcept {
    const bool ordinary=patch.filter1Mode<=FilterMode::notch && patch.filter2Mode<=FilterMode::notch;
    const bool retained=patch.ti2ClassicFilters && patch.filterSaturation==0;
    // Original controls retain the Ring path after Oscillator Volume for all
    // documented saturation selectors in ordinary Serial/Parallel routing
    // (raw15/16 were supplementary out-of-range controls). Selecting
    // a fallback filter must not silently put Ring back under that volume.
    return patch.ti2OscillatorMix && ordinary &&
        (retained || (patch.tiModulation.enabled && patch.filterRouting!=FilterRouting::split));
}
inline bool ti2SplitRingIsSilent(const Patch& patch) noexcept {
    return patch.ti2OscillatorMix && patch.tiModulation.enabled && patch.filterRouting==FilterRouting::split &&
        patch.filter1Mode<=FilterMode::notch && patch.filter2Mode<=FilterMode::notch;
}
// Recovered filters interpret this value as a reversible raw-control carrier.
// Raw127 maps to20480 here; it is not a measured physical cutoff in Hz.
// F1 saturation does not change the independent ordinary parallel F2.
// The persisted parallel-mix marker survives stored-only saturation edits.
// Legacy false/false model flags remain generic until original preset reimport.
inline bool independentTI2ParallelFilter2(const Patch& patch) noexcept {
    return patch.ti2OscillatorMix && patch.tiModulation.enabled && patch.ti2ParallelMix &&
        patch.filterRouting==FilterRouting::parallel &&
        patch.filter1Mode<=FilterMode::notch && patch.filter2Mode<=FilterMode::notch;
}
inline bool independentSplitFilters(const Patch& patch) noexcept {
    return patch.filterRouting==FilterRouting::split && patch.filterSaturation==0 &&
        !analogFilterMode(patch.filter1Mode) && !analogFilterMode(patch.filter2Mode);
}
inline bool recoveredTI2Filter(const Patch& patch,unsigned which) noexcept {
    return patch.ti2ClassicFilters || (which==1 && independentTI2ParallelFilter2(patch)) ||
        (independentSplitFilters(patch) && patch.ti2OscillatorMix && patch.tiModulation.enabled);
}
inline bool usesTI2Serial6Rectifier(const Patch& patch) noexcept {
    return patch.tiModulation.enabled && patch.ti2OscillatorMix &&
        patch.filterSaturation==7 && patch.filterRouting==FilterRouting::serial6 &&
        patch.ti2Serial6 && patch.filter1Mode<=FilterMode::notch && patch.filter2Mode<=FilterMode::notch;
}
inline bool usesTI2OrdinarySerialBalance(const Patch& patch) noexcept {
    // Both ordinary serial routes use the recovered balance crossfeed when
    // their routing and retained slope profile agree.
    const auto serialRoute=patch.ti2Serial6?FilterRouting::serial6:FilterRouting::serial;
    return patch.tiModulation.enabled && patch.ti2ClassicFilters &&
        patch.filterSaturation==0 && patch.filterRouting==serialRoute &&
        patch.filter1Mode<=FilterMode::notch && patch.filter2Mode<=FilterMode::notch;
}
inline bool usesTI2ParallelShaper(const Patch& patch) noexcept {
    return patch.filterSaturation==6 && independentTI2ParallelFilter2(patch);
}
inline bool usesTI2VoiceSaturation(const Patch& patch) noexcept {
    return patch.filterSaturation>0 && patch.filterSaturation<=14 &&
        patch.filterRouting<=FilterRouting::split &&
        patch.filter1Mode<=FilterMode::notch && patch.filter2Mode<=FilterMode::notch;
}
inline bool usesTI2SerialVoiceSaturation(const Patch& patch,unsigned mode) noexcept {
    return patch.tiModulation.enabled && patch.filterSaturation==mode && usesTI2VoiceSaturation(patch) &&
        (patch.filterRouting==FilterRouting::serial || patch.filterRouting==FilterRouting::serial6);
}
inline bool usesTI2HardVoiceSaturation(const Patch& patch) noexcept {
    return usesTI2SerialVoiceSaturation(patch,4);
}
inline double filterCutoffMaximum(const Patch& patch,double sampleRate,unsigned which) {
    const bool recovered=recoveredTI2Filter(patch,which) || analogFilterMode(which?patch.filter2Mode:patch.filter1Mode);
    return recovered?std::max(20480.0,sampleRate*.45):sampleRate*.45;
}
inline bool usesTIFreePhaseSineUnison(const Patch& patch) {
    const bool source1 = patch.oscillatorMix == 0.0 && patch.oscillator1 == Waveform::sine;
    const bool source2 = patch.oscillatorMix == 1.0 && patch.oscillator2 == Waveform::sine;
    return patch.ti2PitchControls && patch.ti2OscInitPhase == 0 &&
           patch.unison == UnisonCount::two && patch.unisonDetuneCents == 0.0 &&
           patch.unisonPhaseSpread == 0.75 && (source1 || source2) &&
           !patch.oscillatorSync && patch.ringModLevel == 0.0 &&
           patch.subLevel == 0.0 && patch.noiseLevel == 0.0 &&
           patch.oscillator3Routing == Oscillator3Routing::off;
}

inline Patch sanitized(Patch patch, double sampleRate) {
    if (int(patch.keyMode) < 0 || int(patch.keyMode) > 5) patch.keyMode = KeyMode::poly;
    patch.filterSlopeOverrides &= 3;
    if (patch.matrixMode<MatrixMode::automatic || patch.matrixMode>MatrixMode::native)
        patch.matrixMode = MatrixMode::automatic;
    if (int(patch.oscillator3Routing) < 0 || patch.oscillator3Routing > Oscillator3Routing::classic)
        patch.oscillator3Routing=Oscillator3Routing::legacy;
    restrictClassicOscillator3(patch);
    for (auto& identity : patch.classicWaveIds) identity = std::min<std::uint8_t>(identity, 63);
    for(auto& follow:patch.classicKeyFollow) {
        follow=bounded(follow,-2,2,1);
        if(std::abs(follow-1)<=1./32+1e-6)follow=1;
    }
    for(size_t i=0;i<3;++i)patch.classicWaveBlends[i]=patch.classicWaveIds[i]>=63?0:bounded(patch.classicWaveBlends[i],0,1,0);
    for (auto& shape : patch.classicShapes) shape = bounded(shape, 0, 1, 0);
    patch.ti2WaveFmAmount=std::min(patch.ti2WaveFmAmount,std::uint8_t{127});
    patch.ti2WaveFmMode=std::min(patch.ti2WaveFmMode,std::uint8_t{1});
    patch.ti2PanRaw=std::min(patch.ti2PanRaw,std::uint8_t{127});patch.ti2UnisonSpreadRaw=std::min(patch.ti2UnisonSpreadRaw,std::uint8_t{127});
    patch.ti2TransposeRaw=std::min(patch.ti2TransposeRaw,std::uint8_t{127});patch.ti2FineRaw=std::min(patch.ti2FineRaw,std::uint8_t{127});patch.ti2UnisonDetuneRaw=std::min(patch.ti2UnisonDetuneRaw,std::uint8_t{127});
    for(unsigned i=0;i<2;++i){patch.ti2CoarseRaw[i]=std::min(patch.ti2CoarseRaw[i],std::uint8_t{127});patch.ti2KeyfollowRaw[i]=std::min(patch.ti2KeyfollowRaw[i],std::uint8_t{127});}
    patch.ti2OscInitPhase=std::min(patch.ti2OscInitPhase,std::uint8_t{127});
    for(auto& mode:patch.ti2GrainMode)mode=mode>=4?std::min(mode,std::uint8_t{7}):0;
    for(auto* values:{&patch.ti2GrainSpread,&patch.ti2GrainShift,&patch.ti2GrainDetune})for(auto& raw:*values)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.ti2WavePWMWidth)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.ti2WavePWMDetune)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.hyperDensity)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.hyperSync)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.hyperSpread)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.wavetableSharpness)raw=std::min(raw,std::uint8_t{127});
    for (auto& identity : patch.wavetableIds) identity = std::min<std::uint8_t>(identity, 99);
    for (auto& position : patch.wavetablePositions) position = bounded(position, 0, 1, 0);
    patch.oscillatorSectionGain=bounded(patch.oscillatorSectionGain,0.0,2.0,1.0);
    patch.oscillatorMix = bounded(patch.oscillatorMix, 0.0, 1.0, 0.5);
    patch.detuneCents = bounded(patch.detuneCents, -100.0, 100.0, 0.0);
    patch.pulseWidth = bounded(patch.pulseWidth, patch.ti2ClassicPulseWidth?0.0:0.05, patch.ti2ClassicPulseWidth?1.0:0.95, 0.5);
    patch.pulseWidth2 = bounded(patch.pulseWidth2, patch.ti2ClassicPulseWidth?0.0:0.05, patch.ti2ClassicPulseWidth?1.0:0.95, 0.5);
    const double minimumCoarse=patch.ti2PitchControls ? -128. : -96.;
    const double maximumCoarse=patch.ti2PitchControls ? 126. : 96.;
    patch.oscillator1Semitones = bounded(patch.oscillator1Semitones, minimumCoarse, maximumCoarse, 0.0);
    patch.oscillator2Semitones = bounded(patch.oscillator2Semitones, minimumCoarse, maximumCoarse, 0.0);
    patch.subLevel = bounded(patch.subLevel, 0.0, 1.0, 0.0);
    patch.noiseLevel = bounded(patch.noiseLevel, 0.0, 1.0, 0.0);
    patch.oscillator3Level = bounded(patch.oscillator3Level, 0.0, 1.0, 0.0);
    patch.oscillator3Semitones = bounded(patch.oscillator3Semitones,
        patch.ti2PitchControls ? -128. : -48.,patch.ti2PitchControls ? 126. : 48.,0.0);
    patch.oscillator3DetuneCents = bounded(patch.oscillator3DetuneCents, -100.0, 100.0, 0.0);
    patch.ringModLevel = bounded(patch.ringModLevel, 0.0, 1.0, 0.0);
    patch.fmAmount = bounded(patch.fmAmount, 0.0, 48.0, 0.0);
    patch.oscillator12Level = bounded(patch.oscillator12Level, 0.0, 1.0, 1.0);
    if (static_cast<int>(patch.unison) < 1 || static_cast<int>(patch.unison) > 8) patch.unison = UnisonCount::one;
    patch.unisonDetuneCents = bounded(patch.unisonDetuneCents, 0.0, 100.0, 12.0);
    patch.unisonStereoSpread = bounded(patch.unisonStereoSpread, 0.0, 1.0, 0.7);
    patch.unisonPhaseSpread = bounded(patch.unisonPhaseSpread, 0.0, 1.0, 0.75);
    patch.cutoffHz = bounded(patch.cutoffHz, 20.0, filterCutoffMaximum(patch,sampleRate,0), 1000.0);
    patch.ti2Filter1CarrierHz=bounded(patch.ti2Filter1CarrierHz,0.,20480.,0.);
    patch.cutoff2Hz = bounded(patch.cutoff2Hz, 20.0, filterCutoffMaximum(patch,sampleRate,1), 1200.0);
    patch.resonanceQ = bounded(patch.resonanceQ, 0.5, 10.0, 0.707);
    patch.resonance2Q = bounded(patch.resonance2Q, 0.5, 10.0, 0.707);
    patch.gain = bounded(patch.gain, 0.0, 1.0, 0.18);
    patch.amplitudeVelocityAmount = bounded(patch.amplitudeVelocityAmount, -1.0, 1.0, 1.0);
    patch.ti2AmplitudeVelocityDepth=std::min(patch.ti2AmplitudeVelocityDepth,std::uint8_t{127});
    patch.filterEnvelopeOctaves = bounded(patch.filterEnvelopeOctaves, -8.0, 8.0, 0.0);
    patch.keyTracking = bounded(patch.keyTracking, -2.0, 2.0, 0.0);
    patch.velocityToCutoff = bounded(patch.velocityToCutoff, -8.0, 8.0, 0.0);
    patch.analogDriveRaw=std::min(patch.analogDriveRaw,std::uint8_t{127});
    patch.filterBalance = bounded(patch.filterBalance, 0.0, 1.0, 0.5);
    for(auto* value:{&patch.filter1EnvelopeOctaves,&patch.filter2EnvelopeOctaves})*value=bounded(*value,0,8,0);
    for(auto* value:{&patch.filter1KeyTracking,&patch.filter2KeyTracking})*value=bounded(*value,-2,2,0);
    for(auto* value:{&patch.filter1VelocityEnvelope,&patch.filter2VelocityEnvelope,&patch.filter1VelocityResonance,&patch.filter2VelocityResonance})*value=bounded(*value,-1,1,0);
    patch.filterKeytrackBase=std::min(patch.filterKeytrackBase,std::uint8_t{127});
    patch.filter2OffsetSemitones=bounded(patch.filter2OffsetSemitones,-64,63,0);
    patch.filterEnvelopeSlope=std::min(patch.filterEnvelopeSlope,std::uint8_t{127});
    patch.filterSaturation=std::min(patch.filterSaturation,std::uint8_t{14});
    patch.pan = bounded(patch.pan, -1.0, 1.0, 0.0);
    for(auto& raw:patch.ti2AmplitudeControls)raw=std::min(raw,std::uint8_t{127});
    for(auto& raw:patch.ti2FilterEnvelopeControls)raw=std::min(raw,std::uint8_t{127});
    sanitize(patch.amplitude); sanitize(patch.filterEnvelope);
    for (auto& env : patch.modulationEnvelopes) sanitize(env);
    for (auto& slope : patch.modulationEnvelopeSlopes) slope=std::min(slope,std::uint8_t{127});
    for (auto& lfo : patch.lfos) {
        lfo.rateHz = bounded(lfo.rateHz, 0.01, 40.0, 1.0);
        lfo.beatsPerCycle = bounded(lfo.beatsPerCycle, 0.0625, 64.0, 1.0);
    }
    for (auto& slot : patch.modulationMatrix)
        for (auto& target : slot.targets) {
            if (!hasNativeMatrixDestination(target.destination)) target.destination = ModDestination::none;
            target.amount = bounded(target.amount, -48.0, 48.0, 0.0);
        }
    auto& ti = patch.tiModulation;
    for(auto& value:ti.shapeVelocity)value=std::min<unsigned>(value,127);
    ti.panoramaVelocity=std::min<unsigned>(ti.panoramaVelocity,127);
    ti.unisonLfoPhase=std::min<unsigned>(ti.unisonLfoPhase,127);
    ti.bendUp = std::min<unsigned>(ti.bendUp,127);
    ti.bendDown = std::min<unsigned>(ti.bendDown,127);
    ti.benderScale = std::min<unsigned>(ti.benderScale,1);
    const auto depth = [](std::int8_t value) { return std::clamp<int>(value, -64, 63); };
    for (auto& slot : ti.slots) {
        if (slot.source >= 40) slot.source = 0;
        for (auto& destination : slot.destinations) if (destination >= 128) destination = 0;
        for (auto& amount : slot.amounts) amount = depth(amount);
    }
    for (auto& amount : ti.lfo1Depths) amount = depth(amount);
    for (auto& amount : ti.lfo2Depths) amount = depth(amount);
    for (unsigned i = 0; i < ti.lfos.size(); ++i) {
        auto& lfo = ti.lfos[i];
        lfo.contour = depth(lfo.contour);
        lfo.destination = std::min<int>(lfo.destination, i == 2 ? 6 : 127);
        lfo.amount = i == 2 ? std::max<int>(lfo.amount, 0) : depth(lfo.amount);
        lfo.trigger = std::min<int>(lfo.trigger, 127);
        lfo.fade = std::min<int>(lfo.fade, 127);
        lfo.extraWave = std::min<int>(lfo.extraWave, 63);
        lfo.keyFollow = std::min<int>(lfo.keyFollow, 127);
    }
    ti.lfo3Rate = bounded(ti.lfo3Rate, .01, 40., .01);
    ti.lfo3Wave = std::min(ti.lfo3Wave, 67u);
    ti.lfo3Beats = bounded(ti.lfo3Beats, .0625, 64., 1.);
    patch.effects = sanitized(patch.effects);
    patch.arpeggiator = sanitized(patch.arpeggiator);
    return patch;
}
} // namespace virion

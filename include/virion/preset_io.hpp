#pragma once
#include "patch.hpp"
#include "preset_defaults_v3.hpp"
#include "ti2_envelope_parameters.hpp"
#include <iomanip>
#include <istream>
#include <locale>
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

// Versioned native patch settings only. These functions allocate and perform I/O:
// use them outside the audio callback, then hand a Patch to the audio thread.
namespace virion {
namespace detail {
inline constexpr std::size_t modMatrixFieldCount=ModMatrix{}.size()*(1+2*ModMatrixSlot{}.targets.size());
inline constexpr std::array<const char*,2> modEnvelopeSlopeFields{{"modEnvelope0.slope","modEnvelope1.slope"}};
template<class Visitor> void visitModulationMatrix(ModMatrix& matrix, const Visitor& visit) {
    for (std::size_t i = 0; i < matrix.size(); ++i) {
        const auto key = "matrix" + std::to_string(i);
        auto& slot = matrix[i];
        visit(key + ".source", slot.source);
        for (std::size_t n = 0; n < slot.targets.size(); ++n) {
            const auto target = key + ".target" + std::to_string(n);
            visit(target + ".destination", slot.targets[n].destination);
            visit(target + ".amount", slot.targets[n].amount);
        }
    }
}
inline bool isModulationMatrixField(const std::string& name) {
    return name.size()>6 && name.rfind("matrix",0)==0 && name[6]>='0' && name[6]<='5';
}
template<class Visitor> void visitPatch(Patch& patch, Visitor visit, bool advanced = true) {
#define VIRION_FIELD(field) visit(#field, patch.field)
    if (advanced) {
        visit("ti2OriginalPresent",patch.ti2OriginalParameters.present);
        for(std::size_t ordinal=0;ordinal<ti2::originalParameterCount;++ordinal)
            visit("ti2OriginalRaw"+std::to_string(ordinal),patch.ti2OriginalParameters.values[ordinal]);
        VIRION_FIELD(keyMode);
        VIRION_FIELD(ti2ControlSmoothMode);
        VIRION_FIELD(ti2PatchVolumeControls);VIRION_FIELD(ti2PatchVolumeRaw);
        VIRION_FIELD(filter1EnvelopeOctaves);
        VIRION_FIELD(filter2EnvelopeOctaves);
        VIRION_FIELD(filter1EnvelopePositive);
        VIRION_FIELD(filter2EnvelopePositive);
        VIRION_FIELD(filter1KeyTracking);
        VIRION_FIELD(filter2KeyTracking);
        VIRION_FIELD(filterKeytrackBase);
        VIRION_FIELD(filterCutoffLink);
        VIRION_FIELD(filter2OffsetSemitones);
        VIRION_FIELD(filter1VelocityEnvelope);
        VIRION_FIELD(filter2VelocityEnvelope);
        VIRION_FIELD(filter1VelocityResonance);
        VIRION_FIELD(filter2VelocityResonance);
        VIRION_FIELD(filterEnvelopeSlope);
        VIRION_FIELD(filterSaturation);
        VIRION_FIELD(filterSlopeOverrides);
        VIRION_FIELD(ti2ClassicFilters);VIRION_FIELD(ti2Serial6);VIRION_FIELD(ti2ParallelMix);VIRION_FIELD(analogDriveRaw);
        VIRION_FIELD(ti2FilterEnvelope);
        for(const unsigned i:{0u,1u,2u,4u})visit("ti2FilterEnvelope"+std::to_string(i),patch.ti2FilterEnvelopeControls[i]);
        VIRION_FIELD(ti2Amplitude);
        for(std::size_t i=0;i<5;++i)visit("ti2Amplitude"+std::to_string(i),patch.ti2AmplitudeControls[i]);
        VIRION_FIELD(ti2UnisonMix);VIRION_FIELD(ti2PanRaw);VIRION_FIELD(ti2UnisonSpreadRaw);VIRION_FIELD(ti2ClassicCoupled);VIRION_FIELD(ti2PitchControls);VIRION_FIELD(ti2TransposeRaw);VIRION_FIELD(ti2FineRaw);VIRION_FIELD(ti2UnisonDetuneRaw);
        VIRION_FIELD(ti2Filter1CarrierHz);
        for(unsigned i=0;i<2;++i){visit("ti2CoarseRaw"+std::to_string(i),patch.ti2CoarseRaw[i]);visit("ti2KeyfollowRaw"+std::to_string(i),patch.ti2KeyfollowRaw[i]);}
        VIRION_FIELD(ti2ClassicPulseWidth);VIRION_FIELD(ti2WaveBootstrap);VIRION_FIELD(ti2OutputHighpass);VIRION_FIELD(ti2LevelCalibration);VIRION_FIELD(ti2OscillatorMix);VIRION_FIELD(ti2ClassicSourceGain);
        VIRION_FIELD(ti2WavePhase);VIRION_FIELD(ti2WaveFmAmount);VIRION_FIELD(ti2WaveFmMode);VIRION_FIELD(ti2OscInitPhase);
        VIRION_FIELD(subWaveform);
        VIRION_FIELD(amplitudeVelocityAmount);
        VIRION_FIELD(ti2AmplitudeVelocity);VIRION_FIELD(ti2AmplitudeVelocityDepth);
        for (std::size_t i = 0; i < 3; ++i) {
            const auto key = "wavetable" + std::to_string(i);
            visit(key + ".id", patch.wavetableIds[i]); visit(key + ".position", patch.wavetablePositions[i]);
            visit(key + ".interpolate", patch.wavetableInterpolation[i]);
            visit(key + ".sharpness", patch.wavetableSharpness[i]);
            visit("grain"+std::to_string(i)+".mode",patch.ti2GrainMode[i]);
            visit("grain"+std::to_string(i)+".spread",patch.ti2GrainSpread[i]);
            visit("grain"+std::to_string(i)+".shift",patch.ti2GrainShift[i]);
            visit("grain"+std::to_string(i)+".detune",patch.ti2GrainDetune[i]);
            visit("wavePWM"+std::to_string(i)+".enabled",patch.ti2WavePWM[i]);
            visit("wavePWM"+std::to_string(i)+".width",patch.ti2WavePWMWidth[i]);
            visit("wavePWM"+std::to_string(i)+".detune",patch.ti2WavePWMDetune[i]);
            visit("hyper"+std::to_string(i)+".enabled",patch.ti2HyperSaw[i]);
            visit("hyper"+std::to_string(i)+".density",patch.hyperDensity[i]);
            visit("hyper"+std::to_string(i)+".spread",patch.hyperSpread[i]);
            visit("hyper"+std::to_string(i)+".sync",patch.hyperSync[i]);
            const auto classic = "classic" + std::to_string(i);
            visit(classic + ".id", patch.classicWaveIds[i]); visit(classic + ".shape", patch.classicShapes[i]);
            visit(classic + ".blend",patch.classicWaveBlends[i]);
            if(i<2){visit(classic+".keyFollow",patch.classicKeyFollow[i]);visit(classic+".keyFollowOverride",patch.classicKeyFollowOverride[i]);}
        }
        VIRION_FIELD(oscillator3); VIRION_FIELD(oscillator3Level); VIRION_FIELD(oscillator3Routing);
        VIRION_FIELD(oscillator3Semitones); VIRION_FIELD(oscillator3DetuneCents);
        VIRION_FIELD(ringModLevel); VIRION_FIELD(oscillator12Level);
        VIRION_FIELD(fmMode); VIRION_FIELD(fmAmount); VIRION_FIELD(oscillatorSync);
        VIRION_FIELD(arpeggiator.mode); VIRION_FIELD(arpeggiator.pattern); VIRION_FIELD(arpeggiator.octaves);
        VIRION_FIELD(arpeggiator.clock); VIRION_FIELD(arpeggiator.noteLength); VIRION_FIELD(arpeggiator.swing);
        VIRION_FIELD(arpeggiator.userLength); VIRION_FIELD(arpeggiator.hold); VIRION_FIELD(arpeggiator.tempoSync);
        VIRION_FIELD(arpeggiator.tempo);
        for (std::size_t i = 0; i < patch.arpeggiator.steps.size(); ++i) {
            auto& step = patch.arpeggiator.steps[i]; const auto key = "arpStep" + std::to_string(i);
            visit(key + ".length", step.length); visit(key + ".velocity", step.velocity); visit(key + ".enabled", step.enabled);
        }
        VIRION_FIELD(unison); VIRION_FIELD(unisonDetuneCents);
        VIRION_FIELD(unisonStereoSpread); VIRION_FIELD(unisonPhaseSpread);
        VIRION_FIELD(oscillatorSectionGain);
    }
    VIRION_FIELD(oscillator1); VIRION_FIELD(oscillator2); VIRION_FIELD(oscillatorMix);
    VIRION_FIELD(detuneCents); VIRION_FIELD(pulseWidth); VIRION_FIELD(subLevel); VIRION_FIELD(noiseLevel);
    VIRION_FIELD(oscillator1Semitones); VIRION_FIELD(oscillator2Semitones); VIRION_FIELD(pulseWidth2);
    VIRION_FIELD(cutoffHz); VIRION_FIELD(resonanceQ); VIRION_FIELD(gain);
    VIRION_FIELD(filter1Mode); VIRION_FIELD(filter2Mode); VIRION_FIELD(cutoff2Hz); VIRION_FIELD(resonance2Q);
    VIRION_FIELD(filterRouting); VIRION_FIELD(filterBalance); VIRION_FIELD(filterEnvelopeOctaves);
    VIRION_FIELD(keyTracking); VIRION_FIELD(velocityToCutoff); VIRION_FIELD(pan);
    VIRION_FIELD(effects.drive); VIRION_FIELD(effects.distortionMix);
    VIRION_FIELD(effects.chorusRateHz); VIRION_FIELD(effects.chorusDepthMs); VIRION_FIELD(effects.chorusMix);
    VIRION_FIELD(effects.delaySeconds); VIRION_FIELD(effects.delayFeedback); VIRION_FIELD(effects.delayMix);
    VIRION_FIELD(effects.delaySync); VIRION_FIELD(effects.delayBeats);
    VIRION_FIELD(effects.reverbSize); VIRION_FIELD(effects.reverbDamping); VIRION_FIELD(effects.reverbMix);
    if(advanced) {
#define VIRION_VISIT_FX(type,name,value,low,high) visit("effects." #name,patch.effects.name);
        VIRION_EXTENDED_EFFECT_FIELDS(VIRION_VISIT_FX)
        VIRION_TI_PHASER_FIELDS(VIRION_VISIT_FX)
        VIRION_TI_EQUALIZER_FIELDS(VIRION_VISIT_FX)
    VIRION_TI_CHARACTER_FIELDS(VIRION_VISIT_FX)
    VIRION_TI_DISTORTION_FIELDS(VIRION_VISIT_FX)
#undef VIRION_VISIT_FX
    }
#undef VIRION_FIELD
    const auto envelope = [&visit](const std::string& key, EnvelopeSettings& env) {
        visit(key + ".attack", env.attack); visit(key + ".decay", env.decay);
        visit(key + ".sustain", env.sustain); visit(key + ".release", env.release);
    };
    envelope("amplitude", patch.amplitude); envelope("filterEnvelope", patch.filterEnvelope);
    for (std::size_t i = 0; i < 2; ++i) {
        const auto suffix = std::to_string(i);
        envelope("modEnvelope" + suffix, patch.modulationEnvelopes[i]);
        visit(modEnvelopeSlopeFields[i],patch.modulationEnvelopeSlopes[i]);
        const auto prefix = "lfo" + suffix;
        auto& lfo = patch.lfos[i];
        visit(prefix + ".waveform", lfo.waveform); visit(prefix + ".rateHz", lfo.rateHz);
        visit(prefix + ".tempoSync", lfo.tempoSync); visit(prefix + ".beatsPerCycle", lfo.beatsPerCycle);
    }
    if (advanced) visitModulationMatrix(patch.modulationMatrix,visit);
    if (advanced) {
        auto& ti = patch.tiModulation;
        visit("matrixMode", patch.matrixMode);
        visit("tiModulation.enabled", ti.enabled);
        visit("tiModulation.portableFixedLfo", ti.portableFixedLfo);
        for (unsigned row = 0; row < ti.slots.size(); ++row) {
            const auto prefix = "tiModulation.slot" + std::to_string(row);
            auto& slot = ti.slots[row];
            visit(prefix + ".source", slot.source);
            for (unsigned leg = 0; leg < slot.destinations.size(); ++leg) {
                const auto index = std::to_string(leg);
                visit(prefix + ".destination" + index, slot.destinations[leg]);
                visit(prefix + ".amount" + index, slot.amounts[leg]);
            }
        }
        for (unsigned i = 0; i < ti.lfos.size(); ++i) {
            const auto prefix = "tiModulation.lfo" + std::to_string(i);
            auto& lfo = ti.lfos[i];
            visit(prefix + ".envelope", lfo.envelope); visit(prefix + ".mono", lfo.mono);
            visit(prefix + ".contour", lfo.contour); visit(prefix + ".keyFollow", lfo.keyFollow);
            visit(prefix + ".trigger", lfo.trigger); visit(prefix + ".fade", lfo.fade);
            visit(prefix + ".destination", lfo.destination); visit(prefix + ".amount", lfo.amount);
            if (i < 2) visit(prefix + ".extraWave", lfo.extraWave);
        }
        for (unsigned i = 0; i < ti.lfo1Depths.size(); ++i) {
            const auto index = std::to_string(i);
            visit("tiModulation.lfo1Depth" + index, ti.lfo1Depths[i]);
            visit("tiModulation.lfo2Depth" + index, ti.lfo2Depths[i]);
        }
        for (unsigned i = 0; i < ti.softDestinations.size(); ++i) {
            const auto index = std::to_string(i);
            visit("tiModulation.softDestination" + index, ti.softDestinations[i]);
            visit("tiModulation.softName" + index, ti.softNames[i]);
        }
        visit("tiModulation.portamento", ti.portamento); visit("tiModulation.noiseColor", ti.noiseColor);
        visit("tiModulation.bendUp", ti.bendUp); visit("tiModulation.bendDown", ti.bendDown);
        visit("tiModulation.benderScale", ti.benderScale);
        visit("tiModulation.classicFmSource", ti.classicFmSource);
        visit("tiModulation.classicFmAmount", ti.classicFmAmount);
        visit("tiModulation.filterFmDepth", ti.filterFmDepth);
        visit("tiModulation.filterOsc2PitchDepth", ti.filterOsc2PitchDepth);
        visit("tiModulation.pulseWidthVelocity", ti.pulseWidthVelocity);
        visit("tiModulation.velocityFmDepth", ti.velocityFmDepth);
        visit("tiModulation.punch", ti.punch);
        visit("tiModulation.shapeVelocity0",ti.shapeVelocity[0]);
        visit("tiModulation.shapeVelocity1",ti.shapeVelocity[1]);
        visit("tiModulation.panoramaVelocity",ti.panoramaVelocity);
        visit("tiModulation.unisonLfoPhase",ti.unisonLfoPhase);
        visit("tiModulation.lfo3Rate", ti.lfo3Rate); visit("tiModulation.lfo3Wave", ti.lfo3Wave);
        visit("tiModulation.lfo3Sync", ti.lfo3Sync); visit("tiModulation.lfo3Beats", ti.lfo3Beats);
    }
}
inline bool validDiscreteField(const std::string& name, double value) {
    if(name==modEnvelopeSlopeFields[0] || name==modEnvelopeSlopeFields[1])
        return value>=0 && value<=127 && value==std::floor(value);
    if(name=="ti2OriginalPresent")return value==0 || value==1;
    if(name.rfind("ti2OriginalRaw",0)==0)return value>=0 && value<=127 && value==std::floor(value);
    if(name=="ti2ControlSmoothMode")return value>=0 && value<=20 && value==std::floor(value);
    if(name=="ti2PatchVolumeRaw")return value>=0 && value<=127 && value==std::floor(value);
    if(name=="filterSlopeOverrides")return value>=0 && value<=3 && value==std::floor(value);
    if (name == "keyMode") return value >= 0 && value <= 5 && std::floor(value) == value;
    if (name == "matrixMode") return value >= 0 && value <= int(MatrixMode::native) && std::floor(value)==value;
    if (name == "tiModulation.portamento" || name == "tiModulation.bendUp" || name == "tiModulation.bendDown")
        return value >= 0 && value <= 127 && std::floor(value) == value;
    if (name == "tiModulation.benderScale") return value == 0 || value == 1;
    if (name=="tiModulation.shapeVelocity0" || name=="tiModulation.shapeVelocity1" || name=="tiModulation.panoramaVelocity" || name=="tiModulation.unisonLfoPhase")
        return value>=0 && value<=127 && std::floor(value)==value;
    if (name.rfind("tiModulation.", 0) == 0) {
        if (name.find(".slot") != std::string::npos) {
            if (name.find(".source") != std::string::npos) return value >= 0 && value < 40;
            if (name.find(".amount") != std::string::npos) return value >= -64 && value <= 63;
            return value >= 0 && value < 128;
        }
        if (name.find(".extraWave") != std::string::npos) return value >= 0 && value <= 63;
        if (name == "tiModulation.classicFmSource") return value >= 0 && value <= 6;
        if (name == "tiModulation.filterFmDepth" || name == "tiModulation.velocityFmDepth" ||
            name == "tiModulation.filterOsc2PitchDepth" || name == "tiModulation.pulseWidthVelocity")
            return value >= -64 && value <= 63;
        if (name == "tiModulation.lfo3Wave") return value >= 0 && value <= 67;
        if (name == "tiModulation.lfo2.destination") return value >= 0 && value <= 6;
        if (name == "tiModulation.lfo2.amount") return value >= 0 && value <= 127;
        if (name.find("Depth") != std::string::npos || name.find(".amount") != std::string::npos ||
            name.find(".contour") != std::string::npos) return value >= -64 && value <= 63;
        if (name.rfind("tiModulation.lfo", 0) == 0 &&
            (name.find(".trigger") != std::string::npos || name.find(".keyFollow") != std::string::npos ||
             name.find(".fade") != std::string::npos || name.find(".destination") != std::string::npos))
            return value >= 0 && value < 128;
        return true;
    }
#define VIRION_VALIDATE_FX(type,field,initial,low,high) if(name=="effects." #field) return value>=low&&value<=high;
    VIRION_EXTENDED_EFFECT_FIELDS(VIRION_VALIDATE_FX)
    VIRION_TI_PHASER_FIELDS(VIRION_VALIDATE_FX)
    VIRION_TI_EQUALIZER_FIELDS(VIRION_VALIDATE_FX)
    VIRION_TI_CHARACTER_FIELDS(VIRION_VALIDATE_FX)
    VIRION_TI_DISTORTION_FIELDS(VIRION_VALIDATE_FX)
#undef VIRION_VALIDATE_FX
    if (name.compare(0, 9, "wavetable") == 0 && name.size() >= 3 && name.substr(name.size()-3) == ".id")
        return value >= 0 && value <= 99 && std::floor(value) == value;
    if (name.compare(0, 7, "classic") == 0 && name.size() >= 3 && name.substr(name.size()-3) == ".id")
        return value >= 0 && value <= 63 && std::floor(value) == value;
    if (name == "arpeggiator.pattern") return value >= 0 && value <= 63;
    if (name == "arpeggiator.octaves") return value >= 1 && value <= 4;
    if (name == "arpeggiator.clock") return value >= 0 && value <= 17;
    if (name == "arpeggiator.userLength") return value >= 1 && value <= 32;
    return true;
}
template<class T> constexpr int enumMaximum() {
    if constexpr (std::is_same_v<T, Waveform>) return static_cast<int>(Waveform::classic);
    else if constexpr (std::is_same_v<T, Oscillator3Routing>) return static_cast<int>(Oscillator3Routing::classic);
    else if constexpr (std::is_same_v<T, ArpMode>) return static_cast<int>(ArpMode::matrix);
    else if constexpr (std::is_same_v<T, FmMode>) return static_cast<int>(FmMode::exponential);
    else if constexpr (std::is_same_v<T, SubWaveform>) return static_cast<int>(SubWaveform::triangle);
    else if constexpr (std::is_same_v<T, UnisonCount>) return 8;
    else if constexpr (std::is_same_v<T, FilterMode>) return static_cast<int>(FilterMode::analog4);
    else if constexpr (std::is_same_v<T, FilterRouting>) return static_cast<int>(FilterRouting::split);
    else if constexpr (std::is_same_v<T, MatrixMode>) return static_cast<int>(MatrixMode::native);
    else if constexpr (std::is_same_v<T, LfoWave>) return 4;
    else if constexpr (std::is_same_v<T, ModSource>) return static_cast<int>(ModSource::arpeggiator);
    else return static_cast<int>(ModDestination::none);
}
template<class T> bool assign(T& target, double value) {
    if (!std::isfinite(value)) return false;
    if constexpr (std::is_same_v<T, double>) target = value;
    else if constexpr (std::is_same_v<T, bool>) {
        if (value != 0.0 && value != 1.0) return false;
        target = value != 0.0;
    } else if constexpr (std::is_integral_v<T>) {
        if (value < (std::is_signed_v<T> ? -64 : 0) || value > 127 || std::floor(value) != value) return false;
        target = static_cast<T>(value);
    } else {
        if (value < (std::is_same_v<T, UnisonCount> ? 1.0 : 0.0) || value > enumMaximum<T>() || std::floor(value) != value) return false;
        target = static_cast<T>(static_cast<int>(value));
    }
    return true;
}

inline bool readPresetField(const char* line, std::string& key, double& value) {
    std::istringstream row(line);
    row.imbue(std::locale::classic());
    std::string extra;
    return (row >> key >> value) && !(row >> extra);
}

inline std::string_view retiredFlatModulationField(std::string_view key) noexcept {
    if (key.substr(0,3)!="mod") return {};
    const auto dot=key.find('.',3);
    if (dot!=4 && dot!=5) return {};
    const auto first=key[3];
    if (first<'0' || first>'9') return {};
    if (dot==5 && (first<'1' || first>'3' || key[4]<'0' || key[4]>'9' || (first=='3' && key[4]>'1')))
        return {};
    const auto field=key.substr(dot+1);
    return field=="source" || field=="destination" || field=="amount" ? field : std::string_view{};
}

inline bool validRetiredFlatModulationValue(std::string_view field, double value) noexcept {
    if (field=="amount") return std::isfinite(value);
    const int maximum = field=="source" ? int(ModSource::arpeggiator) : int(ModDestination::classicShape3);
    return value>=0. && value<=maximum && std::floor(value)==value;
}

inline const std::map<std::string,double>& sparsePresetDefaults() {
    static const auto defaults=[] {
        std::map<std::string,double> values;
        std::istringstream input(presetV3Defaults);
        input.imbue(std::locale::classic());
        std::string key;
        double value;
        while(input>>key>>value) values.emplace(key,value);
        values.emplace("keyMode",0);
        values.emplace("ti2OriginalPresent",0);
        for(std::size_t ordinal=0;ordinal<ti2::originalParameterCount;++ordinal)
            values.emplace("ti2OriginalRaw"+std::to_string(ordinal),0);
        values.emplace("ti2ControlSmoothMode",0);
        values.emplace("ti2PatchVolumeControls",0);
        values.emplace("ti2PatchVolumeRaw",127);
        values.emplace("oscillator3Routing",0);
        values.emplace("ti2Filter1CarrierHz",0);
        values.emplace("filterSlopeOverrides",0);
        values.emplace("tiModulation.shapeVelocity0",64);
        values.emplace("tiModulation.shapeVelocity1",64);
        values.emplace("tiModulation.panoramaVelocity",64);
        values.emplace("tiModulation.unisonLfoPhase",64);
        for(const char* key:modEnvelopeSlopeFields)values.emplace(key,64);
#define VIRION_DEFAULT_EQ_BAND(type,name,value,low,high) values.emplace("effects." #name,value);
        VIRION_EQ_BAND_ENABLE_FIELDS(VIRION_DEFAULT_EQ_BAND)
#undef VIRION_DEFAULT_EQ_BAND
#define VIRION_DEFAULT_TI_PHASER(type,name,value,low,high) values.emplace("effects." #name,value);
        VIRION_TI_PHASER_FIELDS(VIRION_DEFAULT_TI_PHASER)
#undef VIRION_DEFAULT_TI_PHASER
#define VIRION_DEFAULT_TI_EQUALIZER(type,name,value,low,high) values.emplace("effects." #name,value);
        VIRION_TI_EQUALIZER_FIELDS(VIRION_DEFAULT_TI_EQUALIZER)
#undef VIRION_DEFAULT_TI_EQUALIZER
#define VIRION_DEFAULT_TI_CHARACTER(type,name,value,low,high) values.emplace("effects." #name,value);
        VIRION_TI_CHARACTER_FIELDS(VIRION_DEFAULT_TI_CHARACTER)
#undef VIRION_DEFAULT_TI_CHARACTER
#define VIRION_DEFAULT_TI_DISTORTION(type,name,value,low,high) values.emplace("effects." #name,value);
        VIRION_TI_DISTORTION_FIELDS(VIRION_DEFAULT_TI_DISTORTION)
#undef VIRION_DEFAULT_TI_DISTORTION
        ModMatrix matrix{};
        visitModulationMatrix(matrix,[&](const auto& name,const auto& field) {
            values.emplace(name,static_cast<double>(field));
        });
        return values;
    }();
    return defaults;
}
}

namespace detail {
template<class Present> void reconcileModEnvelopeSlopes(Patch& patch,Present present) {
    for(unsigned i=0;i<modEnvelopeSlopeFields.size();++i) {
        const unsigned slope=patch.modulationEnvelopeSlopes[i];
        ti2::setModulationEnvelopeSlope(patch,i,present(modEnvelopeSlopeFields[i]) ? slope :
            patch.ti2OriginalParameters.read(ti2::modulationEnvelopeSlopeOrdinals[i]).value_or(slope));
    }
}

inline bool writePreset(std::ostream& output, Patch patch, bool sparse) {
    if (static_cast<int>(patch.unison) < 1 || static_cast<int>(patch.unison) > 8) return false;
    bool discreteValid = true;
    detail::visitPatch(patch, [&discreteValid](const auto& name, auto& field) {
        if (!detail::validDiscreteField(name, static_cast<double>(field))) discreteValid = false;
    });
    if (!discreteValid) return false;
    patch = sanitized(patch, 192000.0);
    reconcileModEnvelopeSlopes(patch,[](const char*){return true;});
    bool valid = true;
    detail::visitPatch(patch, [&valid](const auto&, auto& field) {
        auto copy = field; if (!detail::assign(copy, static_cast<double>(field))) valid = false;
    });
    if (!valid) return false;
    std::ostringstream text;
    text.imbue(std::locale::classic()); text << (sparse?"VirionPatch 3\n":"VirionPatch 2\n") << std::setprecision(17);
    const auto& defaults=sparsePresetDefaults();
    bool hasMatrix=false;
    visitModulationMatrix(patch.modulationMatrix,[&](const auto& name,const auto& field) {
        const double value=static_cast<double>(field);
        const double initial=defaults.at(name);
        hasMatrix=hasMatrix || value!=initial || std::signbit(value)!=std::signbit(initial);
    });
    detail::visitPatch(patch, [&](const auto& name, auto& field) {
        const double value=static_cast<double>(field);
        if(!sparse && !hasMatrix && isModulationMatrixField(name))return;
        if(sparse) {
            const auto entry=defaults.find(name);
            if(entry==defaults.end()){valid=false;return;}
            if(entry->second==value && std::signbit(entry->second)==std::signbit(value))return;
        }
        text << name << ' ' << value << '\n';
    });
    if(!valid)return false;
    output << text.str(); return static_cast<bool>(output);
}

inline bool readSparsePreset(std::istream& input, Patch& destination, std::string* error) {
    const auto fail=[error](const char* reason){if(error)*error=reason;return false;};
    const auto& defaults=sparsePresetDefaults();
    std::map<std::string,double> overrides;
    std::size_t retired=0;
    char line[256]{};
    while(input.getline(line,sizeof(line))) {
        std::string key;
        double value=0;
        if(!readPresetField(line,key,value))return fail("Malformed preset field");
        const auto old=retiredFlatModulationField(key);
        if (!old.empty()) {
            if (!validRetiredFlatModulationValue(old,value)) return fail("Invalid legacy modulation field");
            ++retired;
        } else if(defaults.find(key)==defaults.end())return fail("Unknown preset field");
        if(!overrides.emplace(std::move(key),value).second)return fail("Duplicate preset field");
    }
    if(input.bad() || (!input.eof() && input.fail()))return fail("Preset read failed or line too long");
    Patch candidate;
    size_t resolved=0;
    bool valid=true;
    visitPatch(candidate,[&](const auto& name,auto& field) {
        const auto base=defaults.find(name);
        if(base==defaults.end())return;
        const auto override=overrides.find(name);
        const double value=override==overrides.end()?base->second:override->second;
        resolved+=override!=overrides.end();
        if(!validDiscreteField(name,value) || !assign(field,value))valid=false;
    });
    if(!valid || resolved!=overrides.size()-retired)return fail("Unknown field or invalid value");
    candidate.ti2FilterEnvelopeControls[3]=candidate.filterEnvelopeSlope;
    reconcileModEnvelopeSlopes(candidate,[&](const char* key){return overrides.count(key)!=0;});
    destination=sanitized(candidate,192000.0);
    if(error)error->clear();
    return true;
}
} // namespace detail

// Keep the complete writer for existing projects and reproducible fixtures.
inline bool savePreset(std::ostream& output, Patch patch) {return detail::writePreset(output,patch,false);}
inline bool saveSparsePreset(std::ostream& output, Patch patch) {return detail::writePreset(output,patch,true);}

inline bool loadPreset(std::istream& input, Patch& destination, std::string* error = nullptr) {
    const auto fail = [error](const char* reason) { if (error) *error = reason; return false; };
    char line[256]{};
    if (!input.getline(line, sizeof(line))) return fail("Missing preset header");
    std::string header(line); if (!header.empty() && header.back() == '\r') header.pop_back();
    if (header == "VirionPatch 3") return detail::readSparsePreset(input,destination,error);
    if (header != "VirionPatch 1" && header != "VirionPatch 2") return fail("Unsupported preset format or version");
    const bool advanced = header == "VirionPatch 2";
    Patch candidate;
    std::size_t expected = 0;
    detail::visitPatch(candidate, [&expected](const auto&, auto&) { ++expected; }, advanced);
    std::set<std::string> seen;
    std::size_t retired=0;
    bool legacyFilterSlope=false;std::uint8_t legacySlope=64;
    while (input.getline(line, sizeof(line))) {
        std::string key; double value = 0;
        if (!detail::readPresetField(line,key,value)) return fail("Malformed preset field");
        if (!seen.insert(key).second) return fail("Duplicate preset field");
        const auto old=detail::retiredFlatModulationField(key);
        if (!old.empty()) {
            if (!detail::validRetiredFlatModulationValue(old,value)) return fail("Invalid legacy modulation field");
            ++retired;
            continue;
        }
        // Oscillator-branch presets stored raw57 in slot3 before the MPC
        // control became canonical. Accept that legacy name without creating
        // another serialized parameter or changing an existing MPC identity.
        if(advanced && key=="ti2FilterEnvelope3") {
            if(!detail::assign(legacySlope,value))return fail("Invalid legacy filter slope");
            legacyFilterSlope=true;continue;
        }
        bool found = false, valid = true;
        detail::visitPatch(candidate, [&](const auto& name, auto& field) {
            if (name == key) { found = true; valid = detail::validDiscreteField(name, value) && detail::assign(field, value); }
        }, advanced);
        if (!found || !valid) return fail("Unknown field or invalid value");
    }
    if (input.bad() || (!input.eof() && input.fail())) return fail("Preset read failed or line too long");
    if(legacyFilterSlope) {
        if(seen.count("filterEnvelopeSlope") && candidate.filterEnvelopeSlope!=legacySlope)
            return fail("Conflicting filter envelope slope fields");
        candidate.filterEnvelopeSlope=legacySlope;seen.erase("ti2FilterEnvelope3");
    }
    candidate.ti2FilterEnvelopeControls[3]=candidate.filterEnvelopeSlope;
    // Earlier version 1 files predate independent tuning/width; the first
    // version 2 files likewise predate the second pulse-width field.
    if (!seen.count("pulseWidth2")) { --expected; candidate.pulseWidth2 = candidate.pulseWidth; }
    if (advanced && std::none_of(seen.begin(),seen.end(),[](const auto& key){return key.rfind("tiModulation.",0)==0;}))
        detail::visitPatch(candidate,[&](const std::string& key, const auto&){if(key.rfind("tiModulation.",0)==0)--expected;});
    else if (advanced) {
        if (!seen.count("tiModulation.benderScale")) --expected;
        if (!seen.count("tiModulation.filterOsc2PitchDepth")) --expected;
        if (!seen.count("tiModulation.pulseWidthVelocity")) --expected;
        if (!seen.count("tiModulation.portableFixedLfo")) --expected;
        for(const auto* key:{"tiModulation.shapeVelocity0","tiModulation.shapeVelocity1","tiModulation.panoramaVelocity","tiModulation.unisonLfoPhase"})
            if(!seen.count(key))--expected;
    }
    if (advanced && !seen.count("keyMode")) --expected;
    if(advanced) {
        std::size_t originalFields=seen.count("ti2OriginalPresent");
        for(std::size_t ordinal=0;ordinal<ti2::originalParameterCount;++ordinal)
            originalFields+=seen.count("ti2OriginalRaw"+std::to_string(ordinal));
        if(originalFields==0)expected-=ti2::originalParameterCount+1;
        else if(originalFields!=ti2::originalParameterCount+1)return fail("Incomplete original TI2 parameter data");
    }
    if (advanced && !seen.count("ti2ControlSmoothMode")) --expected;
    if (advanced && !seen.count("ti2PatchVolumeControls") && !seen.count("ti2PatchVolumeRaw"))expected-=2;
    else if (advanced && seen.count("ti2PatchVolumeControls")!=seen.count("ti2PatchVolumeRaw"))return fail("Incomplete TI2 Patch Volume provenance");
    if (advanced && !seen.count("matrixMode")) --expected;
    if (advanced && !seen.count("oscillator3Routing")) --expected;
    if (advanced && !seen.count("subWaveform")) --expected;
    if (advanced && !seen.count("amplitudeVelocityAmount")) --expected;
    if(advanced && std::none_of(seen.begin(),seen.end(),detail::isModulationMatrixField))expected-=detail::modMatrixFieldCount;
    if (!advanced) {
        if (!seen.count("oscillator1Semitones")) --expected;
        if (!seen.count("oscillator2Semitones")) --expected;
    }
    if(advanced)for(const char* key:{"filter1EnvelopeOctaves","filter2EnvelopeOctaves","filter1EnvelopePositive","filter2EnvelopePositive","filter1KeyTracking","filter2KeyTracking","filterKeytrackBase","filterCutoffLink","filter2OffsetSemitones","filter1VelocityEnvelope","filter2VelocityEnvelope","filter1VelocityResonance","filter2VelocityResonance","filterEnvelopeSlope","filterSaturation"})if(!seen.count(key))--expected;
    if(advanced && !seen.count("oscillatorSectionGain"))--expected;
    if(advanced) {
        unsigned effectFields=0;
        unsigned distortionFields=0;
#define VIRION_COUNT_TI_DISTORTION(type,name,value,low,high) distortionFields+=seen.count("effects." #name)!=0;
        VIRION_TI_DISTORTION_FIELDS(VIRION_COUNT_TI_DISTORTION)
#undef VIRION_COUNT_TI_DISTORTION
        if(!distortionFields)expected-=ti2DistortionFieldCount;
        else if(distortionFields==ti2DistortionLegacyFieldCount &&
                seen.count("effects.ti2DistortionQualityValid") && seen.count("effects.ti2DistortionQualityRaw"))
            expected-=ti2DistortionFieldCount-ti2DistortionLegacyFieldCount;
        else if(distortionFields!=ti2DistortionFieldCount)return fail("Incomplete original distortion controls");
        unsigned phaserFields=0;
#define VIRION_COUNT_TI_PHASER(type,name,value,low,high) phaserFields+=seen.count("effects." #name)!=0;
        VIRION_TI_PHASER_FIELDS(VIRION_COUNT_TI_PHASER)
#undef VIRION_COUNT_TI_PHASER
        if(!phaserFields)expected-=ti2PhaserFieldCount;
        else if(phaserFields!=ti2PhaserFieldCount)return fail("Incomplete original Phaser controls");
        unsigned characterFields=0;
#define VIRION_COUNT_TI_CHARACTER(type,name,value,low,high) characterFields+=seen.count("effects." #name)!=0;
        VIRION_TI_CHARACTER_FIELDS(VIRION_COUNT_TI_CHARACTER)
#undef VIRION_COUNT_TI_CHARACTER
        if(!characterFields)expected-=ti2CharacterFieldCount;
        else if(characterFields!=ti2CharacterFieldCount)return fail("Incomplete original Character controls");
        unsigned equalizerFields=0;
#define VIRION_COUNT_TI_EQUALIZER(type,name,value,low,high) equalizerFields+=seen.count("effects." #name)!=0;
        VIRION_TI_EQUALIZER_FIELDS(VIRION_COUNT_TI_EQUALIZER)
#undef VIRION_COUNT_TI_EQUALIZER
        if(!equalizerFields)expected-=ti2EqualizerFieldCount;
        else if(equalizerFields!=ti2EqualizerFieldCount)return fail("Incomplete original EQ controls");
#define VIRION_COUNT_PRESENT_FX(type,name,value,low,high) effectFields+=seen.count("effects." #name)!=0;
        VIRION_EXTENDED_EFFECT_FIELDS(VIRION_COUNT_PRESENT_FX)
#undef VIRION_COUNT_PRESENT_FX
        unsigned bypassFields=0;
#define VIRION_COUNT_PRESENT_FX_BYPASS(type,name,value,low,high) bypassFields+=seen.count("effects." #name)!=0;
        VIRION_EFFECT_BYPASS_FIELDS(VIRION_COUNT_PRESENT_FX_BYPASS)
#undef VIRION_COUNT_PRESENT_FX_BYPASS
        if(!bypassFields)expected-=effectBypassFieldCount;
        else if(bypassFields!=effectBypassFieldCount)return fail("Incomplete effect bypass controls");
        unsigned bandFields=0;
#define VIRION_COUNT_PRESENT_EQ_BAND(type,name,value,low,high) bandFields+=seen.count("effects." #name)!=0;
        VIRION_EQ_BAND_ENABLE_FIELDS(VIRION_COUNT_PRESENT_EQ_BAND)
#undef VIRION_COUNT_PRESENT_EQ_BAND
        if(!bandFields)expected-=eqBandEnableFieldCount;
        else if(bandFields!=eqBandEnableFieldCount)return fail("Incomplete EQ band enable controls");
        constexpr unsigned originalFields=extendedEffectFieldCount-effectBypassFieldCount-eqBandEnableFieldCount;
        if(!effectFields)expected-=originalFields;
        else if(effectFields-bypassFields-bandFields!=originalFields)return fail("Incomplete extended effect controls");
    }
    if(advanced && !seen.count("analogDriveRaw"))--expected;
    if(advanced && !seen.count("filterSlopeOverrides"))--expected;
    if(advanced && !seen.count("ti2ClassicFilters"))--expected;
    if(advanced && !seen.count("ti2Serial6"))--expected;
    if(advanced && !seen.count("ti2ParallelMix"))--expected;
    if(advanced && !seen.count("ti2Amplitude") &&
       std::none_of(seen.begin(),seen.end(),[](const auto& key){return key.rfind("ti2Amplitude",0)==0&&key.rfind("ti2AmplitudeVelocity",0)!=0;}))expected-=6;
    if(advanced) {
        const bool any=std::any_of(seen.begin(),seen.end(),[](const auto& key){return key.rfind("ti2FilterEnvelope",0)==0;});
        if(!any && !legacyFilterSlope)expected-=5;
        else for(const char* key:{"ti2FilterEnvelope","ti2FilterEnvelope0","ti2FilterEnvelope1","ti2FilterEnvelope2","ti2FilterEnvelope4"})if(!seen.count(key))return fail("Incomplete TI2 filter envelope metadata");
    }
    if(advanced)for(std::size_t i=0;i<3;++i)if(!seen.count("wavetable"+std::to_string(i)+".sharpness")) {
        --expected;candidate.wavetableSharpness[i]=candidate.wavetableInterpolation[i]?0:127;
    }
    if(advanced && std::none_of(seen.begin(),seen.end(),[](const auto& key){return key.rfind("hyper",0)==0;}))expected-=12;
    else if(advanced)for(unsigned i=0;i<3;++i)if(!seen.count("hyper"+std::to_string(i)+".sync"))--expected;
    if(advanced&&!seen.count("ti2WavePhase")&&!seen.count("ti2WaveFmAmount")&&
       !seen.count("ti2WaveFmMode")&&!seen.count("ti2OscInitPhase"))expected-=4;
    if(advanced && std::none_of(seen.begin(),seen.end(),[](const auto& key){return key.rfind("wavePWM",0)==0;}))expected-=9;
    if(advanced&&std::none_of(seen.begin(),seen.end(),[](const auto& key){return key.rfind("grain",0)==0;}))expected-=12;
    if(advanced&&!seen.count("ti2LevelCalibration"))--expected;
    if(advanced&&!seen.count("ti2OscillatorMix"))--expected;
    if(advanced&&!seen.count("ti2ClassicSourceGain"))--expected;
    if(advanced&&!seen.count("ti2OutputHighpass"))--expected;
    if(advanced&&!seen.count("ti2WaveBootstrap"))--expected;
    if(advanced&&!seen.count("ti2ClassicPulseWidth"))--expected;
    if(advanced&&!seen.count("ti2UnisonMix")&&!seen.count("ti2PanRaw")&&!seen.count("ti2UnisonSpreadRaw"))expected-=3;
    if(advanced&&!seen.count("ti2ClassicCoupled"))--expected;
    if(advanced&&!seen.count("ti2Filter1CarrierHz"))--expected;
    if(advanced&&!seen.count("ti2PitchControls")&&!seen.count("ti2CoarseRaw0")&&!seen.count("ti2CoarseRaw1")&&!seen.count("ti2KeyfollowRaw0")&&!seen.count("ti2KeyfollowRaw1")&&!seen.count("ti2TransposeRaw")&&!seen.count("ti2FineRaw")&&!seen.count("ti2UnisonDetuneRaw"))expected-=8;
    if(advanced&&(seen.count("ti2AmplitudeVelocity")!=seen.count("ti2AmplitudeVelocityDepth")))return fail("Incomplete TI2 amplitude-velocity controls");
    if(advanced&&!seen.count("ti2AmplitudeVelocity"))expected-=2;
    if(advanced) {
        unsigned blends=0;for(unsigned i=0;i<3;++i)blends+=seen.count("classic"+std::to_string(i)+".blend")!=0;
        if(!blends)expected-=3;
        else if(blends!=3)return fail("Incomplete classic spectral blends");
    }
    if(advanced) {
        unsigned fields=0;for(unsigned i=0;i<2;++i){fields+=seen.count("classic"+std::to_string(i)+".keyFollow")!=0;fields+=seen.count("classic"+std::to_string(i)+".keyFollowOverride")!=0;}
        if(!fields)expected-=4;
        else if(fields!=4)return fail("Incomplete classic key follow controls");
    }
    for(const char* key:detail::modEnvelopeSlopeFields)if(!seen.count(key))--expected;
    if (seen.size()-retired != expected) return fail("Incomplete preset");
    detail::reconcileModEnvelopeSlopes(candidate,[&](const char* key){return seen.count(key)!=0;});
    destination = sanitized(candidate, 192000.0);
    if (error) error->clear();
    return true;
}
} // namespace virion

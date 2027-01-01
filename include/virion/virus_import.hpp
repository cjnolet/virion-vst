#pragma once
#include "patch.hpp"
#include "virus_sysex.hpp"
#include "virus_calibration.hpp"
#include "virus_performance.hpp"
#include "ti2_classic_controls.hpp"
#include "ti2_filterbank_carrier.hpp"
#include "ti2_equalizer_parameters.hpp"
#include "ti2_character_parameters.hpp"
#include "ti2_envelope_parameters.hpp"
#include "ti2_distortion_parameters.hpp"

namespace virion {
// Filter Bank carrier measurements follow a two-step exponential table.
// The center interval interpolates between zero and the first 8-step anchor.
inline double virusFilterBankShiftHz(unsigned raw) {
    return ti2::filterBankCarrierHz(raw);
}
// TI EQ gain controls use quarter-dB steps and expand the final MIDI value
// to +16 dB. This maps imported controls only; native EQ keeps its wider range.
inline double virusEqGainDb(unsigned raw) {
    return ti2::equalizer::gainDisplay(raw);
}
// Filter cutoff carriers hold the original 7-bit control on a ten-octave scale.
inline double virusFilterCutoff(unsigned raw) {
    return 20.0*std::exp2(10.0*(std::min(raw,127u)/127.0));
}
// Nominal TI2 Low EQ frequencies (Hz), one value per pair of raw steps.
// The original gain-dependent shelf shape is separate from this import unit conversion.
inline double virusEqLowFrequencyHz(unsigned raw) {
    return ti2::equalizer::lowFrequencyDisplay(raw);
}
inline bool usesLegacyTIParameterLayout(const VirusSingle& source) {
    return source.parameterCount==512 && (source.parameters[0]==9 || source.parameters[0]==10);
}

// Playback view of the recovered TI2 OS5.1.7 v9/v10/v11 -> v12 upgrade.
// Never rewrite the caller's source or infer upgrades for other versions.
inline VirusSingle canonicalTIParameterView(VirusSingle source) {
    auto& p=source.parameters;
    if(source.parameterCount!=512 || p[0]<9 || p[0]>11)return source;
    if(p[0]<10) {
        p[0]=10;
        if(p[255]>=2)p[255]=0;
        if(p[228]<18)p[329]=127;
        if(p[228]<20)p[330]=64;
        if(p[275]<3)p[281]=64;
    }
    if(p[0]<11) {
        p[0]=11;
        p[103]=1;p[104]=127;p[128]=64;p[50]=p[38];
        for(unsigned i=0;i<6;++i)p[504+i]=p[97+i];
        p[143]=p[129];
    }
    if(p[0]<12) {
        p[0]=12;
        constexpr std::array<std::uint8_t,10> envelopes{{20,70,0,64,70,20,70,0,64,70}};
        std::copy(envelopes.begin(),envelopes.end(),p.begin()+336);
    }
    return source;
}
inline VirusSingle unisonParameterView(VirusSingle source) {return canonicalTIParameterView(source);}
struct VirusImport {
    VirusSingle source; // Retain every original parameter for lossless SysEx export.
    Patch patch;
    double tempo = 120.0;
    std::vector<std::string> warnings;
    std::vector<std::size_t> unmappedParameters;
    VirusPerformance performance;
};

// Parameter projection retains the compatibility carriers used by the existing
// renderer. It is not evidence of a fully reconstructed TI2 audio path.
namespace detail {
template<bool Diagnostics> inline VirusImport projectVirusSingle(const VirusSingle& original) {
    VirusImport result; result.source = original;
    const auto source = canonicalTIParameterView(original);
    auto& patch = result.patch;
    if(source.parameterCount==ti2::originalParameterCount) {
        patch.ti2OriginalParameters.present=true;
        patch.ti2OriginalParameters.values=source.parameters;
    }
    std::array<bool, 512> mapped{};
    const bool legacyLayout=usesLegacyTIParameterLayout(original);
    const auto get = [&](std::size_t offset) -> unsigned {
        if (offset >= source.parameterCount || offset >= source.parameters.size()) return 0;
        std::size_t origin=offset;
        if(legacyLayout) {
            if(offset==50)origin=38;
            else if(offset==143)origin=129;
            else if(offset>=504 && offset<=509)origin=97+offset-504;
        }
        mapped[origin] = true; return source.parameters[offset];
    };
#define VIRION_TI_IMPORT_WARNING(message) do { if constexpr (Diagnostics) result.warnings.emplace_back(message); } while(false)
    if(original.parameterCount==512 && original.parameters[0]>=9 && original.parameters[0]<=11)
        VIRION_TI_IMPORT_WARNING("Legacy TI encoding upgraded through the recovered v12 parameter view; native DSP remains approximate.");
    VIRION_TI_IMPORT_WARNING("Approximate playback: native Virion algorithms and scales do not reproduce the Virus TI DSP.");
    VIRION_TI_IMPORT_WARNING("Only the documented subset is mapped; unhandled parameters remain in the retained SysEx source.");
    if(source.parameterCount==512) {
        result.performance.present = true;
        constexpr std::array<std::size_t,3> destinations{{190,191,284}};
        for(std::size_t i=0;i<destinations.size();++i) {
            const auto name = get(179+i), target = get(destinations[i]);
            patch.tiModulation.softNames[i] = name;
            patch.tiModulation.softDestinations[i] = target;
            result.performance.softKnobs[i] = {std::uint8_t(name), std::uint8_t(target)};
        }
        patch.ti2PanRaw=static_cast<uint8_t>(get(10));patch.ti2UnisonSpreadRaw=static_cast<uint8_t>(get(506));
        patch.tiModulation.unisonLfoPhase=static_cast<std::uint8_t>(get(507));
        patch.ti2PitchControls=true;patch.ti2TransposeRaw=static_cast<uint8_t>(get(93));patch.ti2FineRaw=static_cast<uint8_t>(get(26));patch.ti2UnisonDetuneRaw=static_cast<uint8_t>(get(505));patch.ti2OscInitPhase=static_cast<uint8_t>(get(163));
        patch.ti2CoarseRaw={static_cast<uint8_t>(get(20)),static_cast<uint8_t>(get(25))};
        patch.ti2KeyfollowRaw={static_cast<uint8_t>(get(21)),static_cast<uint8_t>(get(31))};
        // The recovered sum/pan/taper law is independent of oscillator phase.
        // Free-running oscillators retain their allocation/initialization path;
        // they must not acquire the native synth's divide-by-lane-count mixer.
        patch.ti2UnisonMix=true;
        if(patch.ti2OscInitPhase!=0) {
            patch.unisonPhaseSpread=0;
        }
        patch.ti2ClassicPulseWidth=true;patch.ti2WaveBootstrap=true;patch.ti2OutputHighpass=true;patch.ti2OscillatorMix=true;patch.ti2ClassicSourceGain=true;
        patch.ti2AmplitudeVelocity=true;patch.ti2AmplitudeVelocityDepth=static_cast<std::uint8_t>(get(188));
        patch.tiModulation.shapeVelocity={{std::uint8_t(get(175)),std::uint8_t(get(176))}};
        patch.tiModulation.panoramaVelocity=std::uint8_t(get(189));
        patch.ti2LevelCalibration=(source.parameters[286]>=1&&source.parameters[286]<=7)||(source.parameters[291]>=1&&source.parameters[291]<=7);
        if(patch.ti2LevelCalibration)VIRION_TI_IMPORT_WARNING("Original-resource oscillator playback uses a shared level calibration relative to the classic volume scale; the full firmware gain chain is not reconstructed.");
    }
    if(source.parameterCount==512) {
        patch.ti2WavePhase=(source.parameters[286]>=2&&source.parameters[286]<=7) ||
                          (source.parameters[291]>=2&&source.parameters[291]<=7);
        // A27 and A162 keep their values when OSC2 changes algorithm.
        patch.ti2WaveFmAmount=patch.hyperSync[1]=static_cast<uint8_t>(get(27));
        patch.ti2WaveFmMode=static_cast<uint8_t>(std::min(get(162),1u));
    }
    const auto normal = [](unsigned value) { return value / 127.0; };
    const auto bipolar = [](unsigned value) { return (static_cast<double>(value) - 64.0) / 64.0; };
    const auto seconds = [&](unsigned value) { return (std::exp2(14.0 * normal(value)) - 1.0) * 0.001; };
    const auto cutoff = [&](unsigned value) { return 20.0 * std::exp2(10.0 * normal(value)); };
    const auto envelope = [&](std::size_t offset) {
        return EnvelopeSettings{seconds(get(offset)), seconds(get(offset+1)), normal(get(offset+2)), seconds(get(offset+4))};
    };
    const auto oscillator = [&](std::size_t index, std::size_t shapeOffset, std::size_t waveOffset, std::size_t modeOffset) {
        const auto mode = source.parameterCount == 512 ? get(modeOffset) : 0;
        const auto shape = get(shapeOffset);
        const auto wave = get(waveOffset);
        if (mode>=2&&mode<=7) {
            if(mode>=4) {
                patch.ti2GrainMode[index]=static_cast<std::uint8_t>(mode);
                patch.ti2GrainSpread[index]=static_cast<std::uint8_t>(get(index==0?293:313));
                patch.ti2GrainShift[index]=static_cast<std::uint8_t>(get(index==0?298:318));
                patch.ti2GrainDetune[index]=static_cast<std::uint8_t>(get(index==0?299:319));
                VIRION_TI_IMPORT_WARNING("Grain/formant playback uses native TI2 ratio, phase and window kernels with version-5 oscillator resources; modulation, tuning, initialization and full-patch parity remain under validation. Portable resources use an approximate wavetable fallback.");
            }
            if(mode==3) {
                patch.ti2WavePWM[index]=true;
                patch.ti2WavePWMWidth[index]=static_cast<std::uint8_t>(get(index==0?18:23));
                patch.ti2WavePWMDetune[index]=static_cast<std::uint8_t>(get(index==0?299:319));
                VIRION_TI_IMPORT_WARNING("Wave PWM uses native TI2 phase-offset/drift and wavetable kernels with original resources; modulation and voice timing remain uncalibrated. Portable resources retain an approximate two-read fallback.");
            }
            patch.wavetableIds[index] = static_cast<std::uint8_t>(std::min(wave,99u));
            patch.wavetablePositions[index] = normal(shape);
            patch.wavetableSharpness[index] = static_cast<std::uint8_t>(get(index == 0 ? 300 : 320));
            patch.wavetableInterpolation[index] = patch.wavetableSharpness[index] < 127;
            VIRION_TI_IMPORT_WARNING("Wavetable playback requires local wave resources; native TI2 lookup kernels require the decoded TI2 resource.");
            return Waveform::wavetable;
        }
        if(mode==1) {
            // OSC3 Slave still reads OSC2's shared spectral selector.
            if(index==1)patch.classicWaveIds[index]=static_cast<uint8_t>(wave<64?wave:0);
            patch.ti2HyperSaw[index]=true;patch.hyperDensity[index]=static_cast<std::uint8_t>(shape);
            patch.hyperSpread[index]=static_cast<std::uint8_t>(get(index==0?18:23));
            VIRION_TI_IMPORT_WARNING("HyperSaw requires native TI2 oscillator resources; without them the earlier saw approximation remains. Full HyperSaw voice and transition parity remain unverified.");
            return Waveform::saw;
        }
        if (mode != 0) {
            VIRION_TI_IMPORT_WARNING("Unsupported oscillator mode " + std::to_string(mode) + " (HyperSaw/Wave PWM/grain/formant); using saw fallback.");
            return Waveform::saw;
        }
        patch.classicWaveIds[index] = static_cast<std::uint8_t>(std::min(wave,63u));
        patch.classicShapes[index] = normal(shape);
        // Exact endpoints need no sampled resource. Morphs retain the selected
        // spectral wave instead of snapping to the nearest analytic waveform.
        if (shape == 64) return Waveform::saw;
        if (shape == 127) return Waveform::pulse;
        if (shape == 0 && wave == 0) return Waveform::sine;
        VIRION_TI_IMPORT_WARNING("Classic spectral/shape playback uses the native morph; TI phase/gain behavior remains uncalibrated.");
        return Waveform::classic;
    };
    patch.oscillator1 = oscillator(0,17,19,286); patch.oscillator2 = oscillator(1,22,24,291);
    patch.oscillatorMix = normal(get(33));
    patch.pulseWidth = patch.ti2ClassicPulseWidth?ti2::classicPulseDuty(get(18)):0.5+0.45*normal(get(18));
    patch.pulseWidth2 = patch.ti2ClassicPulseWidth?ti2::classicPulseDuty(get(23)):0.5+0.45*normal(get(23));
    const double transpose = static_cast<double>(get(93)) - 64.0;
    patch.oscillator1Semitones = static_cast<double>(get(20)) - 64.0 + transpose;
    patch.oscillator2Semitones = static_cast<double>(get(25)) - 64.0 + transpose;
    patch.detuneCents = 100.0 * normal(get(26));
    patch.subLevel = normal(get(34)); patch.noiseLevel = normal(get(37));
    patch.subWaveform = get(35) ? SubWaveform::triangle : SubWaveform::square;
    patch.oscillatorSectionGain = get(36)/64.0; // TI raw 64 is the neutral section-volume setting.
    patch.oscillatorSync = get(28)!=0;
    if(patch.oscillatorSync && oscillator2AcceptsHardSync(patch))
        VIRION_TI_IMPORT_WARNING("Classic hard sync uses native fractional reset correction; TI discontinuity and phase behavior remain uncalibrated.");
    const auto third = get(169);
    patch.oscillator3Routing = third==0 ? Oscillator3Routing::off :
        third==1 ? Oscillator3Routing::slave : Oscillator3Routing::classic;
    if (third) {
        patch.oscillator3Level = normal(get(170));
        patch.oscillator3Semitones = static_cast<double>(get(171))-64.0+transpose;
        patch.oscillator3DetuneCents = -100.0*normal(get(172));
        switch(third) {
        case 1: break; // Slave uses OSC2 live and keeps OSC3's local settings for Classic.
        case 2: patch.oscillator3 = Waveform::saw;patch.classicShapes[2]=64.0/127;break;
        case 3: patch.oscillator3 = Waveform::pulse;patch.classicShapes[2]=1;break;
        case 4: patch.oscillator3 = Waveform::sine;break;
        case 5: patch.oscillator3 = Waveform::classic;patch.classicWaveIds[2]=1;break;
        default:
            patch.oscillator3 = Waveform::classic;
            patch.classicWaveIds[2] = static_cast<std::uint8_t>(std::min(third-4,63u));break;
        }
    }
    patch.pan = bipolar(get(10)); patch.gain = virusPatchVolume(get(91));
    if(source.parameterCount==512) {
        patch.ti2PatchVolumeControls=true;
        patch.ti2PatchVolumeRaw=static_cast<std::uint8_t>(get(91));
        patch.ti2ControlSmoothMode=static_cast<std::uint8_t>(get(153));
        if(patch.ti2ControlSmoothMode>20)VIRION_TI_IMPORT_WARNING("Undefined original Control Smooth mode is retained and requires explicit rejection.");
    }
    patch.amplitudeVelocityAmount = bipolar(get(188));
    if(patch.amplitudeVelocityAmount!=0) VIRION_TI_IMPORT_WARNING(patch.ti2AmplitudeVelocity?
        "Native TI2 amplitude-velocity playback requires version-3 envelope lookup data; missing data rejects native playback.":
        "Legacy amplitude-velocity data retains a portable carrier for migration to native controls.");
    patch.ti2Amplitude=true;
    for(std::size_t i=0;i<5;++i)patch.ti2AmplitudeControls[i]=static_cast<std::uint8_t>(get(59+i));
    VIRION_TI_IMPORT_WARNING("TI2 amplitude controls retained; installing the private envelope resource enables recovered native amplitude stages (full voice matching remains unverified).");
    patch.amplitude = envelope(59); patch.filterEnvelope = envelope(54);
    patch.ti2FilterEnvelope=true;
    for(const unsigned stage:{0u,1u,2u,4u})patch.ti2FilterEnvelopeControls[stage]=static_cast<std::uint8_t>(get(54+stage));
    VIRION_TI_IMPORT_WARNING("TI2 filter envelope controls retained. The recovered filter envelope uses the private envelope resource.");
    patch.cutoffHz = virusFilterCutoff(get(40));
    if(source.parameterCount==512)patch.ti2Filter1CarrierHz=patch.cutoffHz;
    const unsigned cutoff2Value = get(41);
    // A160 changes how A41 is read. Keep its absolute carrier for Link Off.
    patch.cutoff2Hz = virusFilterCutoff(cutoff2Value);
    patch.resonanceQ = 0.5 + 9.5 * std::pow(normal(get(42)), 2);
    patch.resonance2Q = 0.5 + 9.5 * std::pow(normal(get(43)), 2);
    const unsigned routing = get(53);
    const unsigned saturation = get(49);
    // TI singles retain reserved A49 values in the dump and play them as Off.
    const bool reservedSaturation = source.parameterCount == 512 && saturation > 14;
    patch.filterSaturation = static_cast<std::uint8_t>(reservedSaturation ? 0 : std::min(saturation, 14u));
    if (reservedSaturation) VIRION_TI_IMPORT_WARNING("Reserved TI voice saturation selector plays as Off.");
    patch.ti2Serial6=routing==1;
    // Analog1..4 skip the separate classic voice-saturation dispatcher.
    // Its stored selector must not change Filter2's backend. The ladder's
    // own raw36 drive remains active and is retained independently below.
    const bool analogSaturationBypass=source.parameters[51]>=4 && source.parameters[51]<8;
    patch.ti2ClassicFilters=source.parameters[51]<8 && source.parameters[52]<4 && routing<3 &&
        (patch.filterSaturation==0 || analogSaturationBypass);
    patch.ti2ParallelMix=routing==2 && source.parameters[51]<4 && source.parameters[52]<4;
    patch.filterRouting = routing==3?FilterRouting::split:routing==2?FilterRouting::parallel:routing==1?FilterRouting::serial6:FilterRouting::serial;
    patch.filterBalance = normal(get(48));
    if (routing > 3) VIRION_TI_IMPORT_WARNING("Unknown filter routing; using Serial 4 fallback.");
    patch.analogDriveRaw=static_cast<std::uint8_t>(get(36));
    const auto filter = [&](unsigned mode, bool first) {
        if(first && mode>=4) {
            if(mode>7)VIRION_TI_IMPORT_WARNING("Unknown filter-1 mode clamped to Analog 4 Pole as in the TI2 descriptor table.");
            VIRION_TI_IMPORT_WARNING("Analog ladder modes require the private version 2 native filter resource; complete voice matching remains unverified.");
            return static_cast<FilterMode>(unsigned(FilterMode::analog1)+std::min(mode-4,3u));
        }
        if(!first && mode>3){VIRION_TI_IMPORT_WARNING("Unknown filter-2 mode clamped to band stop.");mode=3;}
        switch (mode) {
        case 1: return first && routing == 1 ? FilterMode::highpass24 : FilterMode::highpass12;
        case 2: return FilterMode::bandpass;
        case 3: return FilterMode::notch;
        default: return first && routing == 1 ? FilterMode::lowpass24 : FilterMode::lowpass12;
        }
    };
    patch.filter1Mode = filter(get(51), true); patch.filter2Mode = filter(get(52), false);
    if(routing==3 && analogSaturationBypass)
        VIRION_TI_IMPORT_WARNING("Analog Split uses independent oscillator feeds with the private version 8 filter tables.");
    if(routing==0 && patch.filterSaturation==0 && source.parameters[51]<4 && source.parameters[52]<4)
        VIRION_TI_IMPORT_WARNING("Ordinary Serial4 balance requires the private filter resource.");


    patch.filter1EnvelopeOctaves=8*normal(get(44));patch.filter2EnvelopeOctaves=8*normal(get(45));
    patch.filter1EnvelopePositive=get(158)!=0;patch.filter2EnvelopePositive=get(159)!=0;
    patch.filter1KeyTracking=2*bipolar(get(46));patch.filter2KeyTracking=2*bipolar(get(47));
    patch.filterKeytrackBase=static_cast<std::uint8_t>(get(161));
    patch.filterCutoffLink=get(160)!=0;patch.filter2OffsetSemitones=double(cutoff2Value)-64;
    patch.filter1VelocityEnvelope=bipolar(get(182));patch.filter2VelocityEnvelope=bipolar(get(183));
    patch.filter1VelocityResonance=bipolar(get(184));patch.filter2VelocityResonance=bipolar(get(185));
    patch.filterEnvelopeSlope=static_cast<std::uint8_t>(get(57));
    patch.ti2FilterEnvelopeControls[3]=patch.filterEnvelopeSlope; // canonical raw57 mirror, also reconstructed on state load
    // Firmware relocates the old Ring Mod field. Enable it where the
    // independent wet mixer has a supported filter path.
    // Field identity is independent of filter/saturation algorithm admission.
    // All124 observed v9/v10 firmware upgrades copy raw38 to modern raw50.
    patch.ringModLevel = normal(get(50));
    VIRION_TI_IMPORT_WARNING("The private version 8 filter tables enable recovered per-filter envelope, keyfollow and velocity controls. Earlier paths retain approximations.");

    constexpr std::array<double, 22> beats{{0, 0.0625, 0.125, 0.25, 0.5, 1, 2, 0.1875,
        0.375, 0.75, 1.5, 1.0/6, 1.0/3, 2.0/3, 4.0/3, 8.0/3, 3, 4, 8, 16, 32, 64}};
    result.tempo = 63.0 + get(144);
    auto& arp = patch.arpeggiator;
    // TI firmware upgrades older dumps by copying B:1 to B:15. In v11 and
    // later the stored B:15 is authoritative, including an explicit Off.
    const bool modernArpMode = source.parameterCount == 512 && source.parameters[0] >= 11;
    arp.mode = static_cast<ArpMode>(std::min(get(modernArpMode ? 143 : 129), 7u));
    arp.pattern = static_cast<std::uint8_t>(get(130));
    arp.octaves = static_cast<std::uint8_t>((get(131)&3)+1);arp.hold = get(132)!=0;
    arp.noteLength = static_cast<std::uint8_t>(get(133));arp.swing = static_cast<std::uint8_t>(get(134));
    arp.clock = static_cast<std::uint8_t>(get(145));arp.tempo = result.tempo;arp.tempoSync=false;
    if(source.parameterCount==512) {
        arp.userLength = static_cast<std::uint8_t>(std::min(get(383),31u)+1);
        for(std::size_t i=0;i<32;++i)
            arp.steps[i] = {static_cast<std::uint8_t>(get(384+3*i)),static_cast<std::uint8_t>(get(385+3*i)),(get(386+3*i)&1)!=0};
    }
    if(arp.mode!=ArpMode::off && arp.pattern) VIRION_TI_IMPORT_WARNING("Factory arpeggio requires the local TI pattern library.");
    if(arp.mode==ArpMode::matrix) VIRION_TI_IMPORT_WARNING("Arp>Matrix transfer function remains uncalibrated.");
    const auto rawDepth = [&](unsigned offset) {
        return static_cast<std::int8_t>(int(get(offset)) - 64);
    };
    patch.keyMode = KeyMode(std::min(get(94),5u));
    auto& ti = patch.tiModulation;
    ti.portamento = get(5);
    ti.filterOsc2PitchDepth = rawDepth(29);
    ti.pulseWidthVelocity = rawDepth(177);
    ti.classicFmSource = std::min(get(162),6u);
    ti.classicFmAmount = get(27); ti.filterFmDepth = rawDepth(30); ti.velocityFmDepth = rawDepth(178);
    ti.enabled = source.parameterCount == 512;
    if(patch.filterSaturation) {
        if(analogSaturationBypass)
            VIRION_TI_IMPORT_WARNING("Analog filters bypass the separate voice-saturation selector and use Oscillator Volume for their ladder drive.");
        else if(usesTI2VoiceSaturation(patch))
            VIRION_TI_IMPORT_WARNING("All voice saturation curves and routings require the private version 8 filter tables.");
        else VIRION_TI_IMPORT_WARNING("The voice saturation selector is preserved for this preset.");
    }
    if (ti.enabled) {
        ti.noiseColor = get(39); ti.bendUp = get(154); ti.bendDown = get(155);
        ti.benderScale = std::min(get(156),1u);
        ti.punch = get(164);
    }
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned offset = i == 0 ? 67 : 79;
        auto& lfo = patch.lfos[i]; lfo.rateHz = 0.01 * std::pow(4000.0, normal(get(offset)));
        const auto shape = get(offset + 1);
        lfo.waveform = shape <= 4 ? LfoWave(shape) : LfoWave::sine;
        ti.lfos[i].extraWave = shape > 4 ? std::min(shape, 67u) - 4 : 0;
        const auto clock = get(146 + i);
        if (clock && clock < beats.size()) { lfo.tempoSync = true; lfo.beatsPerCycle = beats[clock]; }
        else if (clock) VIRION_TI_IMPORT_WARNING("Unknown LFO clock divider; using free rate.");
        if (ti.enabled) {
            ti.lfos[i].envelope = get(offset + 2) != 0;
            ti.lfos[i].mono = get(offset + 3) != 0;
            ti.lfos[i].contour = rawDepth(offset + 4);
            ti.lfos[i].keyFollow = get(offset + 5);
            ti.lfos[i].trigger = get(offset + 6);
            ti.lfos[i].destination = get(207 + i * 2);
            ti.lfos[i].amount = rawDepth(208 + i * 2);
        }
    }
    if (ti.enabled) {
        for (unsigned i = 0; i < 5; ++i) {
            ti.lfo1Depths[i] = rawDepth(74 + i);
            ti.lfo2Depths[i] = rawDepth(86 + i);
        }
        ti.lfo3Rate = .01 * std::pow(4000., normal(get(135)));
        ti.lfo3Wave = std::min(get(136), 67u);
        ti.lfos[2].mono = get(137) != 0;
        ti.lfos[2].keyFollow = get(138);
        ti.lfos[2].destination = std::min(get(139), 6u);
        ti.lfos[2].amount = get(140);
        ti.lfos[2].fade = get(141);
        const auto clock = get(149);
        if(clock && clock < beats.size()) { ti.lfo3Sync = true; ti.lfo3Beats = beats[clock]; }
    } else {
        ti.portableFixedLfo = true;
        ti.lfo1Depths[2] = rawDepth(76);
        ti.lfo2Depths[2] = rawDepth(88);
        ti.lfo2Depths[3] = rawDepth(89);
        ti.lfo2Depths[4] = rawDepth(90);
        if(source.parameters[74] == source.parameters[75])
            ti.lfo1Depths[0] = ti.lfo1Depths[1] = rawDepth(74);
    }

    struct MatrixOffsets { std::size_t source; std::array<std::size_t,3> destinations; };
    constexpr std::array<MatrixOffsets,6> matrixOffsets{{
        {192,{{193,346,348}}}, {195,{{196,198,350}}}, {200,{{201,203,205}}},
        {231,{{232,352,354}}}, {234,{{235,356,358}}}, {237,{{238,360,362}}}
    }};
    for (std::size_t i=0;i<matrixOffsets.size();++i) {
        const auto& offsets=matrixOffsets[i];
        if (ti.enabled) {
            auto& slot=ti.slots[i];
            auto& original=result.performance.matrix[i];
            original.source=slot.source=get(offsets.source);
            for (std::size_t leg=0;leg<offsets.destinations.size();++leg) {
                const auto offset=offsets.destinations[leg];
                slot.destinations[leg]=get(offset);
                slot.amounts[leg]=rawDepth(offset+1);
                original.legs[leg]={slot.destinations[leg],source.parameters[offset+1]};
            }
        } else {
            auto& slot=patch.modulationMatrix[i];
            const auto from=source.parameters[offsets.source];
            slot.source=virusMatrixSource(from);
            // Keep the older bank's original assignments available to the
            // TI editor while portable playback retains its legacy mapping.
            auto& tiSlot=ti.slots[i];
            tiSlot.source=from;
            for (std::size_t leg=0;leg<tiMatrixOriginalTargetCounts[i];++leg) {
                const auto offset=offsets.destinations[leg];
                const auto to=source.parameters[offset];
                if (!to) continue;
                tiSlot.destinations[leg]=to;
                tiSlot.amounts[leg]=static_cast<std::int8_t>(int(source.parameters[offset+1])-64);
                const auto amount=bipolar(source.parameters[offset+1]);
                const auto destination=virusMatrixDestination(to);
                if (destination) slot.targets[leg]={destination->destination,amount*destination->scale};
                if (from && amount!=0.0) {
                    if (slot.source==ModSource::none || !destination)
                        VIRION_TI_IMPORT_WARNING("Unsupported matrix source/destination " + std::to_string(from) + "/" + std::to_string(to));
                    else mapped[offsets.source]=mapped[offset]=mapped[offset+1]=true;
                }
            }
        }
    }
    if (ti.enabled) {
        patch.modulationEnvelopes[0] = envelope(336); patch.modulationEnvelopes[1] = envelope(341);
        for(unsigned i=0;i<ti2::modulationEnvelopeSlopeOrdinals.size();++i)
            ti2::setModulationEnvelopeSlope(patch,i,get(ti2::modulationEnvelopeSlopeOrdinals[i]));
    }
    if (patch.oscillator3Routing == Oscillator3Routing::classic && !oscillator3LevelInUse(patch))
        patch.oscillator3Routing = Oscillator3Routing::off;

    auto& fx = patch.effects;
    fx.chorusMix = normal(get(105)); fx.chorusRateHz = 0.01 * std::pow(1000.0, normal(get(106)));
    fx.chorusDepthMs = 8.0 * normal(get(107));
    if (fx.chorusMix > 0.0 && source.parameters[103] != 0) VIRION_TI_IMPORT_WARNING("Non-classic chorus type is approximated by native chorus.");
    // Off is an execution gate, not a destructive edit of the retained Send.
    // Tape families also have their own type rather than the Classic Mode.
    fx.delayMix = normal(get(113));
    fx.delaySeconds = std::max(0.001, 0.6936 * normal(get(114))); fx.delayFeedback = 0.95 * normal(get(115));
    const auto delayClock = get(148);
    const bool classicClock17=delayClock==17 && source.parameterCount==512 &&
        source.parameters[266]==0 && source.parameters[112]>=1 && source.parameters[112]<=5;
    if ((delayClock && delayClock<17) || classicClock17) {
        fx.delaySync=true;
        fx.delayBeats=beats[delayClock];
    }
    else if (delayClock) VIRION_TI_IMPORT_WARNING("Unsupported delay clock divider; using free delay time.");
    if (fx.delayMix > 0.0) VIRION_TI_IMPORT_WARNING("Ordinary imported Classic Simple/2:1 delay has recovered static mono routing, ratio, feedback and resource-backed send controls; other algorithms, color, modulation and full-chain parity remain approximate.");
    fx.drive = 1.0 + 19.0 * normal(get(229));
    fx.distortionMix = source.parameterCount == 512 ? normal(get(328)) : 1.0;
    if(get(228)==6) {
        VIRION_TI_IMPORT_WARNING("Wave Shaper requires the native TI2 graph controls, decoded filter/sine resource and a 48 kHz engine.");
    } else if(get(228)>=1&&get(228)<=3) {
        VIRION_TI_IMPORT_WARNING("Light/Soft/Medium require the native TI2 primary resource and a 48 kHz engine; Light requires resource version2.");
    } else if(get(228)==5||get(228)==7) {
        VIRION_TI_IMPORT_WARNING("This distortion requires the native TI2 Digital/Rectifier resource and a 48 kHz engine.");
    } else if(get(228)>=8 && get(228)<=11) {
        VIRION_TI_IMPORT_WARNING("This distortion requires the native TI2 old reducer/filter resource and a 48 kHz engine.");
    } else if(get(228)>=12 && get(228)<=17) {
        VIRION_TI_IMPORT_WARNING("This distortion requires the native TI2 common distortion resource and a 48 kHz engine.");
    } else if(get(228)==18||get(228)==19) {
        VIRION_TI_IMPORT_WARNING("This distortion requires the native TI2 modern reducer resource and a 48 kHz engine.");
    } else if(get(228)>=20&&get(228)<=25) {
        VIRION_TI_IMPORT_WARNING("This distortion requires the native TI2 spice distortion resource and a 48 kHz engine.");
    } else if (get(228)) {
        VIRION_TI_IMPORT_WARNING("Virus distortion playback uses native approximations.");
    }
    if (source.parameterCount == 512) {
        fx.reverbMix = normal(get(258));
        fx.reverbSize = normal(get(260)); fx.reverbDamping = 0.95 * normal(get(261));
        if (fx.reverbMix > 0.0) VIRION_TI_IMPORT_WARNING("Virus reverb type, predelay, feedback and send law are approximated by native reverb.");
        // OS 5.1.7.00's observed TI2 handler P:$05368F clamps to five,
        // then the allocator adds one. Independent raw5/6/7 reference renders
        // are byte-identical. Native-authored presets still support eight lanes.
        const auto unisonRaw = get(504);
        const auto unison = std::min(unisonRaw,5u);
        patch.unison = static_cast<UnisonCount>(unison+1);
        if(unisonRaw>5) VIRION_TI_IMPORT_WARNING("TI2 OS 5.1.7 reference unison path clamps this setting to six lanes; other firmware profiles are unvalidated.");
        patch.unisonDetuneCents = 100.0*normal(get(505));patch.unisonStereoSpread = normal(get(506));
        if(unison) VIRION_TI_IMPORT_WARNING(patch.ti2OscInitPhase!=0?
            "Fixed-phase unison uses coherent lane starts and the recovered sum/pan/taper law; complete tuning and voice parity remain unvalidated.":
            "Free-phase unison uses the recovered sum/pan/taper and linked-LFO phase offsets; complete TI allocation remains uncalibrated.");
        if (source.parameters[508]) VIRION_TI_IMPORT_WARNING("Original external-input routing requires an audio input.");
        if (source.parameters[510]) VIRION_TI_IMPORT_WARNING("Original key-triggered external Atomizer is unavailable. Expanded Effects offers a separate synth-bus loop.");
    }
    // Preserve the established render path until Expanded Effects is enabled.
    // These physical mappings are native approximations, not recovered TI laws.
    // The canonical view applies the legacy Chorus replacement once;
    // explicit modern Off remains authoritative.
    fx.chorusType=static_cast<std::uint8_t>(std::min(get(103),6u));
    fx.chorusSecondaryMix=normal(get(104));fx.chorusDelayMs=.05+39.95*normal(get(108));
    fx.chorusFeedback=.95*bipolar(get(109));fx.chorusBalance=bipolar(source.parameters[109]);
    fx.chorusWaveform=static_cast<std::uint8_t>(std::min(get(110),5u));fx.chorusCrossoverHz=cutoff(get(111));
    fx.phaserStages=static_cast<std::uint8_t>(std::min(get(212),5u)+1);fx.phaserMix=normal(get(213));
    fx.phaserRateHz=.01*std::pow(2000.,normal(get(214)));fx.phaserDepth=normal(get(215));
    fx.phaserFrequencyHz=cutoff(get(216));fx.phaserFeedback=.95*bipolar(get(217));fx.phaserSpread=normal(get(218));
    fx.ti2PhaserRawValid=true;
    fx.ti2PhaserFrequencyRaw=static_cast<std::uint8_t>(source.parameters[216]);
    fx.ti2PhaserDepthRaw=static_cast<std::uint8_t>(source.parameters[215]);
    fx.ti2PhaserSpreadRaw=static_cast<std::uint8_t>(source.parameters[218]);
    fx.ti2PhaserRateRaw=static_cast<std::uint8_t>(source.parameters[214]);
    fx.ti2PhaserMixRaw=static_cast<std::uint8_t>(source.parameters[213]);
    fx.ti2PhaserFeedbackRaw=static_cast<std::uint8_t>(source.parameters[217]);
    fx.ti2PhaserStageRaw=static_cast<std::uint8_t>(std::min(unsigned(source.parameters[212]),5u));
    fx.eqLowFrequencyHz=source.parameterCount==512?virusEqLowFrequencyHz(get(173)):20*std::pow(100.,normal(get(173)));
    fx.eqHighFrequencyHz=1000*std::pow(20.,normal(get(174)));
    fx.eqMidGainDb=virusEqGainDb(get(220));fx.eqMidFrequencyHz=cutoff(get(221));fx.eqMidQ=.1*std::pow(120.,normal(get(222)));
    fx.eqLowGainDb=virusEqGainDb(get(223));fx.eqHighGainDb=virusEqGainDb(get(224));
    if(source.parameterCount==512) {
        std::array<unsigned,7> raw{};
        for(unsigned axis=0;axis<raw.size();++axis)raw[axis]=get(ti2::equalizer::parameterOrdinals[axis]);
        ti2::equalizer::setParameters(fx,raw);
    }
    ti2::character::setParameters(fx,get(225),get(226));
    fx.distortionType=static_cast<std::uint8_t>(std::min(get(228),25u));
    fx.delayMode=static_cast<std::uint8_t>(get(112)<=22?source.parameters[112]:1);
    fx.delayModRateHz=.01*std::pow(2000.,normal(get(116)));fx.delayModDepthMs=50*normal(get(117));
    fx.delayWaveform=static_cast<std::uint8_t>(std::min(get(118),5u));fx.delayColor=bipolar(get(119));
    if(source.parameterCount==512) {
        fx.reverbMode=static_cast<std::uint8_t>(std::min(get(257),3u));fx.reverbType=static_cast<std::uint8_t>(std::min(get(259),3u));
        fx.reverbColor=bipolar(get(262));fx.reverbPredelayMs=500*normal(get(263));
        const auto clock=get(264);fx.reverbSync=clock>0&&clock<17;if(fx.reverbSync)fx.reverbBeats=std::clamp(beats[clock],.0625,4.);
        fx.reverbFeedback=.95*bipolar(get(265));fx.delayType=static_cast<std::uint8_t>(std::min(get(266),3u));
        fx.tapeRatio=static_cast<std::uint8_t>(std::min(get(268),6u));
        fx.tapeLeftClock=static_cast<std::uint8_t>(std::min(get(269),8u));fx.tapeRightClock=static_cast<std::uint8_t>(std::min(get(270),8u));
        fx.delayBandwidthHz=cutoff(get(273));fx.filterBankType=static_cast<std::uint8_t>(std::min(get(275),11u));
        fx.filterBankMix=normal(get(276));const auto frequency=get(277);
        fx.filterBankFrequencyHz=cutoff(frequency);fx.frequencyShiftHz=fx.filterBankType==2?virusFilterBankShiftHz(frequency):20000*bipolar(frequency);fx.combNote=96*normal(frequency);fx.vowelMorph=normal(frequency);
        fx.filterBankStereoPhase=180*bipolar(get(278));fx.filterBankShapeL=bipolar(get(279));fx.filterBankShapeR=bipolar(get(280));
        // XFade raw279 is shared Filter Type; raw280 Shape R belongs to Frequency Shifter.
        if(fx.filterBankType>=5 && fx.filterBankType<=8)fx.filterBankShapeR=fx.filterBankShapeL;
        fx.filterBankSlope=normal(source.parameters[280]);fx.filterBankResonanceQ=.5+19.5*normal(get(281));
        fx.characterType=static_cast<std::uint8_t>(std::min(get(282),8u));
        fx.distortionTreble=normal(get(326));fx.distortionHighCutHz=cutoff(get(327));
        fx.ti2DistortionQualityValid=true;fx.ti2DistortionQualityRaw=static_cast<std::uint8_t>(get(329));
        fx.distortionQuality=static_cast<std::uint8_t>(1+std::min(get(329),3u));fx.distortionTone=bipolar(get(330));
        ti2::distortion_parameters::setParameters(fx,get(229),get(328),get(326),get(327),get(330),get(329));
        fx.atomizerMode=static_cast<std::uint8_t>(std::min(get(510),16u));
    }
    if(source.parameters[27])VIRION_TI_IMPORT_WARNING(patch.ti2WavePhase?
        "Native wavetable FM requires original TI2 wave/oscillator resources; source mixing and upstream modulation remain under validation.":
        "Classic FM uses a native depth approximation for internal sources on the TI modulation path.");
    if (source.parameters[94] > 5) VIRION_TI_IMPORT_WARNING("Unknown key mode; using Hold.");
    for (std::size_t i = 240; i < 250; ++i) mapped[i] = true;
    if constexpr (Diagnostics)
        for (std::size_t i = 0; i < std::min(source.parameterCount, source.parameters.size()); ++i)
            if (!mapped[i]) result.unmappedParameters.push_back(i);
    patch = sanitized(patch, 192000.0); return result;
#undef VIRION_TI_IMPORT_WARNING
}
} // namespace detail
inline VirusImport importVirusSingle(const VirusSingle& original) {
    return detail::projectVirusSingle<true>(original);
}
// Allocation-free projection for native parameter edits. It preserves the raw
// Single and never infers absent parameters from approximate display units.
// Actual native DSP admission and resource checks remain Engine's responsibility.
inline std::optional<Patch> projectOriginalTI2Parameters(const ti2::OriginalParameters& original) noexcept {
    if(!original.present || original.values[0]!=12)return {};
    for(const auto value:original.values)if(value>127)return {};
    VirusSingle single;single.parameters=original.values;
    return detail::projectVirusSingle<false>(single).patch;
}
} // namespace virion

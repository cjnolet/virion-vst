#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/presets.hpp"
#include "virion/ti2_phaser_resource.hpp"
#include "virion/ti2_equalizer_resource.hpp"
#include "patch_files.hpp"
#include <fstream>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void little(std::ostream& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.put(static_cast<char>((value >> (i * 8)) & 255U));
}
std::size_t integer(const char* text, std::size_t low, std::size_t high) {
    const std::string value(text);
    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("Expected unsigned integer");
    const auto result = std::stoull(value);
    if (result < low || result > high) throw std::runtime_error("Integer outside supported range");
    return static_cast<std::size_t>(result);
}
}
int main(int argc, char** argv) {
    try {
        std::string effectPath,envelopePath,filterPath,wavePath,oscillatorPath,analogBoostPath,analogBoostWordPath,characterPath,phaserPath,equalizerPath,commonDistortionPath,primaryDistortionPath,legacyCommonDistortionPath,legacyReducerPath,modernReducerPath,spiceDistortionPath;
        bool explicitTempo=false;double requestedTempo=120;
        bool explicitWavetableBackend=false;
        auto wavetableBackend=virion::WavetableBackend::scalar;
        int effectSendsOverride=-1,pairedFiltersOverride=-1,effectResearchOverride=-1;
        int filterEnvelopeOverride=-1,sectionGainOverride=-1,classicKeyfollowOverride=-1,highFineOverride=-1,residentWaveOverride=-1,classicPitchOverride=-1,fineBaseOverride=-1,classicCyclePitchOverride=-1,classicCycleShapesOverride=-1,fineDriftOverride=-1;
        while(argc>=3) {
            const std::string flag(argv[argc-2]);
            if(flag=="--wavetable-backend"&&!explicitWavetableBackend) {
                const std::string value(argv[argc-1]);
                if(value=="scalar")wavetableBackend=virion::WavetableBackend::scalar;
                else if(value=="vital-float4")wavetableBackend=virion::WavetableBackend::vitalFloat4;
                else throw std::runtime_error("Wavetable backend must be scalar or vital-float4");
                explicitWavetableBackend=true;
            }
            else if(flag=="--tempo"&&!explicitTempo) {
                std::size_t used=0;const std::string value(argv[argc-1]);requestedTempo=std::stod(value,&used);
                if(used!=value.size()||!std::isfinite(requestedTempo)||requestedTempo<20||requestedTempo>300)
                    throw std::runtime_error("Tempo must be a finite value from 20 to 300 BPM");
                explicitTempo=true;
            }
            else if(flag=="--ti2-effects" && effectPath.empty())effectPath=argv[argc-1];
            else if(flag=="--ti2-analog-boost" && analogBoostPath.empty())analogBoostPath=argv[argc-1];
            else if(flag=="--ti2-analog-boost-word" && analogBoostWordPath.empty())analogBoostWordPath=argv[argc-1];
            else if(flag=="--ti2-distortion-spice" && spiceDistortionPath.empty())spiceDistortionPath=argv[argc-1];
            else if(flag=="--ti2-distortion-rate" && modernReducerPath.empty())modernReducerPath=argv[argc-1];
            else if(flag=="--ti2-distortion-legacy-rate" && legacyReducerPath.empty())legacyReducerPath=argv[argc-1];
            else if(flag=="--ti2-distortion-legacy-common" && legacyCommonDistortionPath.empty())legacyCommonDistortionPath=argv[argc-1];
            else if(flag=="--ti2-distortion-primary" && primaryDistortionPath.empty())primaryDistortionPath=argv[argc-1];
            else if(flag=="--ti2-distortion-common" && commonDistortionPath.empty())commonDistortionPath=argv[argc-1];
            else if(flag=="--ti2-character" && characterPath.empty())characterPath=argv[argc-1];
            else if(flag=="--ti2-phaser" && phaserPath.empty())phaserPath=argv[argc-1];
            else if(flag=="--ti2-equalizer" && equalizerPath.empty())equalizerPath=argv[argc-1];
            else if(flag=="--ti2-envelopes" && envelopePath.empty())envelopePath=argv[argc-1];
            else if(flag=="--ti2-oscillators" && oscillatorPath.empty())oscillatorPath=argv[argc-1];
            else if(flag=="--ti2-waves" && wavePath.empty())wavePath=argv[argc-1];
            else if(flag=="--ti2-filters" && filterPath.empty())filterPath=argv[argc-1];
            else if(flag=="--ti2-section-gain" && sectionGainOverride<0)sectionGainOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--paired-filters" && pairedFiltersOverride<0)pairedFiltersOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-effect-sends" && effectSendsOverride<0)effectSendsOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-effect-research-models" && effectResearchOverride<0)effectResearchOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-classic-keyfollow" && classicKeyfollowOverride<0)classicKeyfollowOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-classic-pitch" && classicPitchOverride<0)classicPitchOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-classic-cycle-pitch" && classicCyclePitchOverride<0)classicCyclePitchOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-classic-cycle-shapes" && classicCycleShapesOverride<0)classicCycleShapesOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-fine-drift" && fineDriftOverride<0)fineDriftOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-fine-base" && fineBaseOverride<0)fineBaseOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-high-fine-pitch" && highFineOverride<0)highFineOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-resident-wave" && residentWaveOverride<0)residentWaveOverride=int(integer(argv[argc-1],0,1));
            else if(flag=="--ti2-filter-envelope" && filterEnvelopeOverride<0)filterEnvelopeOverride=int(integer(argv[argc-1],0,1));
            else break;
            argc-=2;
        }
        if (argc < 6 || argc > 11) throw std::runtime_error(
            "Usage: render-sequence output.wav factory-name|preset|bank events.tsv rate frames [block-size] [arp-library|-] [wavetable-library|-] [classic-library|-] [patch-index] [--ti2-effects private-resource] [--ti2-analog-boost private-resource] [--ti2-analog-boost-word private-resource] [--ti2-distortion-common private-resource] [--ti2-distortion-rate private-resource] [--ti2-distortion-legacy-rate private-resource] [--ti2-distortion-legacy-common private-resource] [--ti2-distortion-primary private-resource] [--ti2-distortion-spice private-resource] [--ti2-character private-resource] [--ti2-phaser private-resource] [--ti2-equalizer private-resource] [--ti2-envelopes private-resource] [--ti2-filters private-resource] [--ti2-waves private-resource] [--ti2-oscillators private-resource] [--tempo bpm] [--wavetable-backend scalar|vital-float4] [--ti2-filter-envelope 0|1] [--ti2-section-gain 0|1] [--ti2-effect-sends 0|1] [--ti2-effect-research-models 0|1] [--paired-filters 0|1] [--ti2-classic-keyfollow 0|1] [--ti2-classic-pitch 0|1] [--ti2-classic-cycle-pitch 0|1] [--ti2-classic-cycle-shapes 0|1] [--ti2-fine-base 0|1] [--ti2-fine-drift 0|1] [--ti2-high-fine-pitch 0|1] [--ti2-resident-wave 0|1]");
        const auto rate = integer(argv[4], 8000, 192000);
        const auto frames = integer(argv[5], 1, 192000 * 600);
        const auto blockSize = argc >= 7 ? integer(argv[6], 1, 65536) : 256;
        const std::string name(argv[2]);
        const auto selected = argc >= 11 ? integer(argv[10],0,4095) : 0;
        virion::Patch patch;
        double tempo=120;
        if (std::find(virion::presets::names.begin(), virion::presets::names.end(), name) != virion::presets::names.end()) {
            if(selected) throw std::runtime_error("Factory preset index must be zero");
            patch = virion::presets::make(name);
        } else {
            if(!cli::distinct(name,argv[1])) throw std::runtime_error("Output must differ from preset input");
            std::string error;std::vector<std::string> warnings;
            if(!cli::patch(name,selected,patch,tempo,warnings,error)) throw std::runtime_error("Preset: " + error);
            for(const auto& warning:warnings) std::cerr << "Import: " << warning << '\n';
        }
        if(filterEnvelopeOverride>=0)patch.ti2FilterEnvelope=filterEnvelopeOverride!=0;
        if(filterEnvelopeOverride==1 && envelopePath.empty())throw std::runtime_error("Recovered TI2 filter envelope requires --ti2-envelopes");
        if(sectionGainOverride==1 && envelopePath.empty())throw std::runtime_error("Experimental TI2 section gain requires --ti2-envelopes");
        if(effectSendsOverride==1 && envelopePath.empty())throw std::runtime_error("Experimental TI2 effect sends require --ti2-envelopes");
        for(int argument=3;argument<argc;++argument)
            if((argument==3 || (argument>=7 && argument<=9 && std::string(argv[argument])!="-")) &&
                !cli::distinct(argv[argument],argv[1])) throw std::runtime_error("Output must differ from events/resources");
        std::ifstream input(argv[3]);
        if (!input) throw std::runtime_error("Cannot open events");
        std::vector<virion::Event> events;
        std::string line;
        while (std::getline(input, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream row(line); row.imbue(std::locale::classic());
            std::string offsetText, kind, extra; int note; double value;
            if (!(row >> offsetText >> kind >> note >> value) || (row >> extra) || !std::isfinite(value))
                throw std::runtime_error("Malformed event row");
            virion::Event event; event.offset = integer(offsetText.c_str(), 0, frames);
            event.note = note; event.value = value;
            if (kind == "note_on" || kind == "note_off") {
                if (note < 0 || note > 127 || value < 0 || value > 127 || std::floor(value) != value)
                    throw std::runtime_error("Invalid note or velocity");
                event.type = kind == "note_on" ? virion::EventType::noteOn : virion::EventType::noteOff;
            } else if (kind == "cc") {
                if (note < 0 || note > 127 || value < 0 || value > 127 || std::floor(value) != value)
                    throw std::runtime_error("Invalid MIDI controller or value");
                event.type = virion::EventType::midiController;
            } else if (kind == "wheel" || kind == "pressure" || kind == "sustain") {
                if (value < 0 || value > 1) throw std::runtime_error("Controller outside 0..1");
                event.type = kind == "wheel" ? virion::EventType::modWheel :
                    kind == "pressure" ? virion::EventType::aftertouch : virion::EventType::sustain;
            } else if (kind == "bend") {
                if (value < -24 || value > 24) throw std::runtime_error("Bend outside -24..24 semitones");
                event.type = virion::EventType::pitchBend;
            } else throw std::runtime_error("Unknown event type");
            if (!events.empty() && event.offset < events.back().offset) throw std::runtime_error("Unsorted events");
            events.push_back(event);
        }
        if (input.bad()) throw std::runtime_error("Event read failed");
        // Initialize targets to this patch before rendering so setup smoothing does
        // not depend on arbitrary preroll. No output fade or gain override is applied.
        virion::ArpPatternLibrary arpPatterns; virion::WavetableLibrary wavetables; virion::ClassicWaveLibrary classicWaves;
        virion::Engine engine(static_cast<double>(rate));
        if(pairedFiltersOverride>=0&&!engine.setPairedFilterProcessing(pairedFiltersOverride!=0))
            throw std::runtime_error("Cannot change paired filter processing while voices are active");
        if(explicitWavetableBackend&&!engine.setWavetableBackend(wavetableBackend))
            throw std::runtime_error("Requested wavetable backend is unavailable in this build");
        if(wavetableBackend==virion::WavetableBackend::vitalFloat4)
            std::cerr<<"Experimental Vital float4 portable wavetable lookups enabled; native TI2 kernels are unchanged.\n";
        if (argc >= 8 && std::string(argv[7]) != "-") {
            std::ifstream library(argv[7]); std::string error;
            if (!virion::loadArpPatterns(library, arpPatterns, &error) || !engine.setArpPatterns(&arpPatterns))
                throw std::runtime_error("Arp library: " + error);
        }
        if (argc >= 9 && std::string(argv[8]) != "-") {
            std::ifstream library(argv[8], std::ios::binary); std::string error;
            if (!virion::loadWavetables(library, wavetables, &error) || !engine.setWavetables(&wavetables))
                throw std::runtime_error("Wavetable library: " + error);
        }
        if (argc >= 10 && std::string(argv[9]) != "-") {
            std::ifstream library(argv[9], std::ios::binary); std::string error;
            if (!virion::loadClassicWaveforms(library, classicWaves, &error) || !engine.setClassicWaveforms(&classicWaves))
                throw std::runtime_error("Classic library: " + error);
        }
        if(!effectPath.empty()) {
            if(!cli::distinct(effectPath,argv[1]))throw std::runtime_error("Output must differ from effect resource");
            std::ifstream resource(effectPath);virion::ti2::EffectPresets presets;std::string error;
            if(!virion::ti2::loadEffectPresets(resource,presets,&error))throw std::runtime_error("TI2 effect resource: "+error);
            engine.setTI2EffectPresets(presets);
        }
        if(!analogBoostPath.empty()) {
            if(rate!=48000 || !cli::distinct(analogBoostPath,argv[1]))
                throw std::runtime_error("TI2 Analog Boost needs 48 kHz and a distinct output path");
            std::ifstream file(analogBoostPath,std::ios::binary);
            auto tables=std::make_shared<virion::ti2::AnalogBoostTables>();
            if(!tables->load(file) || !engine.setTI2AnalogBoostResource(std::move(tables)))
                throw std::runtime_error("Invalid TI2 Analog Boost resource");
        }
        if(!analogBoostWordPath.empty()) {
            if((rate!=44100&&rate!=48000)||!cli::distinct(analogBoostWordPath,argv[1]))
                throw std::runtime_error("Native TI2 Analog Boost needs 44100/48000 Hz and a distinct output path");
            std::ifstream file(analogBoostWordPath,std::ios::binary);
            const auto resource=virion::ti2::analog_boost_word::loadResources(file);
            if(!resource||!engine.setTI2AnalogBoostWordResource(&*resource))
                throw std::runtime_error("Invalid native TI2 Analog Boost word resource");
        }
        if(!spiceDistortionPath.empty()) {
            if(rate!=48000||!cli::distinct(spiceDistortionPath,argv[1]))
                throw std::runtime_error("Native TI2 spice distortion needs 48 kHz and a distinct output path");
            std::ifstream file(spiceDistortionPath,std::ios::binary);
            const auto resource=virion::ti2::distortion_spice_word::loadTables(file);
            if(!resource||!engine.setTI2SpiceDistortionTables(&*resource))
                throw std::runtime_error("Invalid native TI2 spice distortion resource");
        }
        if(!modernReducerPath.empty()) {
            if(rate!=48000||!cli::distinct(modernReducerPath,argv[1]))
                throw std::runtime_error("Native TI2 modern reducers need 48 kHz and a distinct output path");
            std::ifstream file(modernReducerPath,std::ios::binary);
            const auto resource=virion::ti2::distortion_rate_word::loadModernTables(file);
            if(!resource||!engine.setTI2ModernReducerTables(&*resource))
                throw std::runtime_error("Invalid native TI2 modern reducer resource");
        }
        if(!legacyReducerPath.empty()) {
            if(rate!=48000||!cli::distinct(legacyReducerPath,argv[1]))
                throw std::runtime_error("Native TI2 old reducer/filters need 48 kHz and a distinct output path");
            std::ifstream file(legacyReducerPath,std::ios::binary);
            const auto resource=virion::ti2::distortion_rate_word::loadLegacyTables(file);
            if(!resource||!engine.setTI2LegacyReducerTables(&*resource))
                throw std::runtime_error("Invalid native TI2 old reducer/filter resource");
        }
        if(!legacyCommonDistortionPath.empty()) {
            if(rate!=48000||!cli::distinct(legacyCommonDistortionPath,argv[1]))
                throw std::runtime_error("Native TI2 Digital/Rectifiers need 48 kHz and a distinct output path");
            std::ifstream file(legacyCommonDistortionPath,std::ios::binary);
            const auto resource=virion::ti2::distortion_classic_word::loadLegacyCommonTables(file);
            if(!resource||!engine.setTI2LegacyCommonDistortionTables(&*resource))
                throw std::runtime_error("Invalid native TI2 Digital/Rectifier resource");
        }
        if(!primaryDistortionPath.empty()) {
            if(rate!=48000||!cli::distinct(primaryDistortionPath,argv[1]))
                throw std::runtime_error("Native TI2 Light/Soft/Medium need 48 kHz and a distinct output path");
            std::ifstream file(primaryDistortionPath,std::ios::binary);
            const auto resource=virion::ti2::distortion_classic_word::loadPrimaryTables(file);
            if(!resource||!engine.setTI2PrimaryDistortionTables(&*resource))
                throw std::runtime_error("Invalid native TI2 primary distortion resource (Light needs version2)");
        }
        if(!commonDistortionPath.empty()) {
            if(rate!=48000||!cli::distinct(commonDistortionPath,argv[1]))
                throw std::runtime_error("Native TI2 common distortion needs 48 kHz and a distinct output path");
            std::ifstream file(commonDistortionPath,std::ios::binary);
            const auto resource=virion::ti2::distortion_classic_word::loadCommonTables(file);
            if(!resource||!engine.setTI2CommonDistortionTables(&*resource))
                throw std::runtime_error("Invalid native TI2 common distortion resource");
        }
        if(!characterPath.empty()) {
            if((rate!=44100&&rate!=48000)||!cli::distinct(characterPath,argv[1]))
                throw std::runtime_error("Native TI2 Character needs 44100/48000 Hz and a distinct output path");
            std::ifstream file(characterPath,std::ios::binary);
            const auto resource=virion::ti2::character::loadResources(file);
            if(!resource||!resource->bind(engine))
                throw std::runtime_error("Invalid native TI2 Character resource");
        }
        if(!phaserPath.empty()) {
            if(rate!=48000 || !cli::distinct(phaserPath,argv[1]))
                throw std::runtime_error("TI2 Phaser needs 48 kHz and a distinct output path");
            std::ifstream file(phaserPath,std::ios::binary);
            const auto tables=virion::ti2_phaser::loadTables(file);
            if(!tables || !engine.setTI2PhaserTables(&*tables))
                throw std::runtime_error("Invalid TI2 Phaser resource (requires v2/48 kHz)");
        }
        if(!equalizerPath.empty()) {
            if(rate!=48000 || !cli::distinct(equalizerPath,argv[1]))
                throw std::runtime_error("TI2 Equalizer needs 48 kHz and a distinct output path");
            std::ifstream file(equalizerPath,std::ios::binary);
            const auto tables=virion::ti2::equalizer::loadTables(file);
            if(!tables || !engine.setTI2EqualizerTables(&*tables))
                throw std::runtime_error("Invalid TI2 Equalizer resource (requires v1/48 kHz)");
        }
        if(!envelopePath.empty()) {
            if(!cli::distinct(envelopePath,argv[1]))throw std::runtime_error("Output must differ from envelope resource");
            std::ifstream resource(envelopePath);virion::ti2::EnvelopeTables tables;std::string error;
            if(!virion::ti2::loadEnvelopeTables(resource,tables,&error)||!engine.setTI2EnvelopeTables(tables))
                throw std::runtime_error("TI2 envelope resource: "+error+" (requires version 2 tables and 44.1/48 kHz)");
            std::cerr<<"Native TI2 amplitude stages enabled; interpolation/event phase and complete voice matching remain unverified.\n";
        }
        if(!filterPath.empty()) {
            if(!cli::distinct(filterPath,argv[1]))throw std::runtime_error("Output must differ from filter resource");
            std::ifstream resource(filterPath);virion::ti2::FilterTables tables;std::string error;
            if(!virion::ti2::loadFilterTables(resource,tables,&error)||!engine.setTI2FilterTables(tables))
                throw std::runtime_error("TI2 filter resource: "+error+" (requires 44.1/48 kHz)");
            if((virion::analogFilterMode(patch.filter1Mode)||virion::analogFilterMode(patch.filter2Mode)) && !tables.hasAnalog)
                throw std::runtime_error("Analog filter modes require version 2 filter resources");
            if(virion::analogFilterMode(patch.filter1Mode)||virion::analogFilterMode(patch.filter2Mode))
                std::cerr<<"Native TI2 analog ladder kernel enabled; full gain/routing matching remains unverified.\n";
            if(tables.hasFullVoiceSaturation && virion::usesTI2VoiceSaturation(patch))
                std::cerr<<"Native TI2 voice saturation enabled with the version 8 filter resource.\n";
            else if(tables.hasHardVoiceSaturation && virion::usesTI2HardVoiceSaturation(patch))
                std::cerr<<"Native TI2 Hard voice saturation and serial filters enabled.\n";
            else if(tables.hasParallelShaper && virion::usesTI2ParallelShaper(patch))
                std::cerr<<"Native TI2 Parallel voice Shaper enabled.\n";
            else
                std::cerr<<(patch.ti2ClassicFilters?"Native TI2 classic filter kernels enabled; gain/routing and modulation remain under validation.\n":
                    "Classic filter routing/saturation combination is unrecovered; earlier native approximation retained where required.\n");
        }
        if(!wavePath.empty()) {
            if(!cli::distinct(wavePath,argv[1]))throw std::runtime_error("Output must differ from wave resource");
            std::ifstream resource(wavePath);virion::ti2::WaveLibrary tables;std::string error;
            if(!virion::ti2::loadWaveLibrary(resource,tables,&error)||!engine.setTI2Waves(tables))
                throw std::runtime_error("TI2 wave resource: "+error);
            std::cerr<<"Native TI2 wave lookup enabled; pitch, modulation and full voice parity remain under validation.\n";
        }
        if(!oscillatorPath.empty()) {
            if(!cli::distinct(oscillatorPath,argv[1]))throw std::runtime_error("Output must differ from oscillator resource");
            std::ifstream resource(oscillatorPath);virion::ti2::OscillatorTables tables;std::string error;
            if(!virion::ti2::loadOscillatorTables(resource,tables,&error)||!engine.setTI2OscillatorTables(tables))
                throw std::runtime_error("TI2 oscillator resource: "+error+" (requires 48 kHz)");
            std::cerr<<"Native TI2 oscillator kernels enabled; control/voice routing and complete sound matching remain under validation.\n";
        }
        if(sectionGainOverride>=0&&!engine.setTI2SectionGain(sectionGainOverride!=0))
            throw std::runtime_error("TI2 section gain requires an installed envelope resource");
        if(effectSendsOverride>=0&&!engine.setTI2EffectSends(effectSendsOverride!=0))
            throw std::runtime_error("TI2 effect sends require an installed envelope resource and inactive voices");
        if(effectResearchOverride>=0&&!engine.setTI2EffectResearchModels(effectResearchOverride!=0))
            throw std::runtime_error("Experimental TI2 effect models require inactive voices; default OFF");
        if(classicKeyfollowOverride>=0&&!engine.setTI2ClassicKeyfollow(classicKeyfollowOverride!=0))
            throw std::runtime_error("Cannot change TI2 classic keyfollow while voices are active");
        if(classicPitchOverride>=0&&!engine.setTI2ClassicPitch(classicPitchOverride!=0))
            throw std::runtime_error("Classic pitch profile requires 48k raw oscillator tables, keyfollow enabled, and inactive voices");
        if(classicCyclePitchOverride>=0&&!engine.setTI2ClassicCyclePitch(classicCyclePitchOverride!=0))
            throw std::runtime_error("Classic cycle pitch requires classic pitch, keytracking, 48k raw tables and inactive voices; only isolated SOURCE1 spectral controls are eligible");
        if(classicCycleShapesOverride>=0&&!engine.setTI2ClassicCycleShapes(classicCycleShapesOverride!=0))
            throw std::runtime_error("Classic Saw/Pulse cycle extension requires cycle pitch enabled, complete classic tables and inactive voices");
        if(fineBaseOverride>=0&&!engine.setTI2FineBase(fineBaseOverride!=0))
            throw std::runtime_error("Static OSC2 fine base requires classic pitch, keytracking, 48k raw tables and inactive voices; it omits evolving fine state");
        if(highFineOverride>=0&&!engine.setTI2HighFinePitch(highFineOverride!=0))throw std::runtime_error("High-fine profile requires 48k raw oscillator tables, keyfollow enabled, and inactive voices");
        if(residentWaveOverride>=0&&!engine.setTI2ResidentWave(residentWaveOverride!=0))throw std::runtime_error("Resident-wave profile requires installed TI2 wave identity 0 and inactive voices");
        using WaveResourceStatus = virion::ti2::WaveResourceStatus;
        switch (engine.ti2WaveResourceStatus(patch)) {
        case WaveResourceStatus::ready: break;
        case WaveResourceStatus::oscillatorTables:
            throw std::runtime_error("TI2 wavetable source requires --ti2-oscillators ti2-oscillators.tables");
        case WaveResourceStatus::waveIdentity:
            throw std::runtime_error("TI2 wavetable identity is missing from --ti2-waves ti2-waves.t2w");
        case WaveResourceStatus::grainKernel:
            throw std::runtime_error("TI2 grain/formant source requires --ti2-oscillators ti2-oscillators.tables with grain data");
        }
        if (!engine.supportsTI2ClassicAtlas(patch))
            throw std::runtime_error("TI2 Classic spectral source requires --ti2-oscillators ti2-oscillators.tables with the original wave atlas");
        if (!engine.setPatch(patch)) throw std::runtime_error("Required native oscillator/arp/filter/envelope/effect resources are missing or incompatible");
        engine.setTempo(explicitTempo?requestedTempo:tempo);
        engine.prepare(static_cast<double>(rate));
        if(fineDriftOverride>=0 && !engine.setTI2FineDrift(fineDriftOverride!=0))
            throw std::runtime_error("Fine drift requires fine-base, classic-pitch/keyfollow, 48k raw tables, and isolated unmodulated ordinary OSC2; default OFF");
        if(fineDriftOverride==1)std::cerr<<"Experimental retained fine drift: native source lifetime/epoch and omitted cache draws are not complete TI2 equivalence.\n";
        std::vector<float> left(blockSize), right(blockSize);
        const auto dataBytes = static_cast<std::uint32_t>(frames * 6);
        std::ofstream out(argv[1], std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot create WAV");
        out.write("RIFF", 4); little(out, 36 + dataBytes, 4); out.write("WAVEfmt ", 8);
        little(out, 16, 4); little(out, 1, 2); little(out, 2, 2); little(out, static_cast<std::uint32_t>(rate), 4);
        little(out, static_cast<std::uint32_t>(rate * 6), 4); little(out, 6, 2); little(out, 24, 2);
        out.write("data", 4); little(out, dataBytes, 4);
        std::size_t next = 0;
        for (std::size_t position = 0; position < frames;) {
            const auto count = std::min(blockSize, frames - position);
            std::vector<virion::Event> blockEvents;
            while (next < events.size() && events[next].offset <= position + count) {
                auto event = events[next++]; event.offset -= position; blockEvents.push_back(event);
            }
            if (!engine.renderEvents(left.data(), right.data(), count, blockEvents.data(), blockEvents.size()))
                throw std::runtime_error("Invalid event block");
            if(engine.ti2FineDriftEnabled() && !engine.ti2FineDriftRuntime().running())
                throw std::runtime_error("Experimental fine drift invalidated by unsupported pitch/attenuation domain, overlap, bend, or control change");
            for (std::size_t i = 0; i < count; ++i) for (const float sample : {left[i], right[i]}) {
                if (!std::isfinite(sample)) throw std::runtime_error("Nonfinite engine output");
                little(out, static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lrint(sample * 8388607.0))), 3);
            }
            position += count;
        }
        out.close(); if (!out) throw std::runtime_error("WAV write failed");
        std::cout << "Rendered " << frames << " frames at " << rate << " Hz\n";
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}

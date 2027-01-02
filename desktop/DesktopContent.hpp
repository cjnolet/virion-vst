#pragma once

#include "virion/engine.hpp"
#include "virion/presets.hpp"
#include "virion/ti2_phaser_resource.hpp"
#include "virion/virus_import.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <istream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace virion::desktop {

struct Program {
    std::string name;
    Patch patch;
};

// Owns resources borrowed by Engine. Create, bind, and destroy only outside
// the audio callback. Content must outlive any Engine that it has prepared.
class Content {
public:
    explicit Content(const std::filesystem::path& contentFolder) {
        programs_.reserve(presets::names.size());
        for (const auto name : presets::names) {
            std::string title(name);
            title.front() = static_cast<char>(title.front() - 'a' + 'A');
            programs_.push_back({std::move(title), presets::make(name)});
        }
        if (contentFolder.empty()) return;

        resources_ = loadResources(contentFolder);
        if (!resources_.any()) return;
        auto probe = std::make_unique<Engine>(48000.0);
        if (!resources_.bind(*probe)) {
            // Destroy the probe before releasing any resources it borrowed.
            probe.reset();
            resources_ = {};
            return;
        }
        if (resources_.readyForEdm()) loadEdm(contentFolder / "Presets", *probe);
    }

    Content(const Content&) = delete;
    Content& operator=(const Content&) = delete;

    bool needs48k() const noexcept {
        // The native oscillator backend requires 48 kHz. Envelope and
        // filter tables also preclude running directly at arbitrary DAW rates.
        return resources_.oscillators || resources_.envelopes || resources_.filters ||
               resources_.analogBoost || resources_.analogBoostWord || resources_.character || resources_.phaser || resources_.equalizer || resources_.commonDistortion || resources_.primaryDistortion || resources_.legacyCommonDistortion || resources_.legacyReducers || resources_.modernReducers || resources_.spiceDistortion ||
               (resources_.effects && resources_.effects->hasRoomRuntime);
    }

    void prepare(Engine& engine, double engineRate) const {
        if (needs48k() && engineRate != 48000.0)
            throw std::invalid_argument("Virion desktop resources require a 48 kHz engine");
        if (engine.sampleRate() != engineRate) engine.prepare(engineRate);
        if (!resources_.bind(engine))
            throw std::runtime_error("Could not bind Virion desktop resources");
    }

    bool supportsSource(const Patch& patch) const noexcept {
        return ti2::waveResourceStatus(patch, resources_.oscillators.get(), resources_.nativeWaves.get()) ==
                   ti2::WaveResourceStatus::ready &&
               Engine::supportsTI2HyperSawResources(patch, resources_.oscillators.get()) &&
               Engine::supportsTI2ClassicAtlas(patch, resources_.oscillators.get()) &&
               Engine::supportsTI2OscillatorOutputResources(patch, resources_.oscillators.get());
    }

    const std::vector<Program>& programs() const noexcept { return programs_; }

private:
    struct Resources {
        std::unique_ptr<ti2::EffectPresets> effects;
        std::unique_ptr<ti2::FilterTables> filters;
        std::unique_ptr<WavetableLibrary> wavetables;
        std::unique_ptr<ClassicWaveLibrary> classic;
        std::unique_ptr<ArpPatternLibrary> arpeggiator;
        std::unique_ptr<ti2::EnvelopeTables> envelopes;
        std::unique_ptr<ti2::WaveLibrary> nativeWaves;
        std::unique_ptr<ti2::OscillatorTables> oscillators;
        ti2::AnalogBoost::Resource analogBoost;
        std::optional<ti2::analog_boost_word::Resources> analogBoostWord;
        std::optional<ti2_phaser::words::Tables> phaser;
        std::optional<ti2::equalizer::Tables> equalizer;
        std::optional<ti2::character::LoadedResources> character;
        std::optional<ti2::distortion_classic_word::CommonTables> commonDistortion;
        std::optional<ti2::distortion_rate_word::ModernTables> modernReducers;
        std::optional<ti2::distortion_rate_word::LegacyTables> legacyReducers;
        std::optional<ti2::distortion_classic_word::LegacyCommonTables> legacyCommonDistortion;
        std::optional<ti2::distortion_classic_word::PrimaryTables> primaryDistortion;
        std::optional<ti2::distortion_spice_word::Tables> spiceDistortion;

        bool any() const noexcept {
            return effects || filters || wavetables || classic || arpeggiator ||
                   envelopes || nativeWaves || oscillators || analogBoost || analogBoostWord || character || phaser || equalizer || commonDistortion || primaryDistortion || legacyCommonDistortion || legacyReducers || modernReducers || spiceDistortion;
        }

        bool readyForEdm() const noexcept {
            return arpeggiator && nativeWaves &&
                   filters && filters->hasAnalog && filters->hasFullVoiceSaturation &&
                   envelopes && envelopes->hasSustainSlope && envelopes->hasLfoKeyfollow &&
                   oscillators && oscillators->hasRawPitch && oscillators->hasMix && oscillators->hasOutputHighpass &&
                   effects && effects->hasRoomRuntime && effects->hasRoomClock && character && commonDistortion && primaryDistortion && primaryDistortion->supports(1) && legacyCommonDistortion && legacyReducers && modernReducers && spiceDistortion;
        }

        bool bind(Engine& engine) const {
            if (effects) engine.setTI2EffectPresets(*effects);
            return (!analogBoost || engine.setTI2AnalogBoostResource(analogBoost)) &&
                   (!analogBoostWord || engine.setTI2AnalogBoostWordResource(&*analogBoostWord)) &&
                   (!character || character->bind(engine)) &&
                   (!commonDistortion || engine.setTI2CommonDistortionTables(&*commonDistortion)) &&
                   (!modernReducers || engine.setTI2ModernReducerTables(&*modernReducers)) &&
                   (!legacyReducers || engine.setTI2LegacyReducerTables(&*legacyReducers)) &&
                   (!legacyCommonDistortion || engine.setTI2LegacyCommonDistortionTables(&*legacyCommonDistortion)) &&
                   (!primaryDistortion || engine.setTI2PrimaryDistortionTables(&*primaryDistortion)) &&
                   (!spiceDistortion || engine.setTI2SpiceDistortionTables(&*spiceDistortion)) &&
                   (!phaser || engine.setTI2PhaserTables(&*phaser)) &&
                   (!equalizer || engine.setTI2EqualizerTables(&*equalizer)) &&
                   (!filters || engine.setTI2FilterTables(*filters)) &&
                   (!wavetables || engine.setWavetables(wavetables.get())) &&
                   (!classic || engine.setClassicWaveforms(classic.get())) &&
                   (!arpeggiator || engine.setArpPatterns(arpeggiator.get())) &&
                   (!envelopes || engine.setTI2EnvelopeTables(*envelopes)) &&
                   (!oscillators || engine.setTI2OscillatorTables(*oscillators)) &&
                   (!nativeWaves || engine.setTI2Waves(*nativeWaves));
        }
    };

    template<class Data>
    static std::unique_ptr<Data> read(const std::filesystem::path& file,
                                      bool (*load)(std::istream&, Data&, std::string*)) {
        std::ifstream input(file, std::ios::binary);
        if (!input) return {};
        auto data = std::make_unique<Data>();
        if (!load(input, *data, nullptr)) return {};
        return data;
    }

    static Resources loadResources(const std::filesystem::path& contentFolder) {
        Resources result;
        result.effects = read(contentFolder / "ti2-effect-presets.tables", ti2::loadEffectPresets);
        result.filters = read(contentFolder / "ti2-filter.tables", ti2::loadFilterTables);
        result.wavetables = read(contentFolder / "ti-wavetables.vwt", loadWavetables);
        result.classic = read(contentFolder / "classic-waveforms.vcw", loadClassicWaveforms);
        result.arpeggiator = read(contentFolder / "ti2-arpeggiator.patterns", loadArpPatterns);
        result.envelopes = read(contentFolder / "ti2-envelope.tables", ti2::loadEnvelopeTables);

        result.nativeWaves = read(contentFolder / "ti2-waves.t2w", ti2::loadWaveLibrary);
        result.oscillators = read(contentFolder / "ti2-oscillators.tables", ti2::loadOscillatorTables);
        if (std::ifstream input(contentFolder / "ti2-analog-boost.bin", std::ios::binary); input) {
            auto tables = std::make_shared<ti2::AnalogBoostTables>();
            if (tables->load(input)) result.analogBoost = std::move(tables);
        }
        if (std::ifstream input(contentFolder / "ti2-analog-boost-word.bin", std::ios::binary); input)
            result.analogBoostWord = ti2::analog_boost_word::loadResources(input);
        if (std::ifstream input(contentFolder / "ti2-distortion-common.bin", std::ios::binary); input)
            result.commonDistortion = ti2::distortion_classic_word::loadCommonTables(input);
        if (std::ifstream input(contentFolder / "ti2-distortion-rate.bin", std::ios::binary); input)
            result.modernReducers = ti2::distortion_rate_word::loadModernTables(input);
        if (std::ifstream input(contentFolder / "ti2-distortion-legacy-rate.bin", std::ios::binary); input)
            result.legacyReducers = ti2::distortion_rate_word::loadLegacyTables(input);
        if (std::ifstream input(contentFolder / "ti2-distortion-legacy-common.bin", std::ios::binary); input)
            result.legacyCommonDistortion = ti2::distortion_classic_word::loadLegacyCommonTables(input);
        if (std::ifstream input(contentFolder / "ti2-distortion-primary.bin", std::ios::binary); input)
            result.primaryDistortion = ti2::distortion_classic_word::loadPrimaryTables(input);
        if (std::ifstream input(contentFolder / "ti2-distortion-spice.bin", std::ios::binary); input)
            result.spiceDistortion = ti2::distortion_spice_word::loadTables(input);
        if (std::ifstream input(contentFolder / "ti2-character.bin", std::ios::binary); input)
            result.character = ti2::character::loadResources(input);
        if (std::ifstream input(contentFolder / "ti2-phaser.bin", std::ios::binary); input)
            result.phaser = ti2_phaser::loadTables(input);
        if (std::ifstream input(contentFolder / "ti2-equalizer.bin", std::ios::binary); input)
            result.equalizer = ti2::equalizer::loadTables(input);

        return result;
    }

    static bool usesExternalAudio(const VirusSingle& source) {
        const auto effective = canonicalTIParameterView(source);
        for (const unsigned category : {251u, 252u}) {
            if (effective.parameters[category] == 12 || effective.parameters[category] == 13)
                return true;
        }
        // The single-part desktop synth has no external audio input bus.
        return (effective.parameterCount > 167 && effective.parameters[167] != 0) ||
               (effective.parameterCount > 508 && effective.parameters[508] != 0);
    }

    void loadEdm(const std::filesystem::path& folder, Engine& probe) {
        programs_.reserve(presets::names.size() + 256);
        for (unsigned bank : {1u, 2u}) {
            const auto file = folder / ("EDM-Soundbank-" + std::to_string(bank) + ".mid");
            std::ifstream input(file, std::ios::binary);
            VirusBank data;
            if (!input || !loadVirusBank(input, data) || data.patches.size() != 128) continue;
            for (std::size_t slot = 0; slot < data.patches.size(); ++slot) {
                const auto& source = data.patches[slot];
                const auto name = source.name();
                if (name.empty() || name == "Empty" || usesExternalAudio(source)) continue;
                auto imported = importVirusSingle(source);
                restrictClassicOscillator3(imported.patch);
                if (probe.setPatch(imported.patch)) {
                    auto title = "EDM " + std::to_string(bank) + "/" +
                                 std::to_string(slot + 1) + " " + name;
                    programs_.push_back({std::move(title), std::move(imported.patch)});
                }
            }
        }
    }

    Resources resources_;
    std::vector<Program> programs_;
};

} // namespace virion::desktop

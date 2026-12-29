#include "virion/effects.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace virion;

namespace {
enum class Profile { imported, native, research, expanded };

void check(bool pass, const char* message) {
    if (!pass) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

std::vector<Stereo> render(Profile profile, unsigned type, unsigned waveform,
                           double secondaryMix, bool loadedRateTable, double rate) {
    Effects effects;
    effects.prepare(rate);
    effects.setTI2ResearchModels(profile == Profile::research);
    effects.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(65));
    if (loadedRateTable) {
        std::array<std::int32_t, 37> curve{};
        curve.fill(8000000);
        effects.setTI2ClassicChorusRateCurve(curve);
    }

    EffectsSettings settings;
    settings.expanded = profile == Profile::expanded;
    settings.chorusType = type;
    settings.chorusWaveform = waveform;
    settings.chorusMix = .6;
    settings.chorusDepthMs = 2;
    settings.chorusDelayMs = 7;
    settings.chorusFeedback = .35;
    settings.chorusSecondaryMix = secondaryMix;
    settings.delayMix = settings.reverbMix = settings.distortionMix = 0;
    const bool imported = profile != Profile::native;
    effects.setSettings(settings, 120, true, imported);
    effects.reset();

    std::vector<Stereo> output;
    output.reserve(8192);
    for (unsigned frame = 0; frame < 8192; ++frame) {
        if (frame == 2048 || frame == 2560) {
            settings.chorusMix = frame == 2048 ? 0.0 : .6;
            effects.setSettings(settings, 120, true, imported);
        }
        if (frame == 4096) effects.reset();
        if (frame == 5120) {
            settings.chorusDepthMs = 3;
            effects.setSettings(settings, 120, false, imported);
        }
        const double input = frame < 6144
            ? .13 * std::sin(2*pi*347*frame/rate) + .07 * std::sin(2*pi*1879*frame/rate)
            : 0.0;
        const auto sample = effects.process({input, .7*input});
        check(std::isfinite(sample.left) && std::isfinite(sample.right), "nonfinite chorus output");
        output.push_back(sample);
    }
    return output;
}
}

int main() {
    unsigned pairs = 0;
    for (double rate : {44100.0, 48000.0})
        for (auto profile : {Profile::imported, Profile::native, Profile::research, Profile::expanded})
            for (unsigned type = 1; type <= 6; ++type)
                for (unsigned waveform = 0; waveform < 6; ++waveform)
                    for (bool loadedRateTable : {false, true}) {
                        const auto dryTap = render(profile, type, waveform, 0, loadedRateTable, rate);
                        const auto wetTap = render(profile, type, waveform, 1, loadedRateTable, rate);
                        const bool same = std::equal(dryTap.begin(), dryTap.end(), wetTap.begin(),
                            [](Stereo a, Stereo b) { return a.left == b.left && a.right == b.right; });
                        const bool expectNull = profile == Profile::imported && type == 1;
                        check(same == expectNull, "Classic chorus secondary-tap contract failed");
                        ++pairs;
                    }
    std::cout << "PASS " << pairs << " Classic chorus secondary-tap pairs\n";
}

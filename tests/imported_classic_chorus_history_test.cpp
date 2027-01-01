#include "virion/effects.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace virion;
namespace {
void check(bool pass, const char* message) {
    if (!pass) { std::cerr << message << '\n'; std::exit(1); }
}
EffectsSettings settings(bool expanded, unsigned waveform) {
    EffectsSettings s;
    s.expanded = expanded;
    s.eqEnabled = s.characterEnabled = s.distortionEnabled = false;
    s.filterBankEnabled = s.delayEnabled = s.phaserEnabled = s.reverbEnabled = false;
    s.distortionType = s.filterBankType = s.delayMode = s.reverbMode = s.atomizerMode = 0;
    s.distortionMix = s.delayMix = s.phaserMix = s.reverbMix = 0;
    s.chorusEnabled = true; s.chorusType = 1; s.chorusWaveform = waveform;
    s.chorusMix = 1.; s.chorusDelayMs = .05;
    s.chorusDepthMs = s.chorusFeedback = 0;
    return s;
}
void configure(Effects& fx, double rate, const EffectsSettings& s) {
    fx.prepare(rate);
    // Authored curve, not original firmware data. Zero Depth and Feedback
    // make this an analytical one-sample delay regardless of phase or rate.
    std::array<std::int32_t,37> curve{}; curve.fill(8000000);
    fx.setTI2ClassicChorusRateCurve(curve);
    fx.setSettings(s, 120, true, true); fx.reset();
}
void expect(Stereo output, Stereo expected, const char* message) {
    check(output.left == expected.left && output.right == expected.right, message);
}
void history(double rate, bool expanded, unsigned waveform) {
    auto s = settings(expanded, waveform);
    Effects fx; configure(fx, rate, s);
    for (unsigned i = 0; i != 64; ++i)
        expect(fx.process({}), {}, "silent cold Chorus must stay silent");
    // Full wet, zero base delay/depth/feedback is a one-sample delay.
    expect(fx.process({.125, -.0625}), {}, "initial Chorus history must be empty");
    for (const double v : {.25, -.125, .0625, -.03125}) {
        s.chorusMix = 0; fx.setSettings(s, 120, true, true);
        expect(fx.process({v, -v}), {v, -v}, "zero Mix must produce dry unity");
        s.chorusMix = 1; fx.setSettings(s, 120, true, true);
        expect(fx.process({}), {v, -v},
               "running Classic Chorus must retain input written during zero Mix");
    }
    // Explicit module bypass remains a separate clearing contract.
    (void)fx.process({.125, -.125});
    s.chorusEnabled = false; fx.setSettings(s, 120, true, true);
    expect(fx.process({.25, -.25}), {.25, -.25}, "explicit bypass must be dry");
    s.chorusEnabled = true; fx.setSettings(s, 120, true, true);
    expect(fx.process({}), {}, "explicit bypass must not resurrect old Chorus history");

    // Zero Mix on a fresh instance must not start the recovered ring.
    s.chorusMix = 0;
    Effects cold; configure(cold, rate, s);
    expect(cold.process({.125, -.125}), {.125, -.125}, "cold zero Mix must be dry");
    s.chorusMix = 1; cold.setSettings(s, 120, true, true);
    expect(cold.process({}), {}, "cold zero Mix must not prefill Chorus history");
}
void phaseAndFeedback(double rate, bool expanded, unsigned waveform) {
    auto a = settings(expanded, waveform);
    a.chorusDelayMs = .05 + 39.95 * (64. / 127.);
    a.chorusDepthMs = 4.; a.chorusFeedback = .3;
    auto b = a;
    Effects actual, continuous;
    configure(actual, rate, a); configure(continuous, rate, b);
    unsigned hiddenWetDifferences = 0;
    for (unsigned frame = 0; frame != 6144; ++frame) {
        if (frame == 1024 || frame == 2048) {
            a.chorusMix = frame == 1024 ? 0. : 1.;
            actual.setSettings(a, 120, true, true);
            continuous.setSettings(b, 120, true, true);
        }
        const double v = frame >= 64 && frame < 4096
            ? .13 * std::sin(2 * pi * 347 * frame / rate) +
              .07 * std::sin(2 * pi * 1879 * frame / rate) : 0.;
        const Stereo input{v, -.63 * v};
        const auto x = actual.process(input);
        const auto y = continuous.process(input);
        if (frame >= 1024 && frame < 2048) {
            expect(x, input, "zero Mix must remain dry with modulated delay and feedback");
            hiddenWetDifferences += x.left != y.left || x.right != y.right;
        } else {
            // Mix changes only output weights. The ring, phase and feedback
            // must therefore match an otherwise identical continuously wet run.
            expect(x, y, "wet re-entry must preserve continuous phase and feedback history");
        }
    }
    check(hiddenWetDifferences > 512, "continuous wet-history control was vacuous");
}
}
int main() {
    for (double rate : {44100., 48000.})
        for (bool expanded : {false, true})
            for (unsigned waveform : {0u, 1u}) {
                history(rate, expanded, waveform);
                phaseAndFeedback(rate, expanded, waveform);
            }
    std::cout << "PASS 8 imported Classic Chorus running-Mix-zero, cold and bypass histories"
                 " plus 8 continuous phase/feedback pairs\n";
}

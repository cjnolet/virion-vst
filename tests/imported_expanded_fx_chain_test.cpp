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

EffectsSettings isolated(bool expanded) {
    EffectsSettings s;
    s.expanded = expanded;
    s.eqEnabled = s.characterEnabled = s.distortionEnabled = false;
    s.filterBankEnabled = s.delayEnabled = false;
    s.distortionType = s.filterBankType = s.delayMode = s.delayType = 0;
    s.distortionMix = s.delayMix = s.reverbMix = 0;
    s.reverbMode = s.atomizerMode = 0;
    s.chorusType = 1; s.chorusWaveform = 0; s.chorusMix = .6;
    s.chorusRateHz = .7; s.chorusDepthMs = 2;
    s.chorusDelayMs = 7; s.chorusFeedback = .35;
    s.phaserMix = 0;
    return s;
}

// A deliberately noncommuting synthetic callback tests placement, not the
// original high-pass frequency response. Its bias also distinguishes a late
// callback from one that prematurely starts the recovered Chorus on silence.
Stereo postChorusWitness(Stereo x) {
    return {x.left * .75 + x.right * .125 + .0001,
            x.right * .625 - x.left * .0625 - .0001};
}

void chain(double rate, unsigned waveform, double wetMix, double phaserMix) {
    Effects actual, phaser, chorus;
    actual.prepare(rate); phaser.prepare(rate); chorus.prepare(rate);
    std::array<std::int32_t, 37> curve{};
    curve.fill(8000000);
    actual.setTI2ClassicChorusRateCurve(curve);
    chorus.setTI2ClassicChorusRateCurve(curve);
    chorus.setTILegacyModules(8);
    auto s = isolated(true);
    s.chorusWaveform = waveform; s.chorusMix = wetMix;
    s.phaserMix = phaserMix; s.phaserRateHz = .35;
    s.phaserDepth = .6; s.phaserFeedback = .3; s.phaserFrequencyHz = 800;
    auto p = s;
    p.chorusEnabled = false; p.chorusType = 0; p.chorusMix = 0;
    auto c = s;
    c.expanded = false; c.phaserMix = 0;
    actual.setSettings(s, 120, true, true);
    phaser.setSettings(p, 120, true, true);
    chorus.setSettings(c, 120, true, true);
    actual.reset(); phaser.reset(); chorus.reset();
    unsigned callbackCalls = 0, audibleFrames = 0;
    for (unsigned frame = 0; frame != 8192; ++frame) {
        if (frame == 2048 || frame == 2304 || frame == 4096) {
            s.chorusMix = c.chorusMix = frame == 2048 ? 0.0 : wetMix;
            actual.setSettings(s, 120, true, true);
            chorus.setSettings(c, 120, true, true);
        }
        if (frame == 3072 || frame == 3328) {
            s.chorusEnabled = c.chorusEnabled = frame != 3072;
            actual.setSettings(s, 120, true, true);
            chorus.setSettings(c, 120, true, true);
        }
        if (frame == 4608) {
            actual.reset(); phaser.reset(); chorus.reset();
        }
        const double v = frame >= 1024 && frame < 6144
            ? .13 * std::sin(2 * pi * 347 * frame / rate) +
              .07 * std::sin(2 * pi * 1879 * frame / rate) : 0;
        const Stereo input{v, .7 * v};
        const auto referenceChorus = chorus.process(phaser.process(input));
        const auto expected = postChorusWitness(referenceChorus);
        const auto out = actual.process(input, [&](Stereo x) {
            ++callbackCalls;
            return postChorusWitness(x);
        });
        if (out.left != expected.left || out.right != expected.right) {
            std::cerr << "chain mismatch rate=" << rate << " wave=" << waveform
                      << " mix=" << wetMix << " phaser=" << phaserMix
                      << " frame=" << frame << '\n';
            std::exit(1);
        }
        check(std::isfinite(out.left) && std::isfinite(out.right), "nonfinite chain output");
        audibleFrames += out.left != .0001 || out.right != -.0001;
    }
    check(callbackCalls == 8192, "shared post-Chorus callback must run exactly once per frame");
    check(audibleFrames > 1000, "chain composition witness was silent");
}

void cabinetChain(double rate, unsigned reverbMode, double amount) {
    Effects actual, withoutCabinet, cabinetOnly;
    actual.prepare(rate); withoutCabinet.prepare(rate); cabinetOnly.prepare(rate);
    std::array<std::int32_t, 37> rateCurve{};
    rateCurve.fill(8000000);
    actual.setTI2ClassicChorusRateCurve(rateCurve);
    withoutCabinet.setTI2ClassicChorusRateCurve(rateCurve);
    // Explicitly authored synthetic data, not extracted original coefficients.
    // Imported Send must be initialized or this would be a silent fixture.
    std::array<std::int32_t, 33> sendCurve{};
    sendCurve.fill(0x400000);
    actual.setTI2SendCurve(&sendCurve);
    withoutCabinet.setTI2SendCurve(&sendCurve);
    auto s = isolated(true);
    s.characterEnabled = true; s.characterType = 8;
    s.characterAmount = amount; s.characterTuneHz = 180;
    s.phaserMix = .35; s.phaserRateHz = .35;
    s.phaserDepth = .6; s.phaserFeedback = .3; s.phaserFrequencyHz = 800;
    s.reverbMode = reverbMode; s.reverbMix = .6;
    auto wet = s;
    wet.characterEnabled = false;
    auto cab = isolated(true);
    cab.chorusEnabled = false; cab.chorusType = 0; cab.chorusMix = 0;
    cab.characterEnabled = true; cab.characterType = 8;
    cab.characterAmount = s.characterAmount; cab.characterTuneHz = s.characterTuneHz;
    actual.setSettings(s, 120, true, true);
    withoutCabinet.setSettings(wet, 120, true, true);
    cabinetOnly.setSettings(cab, 120, true, true);
    actual.reset(); withoutCabinet.reset(); cabinetOnly.reset();
    unsigned audibleFrames = 0;
    for (unsigned frame = 0; frame != 16384; ++frame) {
        if (frame == 4096) {
            s.characterAmount = cab.characterAmount = .2;
            s.characterTuneHz = cab.characterTuneHz = 240;
            wet.characterAmount = s.characterAmount; wet.characterTuneHz = s.characterTuneHz;
            actual.setSettings(s, 120, true, true);
            withoutCabinet.setSettings(wet, 120, true, true);
            cabinetOnly.setSettings(cab, 120, true, true);
        }
        if (frame == 6144 || frame == 6400) {
            s.characterEnabled = cab.characterEnabled = frame != 6144;
            actual.setSettings(s, 120, true, true);
            withoutCabinet.setSettings(wet, 120, true, true);
            cabinetOnly.setSettings(cab, 120, true, true);
        }
        if (frame == 9216) {
            actual.reset(); withoutCabinet.reset(); cabinetOnly.reset();
        }
        const double v = frame >= 512 && frame < 12288
            ? .13 * std::sin(2 * pi * 347 * frame / rate) +
              .07 * std::sin(2 * pi * 1879 * frame / rate) : 0;
        const Stereo input{v, -.63 * v};
        const auto wetOutput = withoutCabinet.process(input, [](Stereo x) { return x; }, .7);
        // The intermediate public instance's output clamp is inactive in this
        // fixture; it cannot substitute for a missing original word transfer.
        check(std::abs(wetOutput.left) < 1 && std::abs(wetOutput.right) < 1,
              "Cabinet composition fixture exceeded its declared intermediate range");
        const auto expected = cabinetOnly.process(wetOutput);
        const auto out = actual.process(input, [](Stereo x) { return x; }, .7);
        if (out.left != expected.left || out.right != expected.right) {
            std::cerr << "Cabinet chain mismatch rate=" << rate
                      << " reverb=" << reverbMode << " amount=" << amount
                      << " frame=" << frame << '\n';
            std::exit(1);
        }
        check(std::isfinite(out.left) && std::isfinite(out.right), "nonfinite Cabinet output");
        audibleFrames += out.left != 0 || out.right != 0;
    }
    check(audibleFrames > 10000, "Cabinet composition fixture was silent");
}
}

int main() {
    unsigned cases = 0;
    for (double rate : {44100., 48000.})
        for (unsigned wave : {0u, 1u})
            for (double mix : {0., .6})
                for (double phaser : {0., .45}) {
                    chain(rate, wave, mix, phaser);
                    ++cases;
                }
    std::cout << "PASS " << cases
              << " imported Expanded Phaser/Classic Chorus/post-Chorus compositions\n";
    unsigned cabinetCases = 0;
    for (double rate : {44100., 48000.})
        for (unsigned reverb : {0u, 1u})
            for (double amount : {0., .6}) {
                cabinetChain(rate, reverb, amount);
                ++cabinetCases;
            }
    std::cout << "PASS " << cabinetCases << " late Cabinet public compositions\n";
}

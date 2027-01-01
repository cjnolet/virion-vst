#include "virion/effects.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace virion;
namespace {
void check(bool pass, const char* message) {
    if (!pass) { std::cerr << message << '\n'; std::exit(1); }
}

// Authored dry-only component fixture, not original firmware/table data.
// Antiphase input supplies exactly zero mono excitation to the Room. This
// isolates Send/carrier ownership without depending on a fitted wet response.
ti2::EffectPresets presets() {
    ti2::EffectPresets p;
    p.hasRoomRuntime = true;
    for (auto& room : p.reverb) {
        room.geometry.fill(0);
        room.geometry[42] = 256;
        room.decayCurve.fill(0);
    }
    p.roomSeed.fill(0); p.roomDampingMap.fill(0); p.roomColorCurve.fill(0);
    return p;
}

EffectsSettings settings(bool expanded, unsigned chorusType, unsigned room) {
    EffectsSettings s;
    s.expanded = expanded;
    s.eqEnabled = s.characterEnabled = s.distortionEnabled = false;
    s.filterBankEnabled = s.delayEnabled = s.chorusEnabled = false;
    s.distortionType = s.filterBankType = s.delayMode = s.delayType = 0;
    s.distortionMix = s.delayMix = s.phaserMix = 0;
    s.chorusType = chorusType; s.chorusWaveform = 0; s.chorusMix = 0;
    s.atomizerMode = 0;
    s.reverbEnabled = true; s.reverbMode = 1; s.reverbType = room;
    s.reverbMix = .2; s.reverbSize = .2; s.reverbDamping = .3;
    s.reverbColor = 0; s.reverbPredelayMs = 0; s.reverbSync = false;
    return s;
}

// This public authored fixture catches the admission bug without private
// resources. The mono wet excitation is exactly zero, so the recovered Room's
// dry carrier is an independent oracle even while Predelay moves.
void predelayCarrier(unsigned selected, unsigned mode = 1, bool routed = true) {
    auto resource = presets();
    resource.hasRoomClock = true;
    resource.roomTimeRate48k.fill(2097152);
    ti2::FilterTables tables;
    tables.hasFullVoiceSaturation = true;
    tables.voiceSaturationRateCompensation.fill(0x7fffff);
    std::array<std::int32_t,33> send{};
    send.fill(0x400000);
    for (const bool expanded : {false,true}) {
        Effects effect;
        effect.prepare(48000.);
        effect.setPresets(resource);
        effect.setTI2WaveShaperTables(tables);
        effect.setTI2SendCurve(&send);
        effect.setTILegacyModules(routed ? Effects::tiLegacyModuleForMatrixDestination(111) : 0);
        auto selectedSettings = settings(expanded,0,selected);
        selectedSettings.reverbMode = mode;
        effect.setSettings(selectedSettings,120.,true,true);
        std::array<double,128> offsets{};
        for (unsigned frame = 0; frame != 4096; ++frame) {
            if (routed && !(frame % 512)) {
                offsets[111] = frame % 1024 ? -.25 : .25;
                effect.setTIMatrixModulation(offsets);
            }
            const Stereo input{.125,-.125};
            const auto output = effect.process(input);
            check(output.left == input.left && output.right == input.right,
                  "free Predelay must not replace Room's dry carrier with portable reverb");
        }
    }
}

void run(unsigned chorusType, unsigned selected, bool ordinaryOnly) {
    const auto resource = presets();
    ti2::FilterTables tables;
    tables.hasFullVoiceSaturation = true;
    tables.voiceSaturationRateCompensation[0] = 0x7fffff;
    tables.voiceSaturationRateCompensation[1] = 0x7fffff;
    std::array<std::int32_t, 33> send{}; send.fill(0x400000);
    std::array<std::int32_t, 37> rate{}; rate.fill(8000000);
    ti2::room::Runtime reference;
    reference.setPresets(resource); reference.setFilterTables(tables);
    check(reference.available(), "authored Room resource was not available");
    const auto time = reference.target(selected, 0, false, 1, 120);
    check(time.has_value() && *time == 0, "authored Room time fixture was invalid");
    reference.configure(selected, 25, 40, 64, *time);
    const Stereo input{.125, -.125};
    for (unsigned i = 0; i != 128; ++i) {
        const auto out = reference.process({input.left, input.right},
            ti2::effectSendWeights(send, .2, false));
        check(out[0] == input.left && out[1] == input.right,
              "antiphase authored fixture did not isolate dry unity");
    }

    Effects ordinary, expanded;
    for (auto* fx : {&ordinary, &expanded}) {
        fx->prepare(48000); fx->setPresets(resource);
        fx->setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(72) |
                               Effects::tiLegacyModuleForMatrixDestination(111));
        fx->setTI2WaveShaperTables(tables); fx->setTI2SendCurve(&send);
        fx->setTI2ClassicChorusRateCurve(rate);
    }
    auto a = settings(false, chorusType, selected);
    auto b = settings(true, chorusType, selected);
    ordinary.setSettings(a, 120, true, true);
    expanded.setSettings(b, 120, true, true);
    ordinary.reset(); expanded.reset();
    std::array<double,128> offsets{};
    bool dryChanged = false;
    for (unsigned frame = 0; frame != 6144; ++frame) {
        if (frame == 512 || frame == 1536 || frame == 2304) {
            a.reverbMix = b.reverbMix = frame == 1536 ? .1 : .9;
            ordinary.setSettings(a, 120, false, true);
            expanded.setSettings(b, 120, false, true);
        }
        if (frame == 3072 || frame == 3328) {
            a.reverbEnabled = b.reverbEnabled = frame != 3072;
            ordinary.setSettings(a, 120, false, true);
            expanded.setSettings(b, 120, false, true);
        }
        if (frame == 4096) {
            auto missing = resource; missing.hasRoomRuntime = false;
            ordinary.setPresets(missing); expanded.setPresets(missing);
            a.reverbMix = b.reverbMix = .85;
            ordinary.setSettings(a, 120, false, true);
            expanded.setSettings(b, 120, false, true);
        }
        if (frame == 4352) {
            ordinary.setPresets(resource); expanded.setPresets(resource);
        }
        if (frame == 4608 || frame == 4864) {
            // Predelay reaches its zero clamp: fallback/history control only.
            offsets[111] = frame == 4608 ? -.2 : 0.;
            ordinary.setTIMatrixModulation(offsets);
            expanded.setTIMatrixModulation(offsets);
        }
        if (frame == 5120 || frame == 5376) {
            // Actual Send destination: target must change during fallback.
            offsets[72] = frame == 5120 ? -.2 : 0.;
            ordinary.setTIMatrixModulation(offsets);
            expanded.setTIMatrixModulation(offsets);
        }
        const auto x = ordinary.process(input);
        const auto y = expanded.process(input);
        check(std::isfinite(x.left) && std::isfinite(x.right) &&
              std::isfinite(y.left) && std::isfinite(y.right), "nonfinite Send fixture");
        if (frame < 512)
            check(x.left == input.left && x.right == input.right,
                  "ordinary path did not admit the authored native Room");
        if (!ordinaryOnly && (frame < 4096 || frame >= 4352) &&
            (frame < 4608 || frame >= 4864) &&
            (frame < 5120 || frame >= 5376) &&
            (x.left != y.left || x.right != y.right)) {
            std::cerr << "Room Send history mismatch chorus=" << chorusType
                      << " room=" << selected << " frame=" << frame << '\n';
            std::exit(1);
        }
        if (frame > 512 && frame < 1536) dryChanged |= x.left != input.left;
    }
    check(dryChanged, "non-immediate Send edit never changed dry output");
}
}

int main(int argc, char** argv) {
    const bool staticFeedbackOnly = argc == 2 && std::string(argv[1]) == "--static-feedback-only";
    for (unsigned room = 0; room != 4; ++room) {
        if (!staticFeedbackOnly) predelayCarrier(room);
        predelayCarrier(room,2,false);
        if (!staticFeedbackOnly) predelayCarrier(room,2,true);
    }
    if (staticFeedbackOnly) {
        std::cout << "PASS static Feedback 1 carrier in ordinary and Expanded paths\n";
        return 0;
    }
    const bool ordinaryOnly = argc == 2 && std::string(argv[1]) == "--ordinary-only";
    for (unsigned chorus : {0u, 1u})
        for (unsigned room = 0; room != 4; ++room) run(chorus, room, ordinaryOnly);
    std::cout << "PASS 8 authored native Room Send/carrier cases"
              << (ordinaryOnly ? " (ordinary fixture qualification only)\n" : "\n");
}

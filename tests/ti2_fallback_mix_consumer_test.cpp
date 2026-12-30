#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

using namespace virion;
namespace {
void check(bool condition, const char* label) {
    if (!condition) { std::cerr << label << '\n'; std::exit(1); }
}

EffectsSettings settings(unsigned kind, unsigned type, unsigned rawMix) {
    EffectsSettings s;
    s.expanded = kind == 3;
    s.distortionType = type;
    s.distortionMix = rawMix / 127.;
    s.drive = 5.;
    s.chorusMix = s.delayMix = s.reverbMix = 0.;
    s.phaserMix = 0.;
    return s;
}

std::vector<Stereo> render(unsigned kind, unsigned type, unsigned rawMix,
                           unsigned variant, double rate) {
    Effects fx;
    fx.prepare(rate);
    fx.setTI2ResearchModels(kind == 2);
    auto s = settings(kind, type, rawMix);
    fx.setSettings(s, 120., true, kind != 1);
    std::vector<Stereo> result(1024);
    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    for (unsigned i = 0; i < result.size(); ++i) {
        if (variant) {
            if (i == 256) { s.drive = 8.; fx.setSettings(s, 120., false, kind != 1); }
            if (i == 384) { s.distortionMix = 0.; fx.setSettings(s, 120., false, kind != 1); }
            if (i == 512) { s.distortionMix = rawMix / 127.; fx.setSettings(s, 120., false, kind != 1); }
            if (i == 640) fx.reset();
        }
        const auto x = i < 768 ? .13 * std::sin(2 * pi * 347 * i / rate) +
                                  .07 * std::sin(2 * pi * 1879 * i / rate) : 0.;
        result[i] = fx.process({x, .7 * x});
        check(std::isfinite(result[i].left) && std::isfinite(result[i].right), "nonfinite output");
    }
    allocation_probe::trackAllocations = false;
    check(allocation_probe::allocations == 0, "render allocated");
    return result;
}

void verifyStaticLaw() {
    // Integer-controller ratios are independent of the retained normalized
    // carrier. The wet approximation is unchanged; test the actual consumer.
    for (double rate : {44100., 48000., 96000.})
    for (unsigned type : {6u, 18u})
    for (unsigned raw : {0u, 1u, 64u, 76u, 126u, 127u}) {
        Effects fx;
        fx.prepare(rate);
        auto s = settings(0, type, raw);
        fx.setSettings(s, 120., true, true);
        const double weight = raw == 127 ? 1. : raw / 128.;
        for (unsigned i = 0; i < 257; ++i) {
            const double x = .2 * std::sin(2 * pi * 347 * i / rate);
            const auto out = fx.process({x, -.7 * x});
            const auto expected = [&](double input) {
                const double wet = std::tanh(5. * input) / std::tanh(5.);
                return (1. - weight) * input + weight * wet;
            };
            check(std::abs(out.left - expected(x)) < 1e-14 &&
                  std::abs(out.right - expected(-.7 * x)) < 1e-14,
                  "ordinary imported fallback does not consume TI dry/wet ratio");
        }
    }
}
}

int main(int argc, char** argv) {
    const bool verify = argc > 1 && std::string(argv[1]) == "--verify";
    if (verify) verifyStaticLaw();
    check(argc == 3, "expected observe/verify and stream path");
    std::ofstream dump(argv[2], std::ios::binary);
    check(bool(dump), "stream open failed");
    unsigned count = 0;
    for (double rate : {44100., 48000., 96000.})
    for (unsigned kind = 0; kind < 4; ++kind)
    for (unsigned type = 0; type <= 20; ++type)
    for (unsigned raw : {0u, 64u, 76u, 126u, 127u})
    for (unsigned variant : {0u, 1u}) {
        const auto audio = render(kind, type, raw, variant, rate);
        dump.write(reinterpret_cast<const char*>(audio.data()), std::streamsize(audio.size() * sizeof(Stereo)));
        check(bool(dump), "stream write failed");
        ++count;
    }
    std::cout << "PASS " << count << " fallback/supported/native/research/expanded/rate/reset/tail/allocation streams\n";
}

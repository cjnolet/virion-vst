#include "virion/effects.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>

namespace {
void verifyEffectOrder(const virion::ti2::FilterTables& tables) {
    using namespace virion;
    const auto prepare = [&](const EffectsSettings& settings) {
        auto effect = std::make_unique<Effects>();
        effect->prepare(48000.0);
        effect->setTI2WaveShaperTables(tables);
        effect->setSettings(settings, 120.0, true, true);
        return effect;
    };
    EffectsSettings distortion;
    distortion.distortionType = 6;
    distortion.distortionMix = 1.0;
    distortion.distortionHighCutHz = 20.0;
    EffectsSettings equalizer;
    equalizer.eqMidGainDb = 12.0;
    equalizer.eqMidFrequencyHz = 1320.0;
    equalizer.eqMidQ = 4.0;
    auto both = equalizer;
    both.distortionType = distortion.distortionType;
    both.distortionMix = distortion.distortionMix;
    both.distortionHighCutHz = distortion.distortionHighCutHz;
    auto combined = prepare(both);
    auto shaper = prepare(distortion);
    auto eq = prepare(equalizer);
    auto reverseEq = prepare(equalizer);
    auto reverseShaper = prepare(distortion);
    const auto passThrough = [](Stereo sample) { return sample; };
    bool stagesDiffer = false;
    for (unsigned frame = 0; frame < 1024; ++frame) {
        const Stereo input{.3 * std::sin(frame * .0576), .21 * std::cos(frame * .061)};
        const auto shaped = shaper->process(input, passThrough);
        const auto expected = eq->process(shaped, passThrough);
        const auto actual = combined->process(input, passThrough);
        const auto reversed = reverseShaper->process(reverseEq->process(input, passThrough), passThrough);
        assert(actual.left == expected.left && actual.right == expected.right);
        stagesDiffer |= std::abs(reversed.left - expected.left) > 1e-4;
    }
    assert(stagesDiffer);
}

void verifySharedWaveShaper(const virion::ti2::FilterTables& tables) {
    using namespace virion;
    for (bool expanded : {false,true}) for (bool imported : {false,true}) {
        auto effects=std::make_unique<Effects>();
        effects->prepare(48000.);
        effects->setTI2WaveShaperTables(tables);
        EffectsSettings settings;
        settings.expanded=expanded;
        settings.chorusMix=settings.delayMix=settings.reverbMix=0.;
        settings.distortionType=6;
        settings.distortionMix=1.;
        settings.distortionHighCutHz=20.;
        effects->setSettings(settings,120.,true,imported);
        const auto wet=effects->process({.01,-.01});
        assert(std::abs(wet.left-.04)<.00001 && std::abs(wet.right+.04)<.00001);
    }
}
} // namespace

int main() {
    using namespace virion::ti2;
    FilterTables tables;
    tables.hardInputGain.fill(0x100000);
    tables.shaperOutputGain.fill(0x400000);
    for (unsigned index=0; index<tables.shaperCurve.size(); ++index) {
        const auto coordinate=(int32_t(index)-64)*(1<<17);
        tables.shaperCurve[index]=std::clamp(coordinate,-0x800000,0x7fffff);
    }

    LegacyDistortion insert;
    insert.prepare(48000);
    insert.configure(6,20.0,true);
    assert(!insert.enabled());

    tables.hasParallelShaper=true;
    insert.setWaveShaperTables(tables);
    insert.configure(6,20.0,false);
    assert(!insert.enabled());
    insert.configure(6,20.0,true);
    assert(insert.enabled());
    const auto wet=insert.process({.01,-.01},1.0);
    // In the linear fixture the doubled 1/8 pre-gain, 64x phase scale
    // and quarter post-gain give an approximately fourfold response.
    assert(std::abs(wet[0]-.04)<.00001);
    assert(std::abs(wet[1]+.04)<.00001);
    insert.reset();
    const auto silent=insert.process({0.0,0.0},1.0);
    assert(silent[0]==0.0 && silent[1]==0.0);

    insert.configure(6,21.0,true);
    assert(insert.enabled());
    assert(insert.process({.01,-.01},1.0)==wet);
    insert.reset();
    insert.configure(6,20480.0,true);
    assert(insert.enabled());
    const auto filtered=insert.process({.01,-.01},1.0);
    assert(filtered[0]>0.0 && filtered[0]<wet[0]*.01);
    assert(filtered[1]<0.0 && std::abs(filtered[1])<std::abs(wet[1])*.01);
    const auto tail=insert.process({0.0,0.0},1.0);
    assert(tail[0]>filtered[0] && tail[1]<filtered[1]);
    insert.reset();
    assert(insert.process({0.0,0.0},1.0)==silent);
    insert.configure(6,20.0,true);
    assert(insert.process({.01,-.01},1.0)==wet);

    verifyEffectOrder(tables);
    verifySharedWaveShaper(tables);

    insert.prepare(44100);
    insert.configure(6,20.0,true);
    assert(!insert.enabled());
    insert.prepare(48000);
    tables.hasParallelShaper=false;
    insert.setWaveShaperTables(tables);
    insert.configure(6,20.0,true);
    assert(!insert.enabled());
    std::cout << "PASS: TI2 FX Wave Shaper transfer, High Cut lifecycle and resource/rate/profile guards\n";
}

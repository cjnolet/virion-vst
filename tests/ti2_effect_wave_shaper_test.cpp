#include "virion/effects.hpp"
#include "ti2_distortion_wave_fixture.hpp"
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
        const auto primary=distortion_native_fixture::primaryTables();assert(effect->setTI2PrimaryDistortionTables(&primary)&&effect->setTI2WaveShaperTables(tables));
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
        const auto primary=distortion_native_fixture::primaryTables();assert(effects->setTI2PrimaryDistortionTables(&primary)&&effects->setTI2WaveShaperTables(tables));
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

    LegacyDistortion removed;
    for(double rate:{44100.,48000.,96000.})for(bool imported:{false,true}) {
        removed.prepare(rate);removed.configure(6,20.,imported);assert(!removed.enabled());
    }
    tables.hasParallelShaper=true;
    const auto primary=distortion_native_fixture::primaryTables();
    const auto bound=distortion_classic_word::WaveShaperTables::bind(primary,tables);assert(bound);
    std::array<std::array<virion::Stereo,1024>,3> responses{};unsigned scenario=0;
    for(double highcut:{20.,21.,20480.}) {
        distortion_classic_word::WaveShaperRuntime runtime;runtime.prepare(48000);assert(runtime.setTables(&*bound));
        virion::EffectsSettings settings;settings.distortionType=6;settings.distortionMix=1.;settings.drive=1.;settings.distortionHighCutHz=highcut;
        runtime.setBase(settings,false);distortion_classic_word::Graph reference;assert(reference.construct(6));
        for(unsigned vector=0;vector<16;++vector) {
            std::array<std::array<int,64>,2> input{};
            if(!vector){input[0][0]=83886;input[1][0]=-83886;}
            auto expected=input;assert(reference.processOriginal(bound->primary,bound->controls,runtime.visit(),expected,&bound->transfer));
            for(unsigned i=0;i<64;++i) {
                const auto actual=runtime.process({input[0][i]/8388608.,input[1][i]/8388608.});assert(actual);
                assert(actual->left==expected[0][i]/8388608.&&actual->right==expected[1][i]/8388608.);responses[scenario][vector*64+i]=*actual;
            }
        }
        runtime.reset();const auto silent=runtime.process({0.,0.});assert(silent&&silent->left==0.&&silent->right==0.);
        ++scenario;
    }
    bool changed=false,tail=false;
    for(unsigned i=0;i<1024;++i) {
        changed|=responses[0][i].left!=responses[2][i].left;
        if(i)tail|=responses[2][i].left!=0.;
    }
    assert(changed&&tail);
    verifyEffectOrder(tables);verifySharedWaveShaper(tables);
    std::cout << "PASS: native TI2 Wave Shaper transfer, original High Cut histories/reset, EQ order, resource/rate/profile guards and deleted legacy transfer\n";
}

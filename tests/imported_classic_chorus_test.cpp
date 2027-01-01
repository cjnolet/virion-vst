#include "virion/effects.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace virion;

namespace {
enum class Profile { imported, native, research, expanded, expandedResearch };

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
    effects.setTI2ResearchModels((profile == Profile::research || profile == Profile::expandedResearch));
    effects.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(65));
    if (loadedRateTable) {
        std::array<std::int32_t, 37> curve{};
        curve.fill(8000000);
        effects.setTI2ClassicChorusRateCurve(curve);
    }

    EffectsSettings settings;
    settings.expanded = profile == Profile::expanded || profile == Profile::expandedResearch;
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


void verifyLiveExpandedClassicSecondaryNull() {
    Effects edited, unchanged;
    edited.prepare(48000);unchanged.prepare(48000);
    EffectsSettings settings;
    settings.expanded=true;settings.chorusType=1;settings.chorusMix=.6;
    settings.chorusRateHz=.35;settings.chorusDepthMs=2;settings.chorusDelayMs=7;
    settings.chorusFeedback=.35;settings.chorusSecondaryMix=0;
    settings.delayMix=settings.reverbMix=settings.distortionMix=0;
    edited.setSettings(settings,120,true,true);unchanged.setSettings(settings,120,true,true);
    double tailEnergy=0;unsigned differsFromInput=0;
    for(unsigned frame=0;frame<8192;++frame) {
        if(frame==512||frame==4096) {
            auto update=settings;update.chorusSecondaryMix=frame==512?1.:.25;
            edited.setSettings(update,120,true,true);
            unchanged.setSettings(settings,120,true,true);
        }
        if(frame==3072){edited.reset();unchanged.reset();}
        const double input=frame<6144?.11*std::sin(2*pi*347*frame/48000)+.05*std::sin(2*pi*1879*frame/48000):0.;
        const auto actual=edited.process({input,.7*input});
        const auto expected=unchanged.process({input,.7*input});
        check(actual.left==expected.left&&actual.right==expected.right,
              "Expanded imported Classic A104 live edits must preserve audio and histories");
        if(actual.left!=input||actual.right!=.7*input)++differsFromInput;
        if(frame>=6144)tailEnergy+=std::abs(actual.left)+std::abs(actual.right);
    }
    check(differsFromInput>100&&tailEnergy>0,"Expanded Classic null must retain audible processing and tail");
}

unsigned firstClassicReturn(unsigned waveform) {
    Effects effects;
    effects.prepare(48000);
    std::array<std::int32_t,37> curve{};
    curve.fill(8000000);
    effects.setTI2ClassicChorusRateCurve(curve);
    EffectsSettings settings;
    settings.chorusType=1;
    settings.chorusWaveform=waveform;
    settings.chorusMix=1;
    settings.chorusDepthMs=0;
    settings.chorusDelayMs=.05+39.95*25/127.;
    settings.chorusFeedback=0;
    settings.delayMix=settings.reverbMix=settings.distortionMix=0;
    effects.setSettings(settings,120,true,true);
    for(unsigned frame=0;frame<2048;++frame) {
        const double input=frame==0?.125:0.;
        if(std::abs(effects.process({input,input}).left)>1e-8)return frame;
    }
    return 2048;
}
}

int main() {
    verifyLiveExpandedClassicSecondaryNull();
    unsigned pairs = 0;
    for (double rate : {44100.0, 48000.0})
        for (auto profile : {Profile::imported, Profile::native, Profile::research, Profile::expanded, Profile::expandedResearch})
            for (unsigned type = 1; type <= 6; ++type)
                for (unsigned waveform = 0; waveform < 6; ++waveform)
                    for (bool loadedRateTable : {false, true}) {
                        const auto dryTap = render(profile, type, waveform, 0, loadedRateTable, rate);
                        const auto wetTap = render(profile, type, waveform, 1, loadedRateTable, rate);
                        const bool same = std::equal(dryTap.begin(), dryTap.end(), wetTap.begin(),
                            [](Stereo a, Stereo b) { return a.left == b.left && a.right == b.right; });
                        const bool expectNull = (profile == Profile::imported || profile == Profile::expanded) && type == 1;
                        check(same == expectNull, "Classic chorus secondary-tap contract failed");
                        ++pairs;
                    }
    check(firstClassicReturn(0)==201 && firstClassicReturn(1)==201,
          "TI Classic Chorus uses the original delay count for sine and triangle");
    const auto sine=render(Profile::imported,1,0,0,true,48000);
    const auto triangle=render(Profile::imported,1,1,0,true,48000);
    check(!std::equal(sine.begin(),sine.end(),triangle.begin(),
                      [](Stereo a,Stereo b){return a.left==b.left && a.right==b.right;}),
          "TI Classic Chorus triangle modulates the same delay with its own waveform");
    std::cout << "PASS " << pairs << " Classic Chorus secondary-tap pairs and recovered sine/triangle delays\n";
}

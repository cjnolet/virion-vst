#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include "ti2_distortion_legacy_common_fixture.hpp"
#ifdef VIRION_TEST_ENABLE_TYPE5_HP_CANDIDATE
#include "virion/ti2_type5_hp_private.hpp"
#endif
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
void check(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
bool equal(virion::Stereo a,virion::Stereo b) {
    return a.left==b.left&&a.right==b.right;
}
}

// Identity callbacks observe an actual processing boundary. With all later
// modules disabled, the HP input must equal an independent no-HP chain output.
// Active Digital distortion and Chorus make the old pre-insert boundary a
// nontrivial negative control. No firmware tables or reference audio required.
int main() {try {
#ifdef VIRION_TEST_ENABLE_TYPE5_HP_CANDIDATE
    virion::ti2::type5_hp_private::enabled=true;
#endif
    using namespace virion;
    // Selector 5 requires the native Digital resource. These authored tables
    // exercise routing contracts only; they make no TI2 fidelity claim.
    const auto tables=distortion_native_fixture::legacyCommonTables();
    unsigned frames=0,nonlinearFrames=0,chorusFrames=0;
    for(unsigned rawDrive:{0u,64u,127u})for(double mix:{.25,1.})
    for(bool chorus:{false,true}) {
        auto actual=std::make_unique<Effects>();
        auto reference=std::make_unique<Effects>();
        actual->prepare(48000.);reference->prepare(48000.);
        check(actual->setTI2LegacyCommonDistortionTables(&tables)&&
              reference->setTI2LegacyCommonDistortionTables(&tables),
              "authored Digital resource must install");
        EffectsSettings settings;settings.expanded=true;
        settings.distortionEnabled=true;settings.distortionType=5;
        settings.drive=1.+19.*rawDrive/127.;settings.distortionMix=mix;
        settings.distortionHighCutHz=20.;settings.distortionTreble=0.;
        settings.chorusEnabled=chorus;settings.chorusMix=chorus?.4:0.;
        settings.chorusRateHz=.73;settings.chorusDepthMs=3.;
        settings.phaserEnabled=false;settings.phaserMix=0.;
        settings.delayEnabled=false;settings.delayMix=0.;
        settings.reverbEnabled=false;settings.reverbMix=0.;
        settings.characterEnabled=false;settings.eqEnabled=false;
        settings.filterBankEnabled=false;
        actual->setSettings(settings,120.,true,true);
        reference->setSettings(settings,120.,true,true);
        for(unsigned frame=0;frame<8192;++frame) {
            if(frame==4096) {
                settings.drive=1.+19.*(127u-rawDrive)/127.;
                actual->setSettings(settings,120.,true,true);
                reference->setSettings(settings,120.,true,true);
            }
            if(frame==6144) {actual->reset();reference->reset();}
            const Stereo input{.13*std::sin(2*pi*173*frame/48000.)+.017,
                               .09*std::sin(2*pi*1327*frame/48000.)-.011};
            unsigned callbacks=0;Stereo observed{};
            const auto allocations=allocation_probe::allocations;
            allocation_probe::trackAllocations=true;
            const auto expected=reference->process(input);
            const auto result=actual->process(input,[&](Stereo signal) {
                ++callbacks;observed=signal;return signal;
            });
            allocation_probe::trackAllocations=false;
            check(allocation_probe::allocations==allocations,"processing allocated");
            check(callbacks==1,"Digital MAIN HP must run exactly once");
            check(std::isfinite(result.left)&&std::isfinite(result.right),"nonfinite output");
            check(equal(result,expected),"identity observation changed chain output");
            check(equal(observed,expected),"Digital MAIN HP must follow distortion and Chorus");
            nonlinearFrames+=!equal(expected,input);
            chorusFrames+=chorus&&!equal(expected,input);
            ++frames;
        }
    }
    check(frames==98304&&nonlinearFrames>1000&&chorusFrames>1000,"vacuous order fixture");
    std::cout<<"PASS Digital MAIN HP after inserts/Chorus; frames="<<frames
             <<" nonlinear="<<nonlinearFrames<<" chorus="<<chorusFrames
             <<"; Drive/Mix/automation/reset/allocation controls\n";
    return 0;
} catch(const std::exception& error) {
    allocation_probe::trackAllocations=false;
    std::cerr<<error.what()<<'\n';return 1;
}}

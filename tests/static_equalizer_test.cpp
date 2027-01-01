#define VIRION_EFFECTS_TEST_COUNTERS 1
#include "virion/effects.hpp"
#include "virion/patch_equal.hpp"
#include "virion/preset_io.hpp"
#include "allocation_probe.hpp"
#include "ti2_distortion_legacy_rate_fixture.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>

namespace {
using namespace virion;
void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
EffectsSettings dry() {
    EffectsSettings s;
    // Isolate EQ bypass/identity; Light Mix0 now runs a native dry gain stage.
    s.distortionEnabled=false;
    s.chorusMix=s.delayMix=s.reverbMix=s.distortionMix=0;
    return s;
}
Stereo input(unsigned i,double rate) {
    const auto x=.03*std::sin(2*pi*83*i/rate)+.02*std::sin(2*pi*1731*i/rate);
    return {x,.7*x};
}
void staticResponse() {
    for(const auto rate:{44100.,48000.,96000.})for(const bool imported:{false,true}) {
        Effects subject,expanded,unchanged;
        subject.prepare(rate);expanded.prepare(rate);unchanged.prepare(rate);
        for(const unsigned band:{0u,1u,2u,3u})for(const auto gain:{-12.,12.}) {
            auto s=dry();
            if(band==0||band==3)s.eqLowGainDb=gain;
            if(band==1||band==3)s.eqMidGainDb=-gain;
            if(band==2||band==3)s.eqHighGainDb=gain;
            subject.setTILegacyModules(0);
            subject.setSettings(s,120,true,imported);
            // Admission is independent of the TI coefficient profile. Native
            // controls still agree with the unchanged expanded processor;
            // imported controls agree with explicitly assigned TI EQ. Expanded
            // FX intentionally retains its separate, generic research model.
            auto reference=s;reference.expanded=!imported;
            expanded.setTILegacyModules(imported?Effects::tiLegacyModuleForMatrixDestination(117):0);
            expanded.setSettings(reference,120,true,imported);
            unchanged.setSettings(dry(),120,true,imported);
            subject.reset();expanded.reset();unchanged.reset();
            double audible=0;
            for(unsigned i=0;i<4096;++i) {
                const auto in=input(i,rate);
                const auto a=subject.process(in),b=expanded.process(in),c=unchanged.process(in);
                check(a.left==b.left&&a.right==b.right,"static EQ agrees with its independently admitted coefficient profile");
                audible+=std::abs(a.left-c.left)+std::abs(a.right-c.right);
            }
            check(audible>.01,"every non-flat static EQ band is audible without assignments");
            check(subject.wetWorkCounts()[unsigned(EffectModule::equalizer)]>0,"static EQ actually runs wet work");
            s.eqEnabled=false;subject.setSettings(s,120,true,imported);
            const auto before=subject.wetWorkCounts();
            for(unsigned i=0;i<128;++i) {
                const auto in=input(i,rate),a=subject.process(in);
                check(a.left==in.left&&a.right==in.right,"explicit EQ bypass remains exactly dry");
            }
            check(subject.wetWorkCounts()==before,"bypassed static EQ performs no wet work");
            s.eqEnabled=true;subject.setSettings(s,120,true,imported);
            for(unsigned i=0;i<128;++i) {
                const auto a=subject.process({0,0});
                check(a.left==0&&a.right==0,"static EQ re-enable never revives a bypassed history");
            }
        }
        subject.setSettings(dry(),120,true,imported);
        const auto before=subject.wetWorkCounts();
        for(unsigned i=0;i<128;++i) {
            const auto in=input(i,rate),a=subject.process(in);
            check(a.left==in.left&&a.right==in.right,"flat EQ preserves raw audio exactly");
        }
        check(subject.wetWorkCounts()==before,"flat EQ sleeps");
    }
}
void perBandBypass() {
    constexpr std::array switches{&EffectsSettings::eqLowEnabled,&EffectsSettings::eqMidEnabled,
                                  &EffectsSettings::eqHighEnabled};
    constexpr std::array gains{&EffectsSettings::eqLowGainDb,&EffectsSettings::eqMidGainDb,
                               &EffectsSettings::eqHighGainDb};
    const auto coefficients=[](const ExtendedEffects::EqualizerSection& band) {
        return std::array{band.b0,band.b1,band.b2,band.a1,band.a2};
    };
    for(const bool imported:{false,true})for(const bool expanded:{false,true}) {
        Effects subject,reference;
        subject.prepare(48000);reference.prepare(48000);
        auto full=dry();full.expanded=expanded;
        full.eqLowGainDb=12;full.eqMidGainDb=-8;full.eqHighGainDb=4;
        for(std::size_t band=0;band<switches.size();++band) {
            subject.setSettings(full,120,true,imported);
            reference.setSettings(full,120,true,imported);
            subject.reset();reference.reset();
            for(unsigned i=0;i<256;++i) {
                const auto in=input(i,48000);
                (void)subject.process(in);(void)reference.process(in);
            }
            auto bypassed=full;bypassed.*switches[band]=false;
            auto flat=full;flat.*gains[band]=0;
            subject.setSettings(bypassed,120,true,imported);
            reference.setSettings(flat,120,true,imported);
            for(unsigned i=256;i<1024;++i) {
                const auto in=input(i,48000);
                const auto a=subject.process(in),b=reference.process(in);
                check(a.left==b.left && a.right==b.right,
                      "an explicitly disabled band matches zero gain and retains the other bands' history");
            }
            Patch shown,expected;shown.tiModulation.enabled=expected.tiModulation.enabled=imported;
            shown.effects=bypassed;expected.effects=flat;
            const auto a=Effects::baseEqualizerCoefficients(shown,48000);
            const auto b=Effects::baseEqualizerCoefficients(expected,48000);
            for(std::size_t i=0;i<a.size();++i)
                check(coefficients(a[i])==coefficients(b[i]),"the display transfer omits only the disabled band");
        }
    }
}
void bandBypassModulation() {
    for(const bool expanded:{false,true}) {
        Effects subject;subject.prepare(48000);
        subject.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(117));
        auto s=dry();s.expanded=expanded;s.eqMidEnabled=false;
        subject.setSettings(s,120,true,true);
        std::array<double,128> offsets{};offsets[117]=.25;
        subject.setTIMatrixModulation(offsets);
        const auto wet=subject.wetWorkCounts();
        for(unsigned i=0;i<256;++i) {
            const auto in=input(i,48000),out=subject.process(in);
            check(in.left==out.left && in.right==out.right,"modulation cannot wake a disabled Mid band");
        }
        check(subject.wetWorkCounts()==wet,"an EQ with no active band performs no wet work");
        s.eqMidEnabled=true;
        subject.setSettings(s,120,true,true);
        double moved=0;
        for(unsigned i=0;i<256;++i) {
            const auto in=input(i,48000),out=subject.process(in);
            moved+=std::abs(in.left-out.left);
        }
        check(moved>.01,"re-enabling Mid restores its retained modulation offset");
        s.eqMidEnabled=false;
        subject.setSettings(s,120,true,true);
        s.eqMidEnabled=true;
        subject.setSettings(s,120,true,true);
        const auto silence=subject.process({0,0});
        check(silence.left==0 && silence.right==0,"re-enabling a band cannot revive its old history");
    }
}
void bandBypassPersistence() {
    Patch preset;
    preset.effects.eqLowEnabled=preset.effects.eqMidEnabled=preset.effects.eqHighEnabled=false;
    preset.effects.eqLowGainDb=12;preset.effects.eqMidGainDb=-8;preset.effects.eqHighGainDb=4;
    for(const auto save:{savePreset,saveSparsePreset}) {
        std::ostringstream output;
        check(save(output,preset),"EQ band switches and saved knob settings serialize");
        Patch restored;std::istringstream encoded(output.str());
        check(loadPreset(encoded,restored) && samePatch(preset,restored),"native presets recall the switches and saved gains");

        auto older=output.str();
        for(const char* key:{"eqLowEnabled","eqMidEnabled","eqHighEnabled"}) {
            const std::string line=std::string("effects.")+key+" 0\n";
            const auto position=older.find(line);
            check(position!=std::string::npos,"each switched-off band is present in saved state");
            older.erase(position,line.size());
        }
        std::istringstream oldState(older);
        check(loadPreset(oldState,restored) && restored.effects.eqLowEnabled &&
              restored.effects.eqMidEnabled && restored.effects.eqHighEnabled &&
              restored.effects.eqMidGainDb==preset.effects.eqMidGainDb,"older presets default every band to enabled");
    }
}
void lifecycle() {
    Effects subject,reference;subject.prepare(48000);reference.prepare(48000);
    auto s=dry();s.eqLowGainDb=16;s.eqMidGainDb=-16;s.eqHighGainDb=16;
    subject.setSettings(s,120,true,true);reference.setSettings(s,120,true,true);
    for(unsigned i=0;i<6000;++i) {
        if(i==1000||i==3000) {
            subject.setTILegacyModules(i==1000?Effects::tiLegacyModuleForSoftDestination(112):0);
            subject.setSettings(s,120,false,true);
        }
        const auto a=subject.process(input(i,48000)),b=reference.process(input(i,48000));
        check(a.left==b.left&&a.right==b.right,"adding or removing EQ assignments preserves its running history");
    }
    Patch saved;saved.effects=s;
    std::ostringstream output;check(savePreset(output,saved),"static EQ preset saves");
    Patch restored;std::istringstream stream(output.str());check(loadPreset(stream,restored),"static EQ preset restores");
    subject.setSettings(restored.effects,120,true,true);reference.setSettings(s,120,true,true);
    subject.reset();reference.reset();
    for(unsigned i=0;i<256;++i) {
        const auto a=subject.process(input(i,48000)),b=reference.process(input(i,48000));
        check(a.left==b.left&&a.right==b.right,"restoring a static EQ preset restores its audio without assignments");
    }
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<256;++i) {
        s.eqLowGainDb=(i%3)?12:0;s.eqMidGainDb=s.eqHighGainDb=0;s.eqEnabled=(i%5)!=0;
        subject.setSettings(s,120,false,true);subject.process(input(i,48000));
    }
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"live static EQ gain and bypass changes allocate nothing");
}
void reducerOrder() {
    const auto tables=distortion_native_fixture::legacyRateTables();
    Effects subject;subject.prepare(48000);check(subject.setTI2LegacyReducerTables(&tables),"native reducer resource binds");
    auto s=dry();s.distortionEnabled=true;s.distortionType=9;s.distortionMix=.5;s.eqLowGainDb=12;
    subject.setSettings(s,120,true,true);
    ti2::distortion_rate_word::LegacyRuntime reducer;reducer.prepare(48000);
    check(reducer.setTables(&tables),"independent native reducer binds");reducer.setBase(s,false);
    ExtendedEffects eq;eq.prepare(48000);eq.setTIEqualizerProfile(true);eq.setSettings(s,120.);
    for(unsigned i=0;i<512;++i) {
        const auto in=input(i,48000);const auto reduced=reducer.process(in);check(bool(reduced),"native reducer runs");
        const auto expected=eq.processTIEqualizer(*reduced);Stereo observed{};
        const auto actual=subject.process(in,[&](Stereo x){observed=x;return x;});
        check(observed.left==expected.left&&observed.right==expected.right&&actual.left==expected.left&&actual.right==expected.right,
              "native Old Rate Reducer feeds static EQ then the output high pass");
    }
    Effects research;research.prepare(48000);check(research.setTI2LegacyReducerTables(&tables),"research rejection control binds");
    research.setTI2ResearchModels(true);research.setSettings(s,120,true,true);
    check(!research.supportsTI2LegacyReducers(s),"research profile rejects native reducer without selecting an approximation");
}
void neutralReducerAssignment() {
    const auto tables=distortion_native_fixture::legacyRateTables();
    Effects routed,plain,eqOnly;
    routed.prepare(48000);plain.prepare(48000);eqOnly.prepare(48000);
    check(routed.setTI2LegacyReducerTables(&tables)&&plain.setTI2LegacyReducerTables(&tables),"native reducer order resources bind");
    auto s=dry();s.distortionEnabled=true;s.distortionType=9;s.distortionMix=1.;s.drive=1.+19.*96./127.;
    const auto module=Effects::tiLegacyModuleForMatrixDestination(117);
    routed.setTILegacyModules(module);routed.setSettings(s,120,true,true);plain.setSettings(s,120,true,true);
    auto eqSettings=s;eqSettings.distortionEnabled=false;eqSettings.distortionType=0;eqSettings.distortionMix=0.;
    eqOnly.setTILegacyModules(module);eqOnly.setSettings(eqSettings,120,true,true);
    ti2::distortion_rate_word::LegacyRuntime reducer;reducer.prepare(48000);
    check(reducer.setTables(&tables),"native reducer assignment reference binds");reducer.setBase(s,false);
    const auto bus=[](Stereo x){return Stereo{x.left+.03125,x.right-.03125};};
    for(unsigned i=0;i<512;++i) {
        const auto in=input(i,48000);const auto reduced=reducer.process(in);check(bool(reduced),"native reference runs");
        const auto expected=eqOnly.process(*reduced,bus);
        const auto a=routed.process(in,bus),b=plain.process(in,bus);
        check(a.left==b.left&&a.right==b.right&&a.left==expected.left&&a.right==expected.right,
              "neutral imported EQ assignment preserves native reducer then EQ/high-pass order");
    }
    std::array<double,128> offsets{};offsets[117]=.25;routed.setTIMatrixModulation(offsets);eqOnly.setTIMatrixModulation(offsets);
    Stereo observed{},expectedObserved{};const auto reduced=reducer.process({.25,-.125});check(bool(reduced),"modulated native reference runs");
    const auto expected=eqOnly.process(*reduced,[&](Stereo x){expectedObserved=x;return bus(x);});
    const auto actual=routed.process({.25,-.125},[&](Stereo x){observed=x;return bus(x);});
    check(observed.left==expectedObserved.left&&observed.right==expectedObserved.right&&actual.left==expected.left&&actual.right==expected.right,
          "moving imported EQ assignment preserves native reducer then modulated EQ/high-pass order");
}

}
int main() {
    staticResponse();perBandBypass();bandBypassModulation();bandBypassPersistence();
    lifecycle();reducerOrder();neutralReducerAssignment();
    std::cout<<"PASS: static EQ, per-band bypass and display, modulation, state, order and allocation\n";
}

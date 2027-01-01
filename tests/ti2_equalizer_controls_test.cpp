#include "virion/effects.hpp"
#include <cstdlib>
#include <iostream>

namespace {
void check(bool condition,const char* message) {
    if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
double sample(unsigned i){return .03*std::sin(2*virion::pi*double(i)*.0137)+(i==0?.01:0.);}
void shelfPoleIsGainIndependent() {
    using namespace virion;
    for(double rate:{44100.,48000.})for(bool high:{false,true}) {
        std::array<std::array<double,32>,2> tails{};
        for(unsigned sign=0;sign<2;++sign) {
            EffectsSettings settings;
            settings.distortionEnabled=false; // Isolate EQ from native Light's dry gain.
            settings.eqLowFrequencyHz=124;
            settings.eqHighFrequencyHz=1000*std::pow(20.,64./127.);
            if(high)settings.eqHighGainDb=sign?8:4;
            else settings.eqLowGainDb=sign?8:4;
            Effects effect;effect.prepare(rate);effect.setSettings(settings,120,true,true);
            for(unsigned i=0;i<32;++i)
                tails[sign][i]=effect.process({i==0?.01:0.,0}).left;
        }
        // The observed original shelves have one decaying mode whose pole
        // stays fixed between positive gains. Cuts have a separately measured
        // gain-dependent analog-domain pole. This rejects the former RBJ
        // second-order/gain-dependent shape without fitting its output level.
        for(unsigned i=3;i<32;++i) {
            check(std::abs(tails[0][i]*tails[0][1]-tails[0][i-1]*tails[0][2])<1e-18,
                  "TI shelf impulse tail has exactly one decaying mode");
            check(std::abs(tails[0][i]*tails[1][i-1]-tails[1][i]*tails[0][i-1])<1e-18,
                  "TI shelf pole is independent of positive boost gain");
        }
        check(std::abs(tails[0][1])+std::abs(tails[1][1])>1e-7,
              "shelf pole control is audible rather than a dry null");
    }
}
}
int main() {
    using namespace virion;
    shelfPoleIsGainIndependent();
    for(double rate:{44100.,48000.})for(double gain:{-8.,8.}) {
        EffectsSettings base;base.eqMidFrequencyHz=20.*std::exp2(10.*84/127.);
        base.distortionEnabled=false;
        base.eqMidQ=.1*std::pow(120.,64./127.);
        auto moved=base;moved.eqMidGainDb=gain;
        Effects matrix,staticValue,native;
        ExtendedEffects generic;
        for(auto* effect:{&matrix,&staticValue,&native})effect->prepare(rate);
        generic.prepare(rate);
        matrix.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(117));
        matrix.setSettings(base,120,true,true);
        std::array<double,128> offsets{};offsets[117]=gain/32.;matrix.setTIMatrixModulation(offsets);
        staticValue.setSettings(moved,120,true,true);
        native.setSettings(moved,120,true,false);generic.setSettings(moved,120);
        Effects nativeMatrix,nativeTarget;
        nativeMatrix.prepare(rate);nativeTarget.prepare(rate);
        nativeMatrix.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(117));
        nativeMatrix.setSettings(base,120,true,false);
        nativeTarget.setSettings(moved,120,true,false);
        auto nativeOffsets=offsets;nativeOffsets[117]=gain/48.;
        nativeMatrix.setTIMatrixModulation(nativeOffsets);
        for(unsigned i=0;i<8192;++i) {
            const Stereo input{sample(i),sample(i+7)};
            const auto a=matrix.process(input),b=staticValue.process(input);
            check(a.left==b.left && a.right==b.right,
                  "TI EQ matrix gain and a static equal gain derive identical bandwidth and center controls");
            const auto c=native.process(input),d=generic.processTIEqualizer(input);
            check(c.left==d.left && c.right==d.right,
                  "native-authored EQ retains the original generic coefficient path exactly");
            const auto e=nativeMatrix.process(input),f=nativeTarget.process(input);
            check(e.left==f.left && e.right==f.right,
                  "native-authored modulation retains its wider gain range");
        }
        matrix.setSettings(moved,120,true,false);matrix.reset();native.reset();
        for(unsigned i=0;i<1024;++i) {
            const Stereo input{sample(i),sample(i+9)};
            const auto a=matrix.process(input),b=native.process(input);
            check(a.left==b.left && a.right==b.right,"TI profile removal clears the coefficient-profile cache");
        }
    }
    for(double sign:{-1.,1.}) {
        Effects matrix,target;matrix.prepare(48000);target.prepare(48000);
        EffectsSettings base;base.eqMidGainDb=sign*12.;
        base.distortionEnabled=false;
        matrix.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(117));
        matrix.setSettings(base,120,true,true);
        std::array<double,128> offsets{};offsets[117]=sign*.5;matrix.setTIMatrixModulation(offsets);
        base.eqMidGainDb=sign*16.;target.setSettings(base,120,true,true);
        for(unsigned i=0;i<2048;++i) {
            const Stereo input{sample(i),sample(i+3)};
            const auto a=matrix.process(input),b=target.process(input);
            check(a.left==b.left && a.right==b.right,
                  "imported gain modulation respects original receiver bounds");
        }
    }
    std::cout<<"PASS: EQ gain modulation/static dependency, TI shelf modes, native generic path and profile restore at both rates\n";
}

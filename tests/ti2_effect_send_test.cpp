#include "virion/engine.hpp"
#include <cassert>
#include <iostream>

int main(){
    using namespace virion;
    // Original Tape dry controls stay at unity through raw96, then fade.
    // Test both static and selectively modulated dispatch; the first 128
    // samples precede either head, so wet coloration cannot mask dry loss.
    for(double rate:{44100.,48000.})for(bool selective:{false,true})
      for(bool imported:{false,true})for(unsigned raw:{32u,64u,96u,112u,127u}) {
        Effects fx;fx.prepare(rate);
        if(selective)fx.setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(70));
        EffectsSettings s;s.distortionEnabled=false; // Isolate send/return algebra from native Light dry gain.
        s.expanded=false;s.delayType=1;s.delayMode=18;
        s.delayMix=raw/127.;s.delayFeedback=0;s.chorusMix=s.reverbMix=s.distortionMix=0.;
        s.tapeLeftClock=4;s.tapeRightClock=3;
        fx.setSettings(s,120,true,imported);
        const double expected=imported ? (raw<=96?1.:raw==112?.5:0.) : 1.-raw/127.;
        for(unsigned i=0;i<128;++i){
            const Stereo input{.1,-.025};const auto out=fx.process(input);
            assert(std::abs(out.left-input.left*expected)<1e-7);
            assert(std::abs(out.right-input.right*expected)<1e-7);
        }
    }
    ti2::EnvelopeTables t;t.hasSustainSlope=true;
    t.attack.fill(4096);t.decay.fill(4096);
    for(unsigned i=0;i<33;++i)t.sustain[i]=std::int32_t(std::int64_t(i)*0x7fffff/32);
    for(bool delay:{false,true}){
        std::int32_t previous=-1;
        for(unsigned raw=0;raw<128;++raw){
            const auto w=ti2::effectSendWords(t.sustain,raw,delay);
            assert(w.wet>=previous&&w.wet<=0x7fffff);previous=w.wet;
            assert(w.dry>=-0x3fffc&&w.dry<=0x7fffff);
            const auto continuous=ti2::effectSendWeights(t.sustain,raw/127.,delay);
            assert(std::abs(continuous[0]-w.dry/8388608.)<1e-14);
            assert(std::abs(continuous[1]-w.wet/8388608.)<1e-14);
        }
    }
    assert(ti2::effectSendWords(t.sustain,96,true).dry==0x7c0000);
    assert(ti2::effectSendWords(t.sustain,127,true).dry==-0x3fffc);
    assert(ti2::effectSendWords(t.sustain,127,false).dry==0);
    // The ordinary Classic Delay profile changes only the return gains. Pure
    // wet playback without the option witnesses the same taps and feedback.
    for(unsigned raw:{0u,80u,96u,127u}){
        Effects candidate,pureWet;
        candidate.prepare(48000);pureWet.prepare(48000);
        candidate.setTI2SendCurve(&t.sustain);
        EffectsSettings s;s.distortionEnabled=false; // Isolate send/return algebra from native Light dry gain.
        s.expanded=false;s.chorusMix=s.distortionMix=s.reverbMix=0;
        s.delayMode=1;s.delaySeconds=.001;s.delayFeedback=.45;
        s.delayMix=raw/127.;candidate.setSettings(s,120,true);
        s.delayMix=1;pureWet.setSettings(s,120,true);
        auto other=t.sustain;
        for (unsigned i=1;i+1<other.size();++i) other[i]/=2;
        auto w=ti2::effectSendWeights(t.sustain,raw/127.,true);
        for(unsigned i=0;i<320;++i){
            if (i==96) {
                candidate.setTI2SendCurve(&other);
                w=ti2::effectSendWeights(other,raw/127.,true);
            }
            const Stereo dry{i==0?.25:0.,i==19?-.125:0.};
            const auto got=candidate.process(dry);
            const auto wet=pureWet.process(dry);
            const auto expected=raw?Stereo{dry.left*w[0]+wet.left*w[1],dry.right*w[0]+wet.right*w[1]}:dry;
            assert(std::abs(got.left-expected.left)<1e-15);
            assert(std::abs(got.right-expected.right)<1e-15);
        }
    }
    for(const auto family:{0,1,2}){
        Effects a,b;a.prepare(48000);b.prepare(48000);b.setTI2SendCurve(&t.sustain);
        EffectsSettings s;s.distortionEnabled=false; // Isolate send/return algebra from native Light dry gain.
        s.expanded=false;s.delayType=family==1?3:0;
        s.delayMode=family==0?2:1;s.delayMix=.7;s.delaySeconds=.001;
        if (family==2) {
            const auto delayModule=Effects::tiLegacyModuleForMatrixDestination(70);
            a.setTILegacyModules(delayModule);b.setTILegacyModules(delayModule);
        }
        a.setSettings(s);b.setSettings(s);
        for(unsigned i=0;i<4096;++i){
            const Stereo input{i==10?.25:0.,i==24?-.125:0.};
            const auto x=a.process(input),y=b.process(input);
            assert(x.left==y.left&&x.right==y.right);
        }
    }

    // A full-wet twin witnesses the same wet history during Send smoothing.
    // Swap only the table at an unchanged Send to exercise cache invalidation.
    for(double rate:{44100.,48000.})for(unsigned mode:{1u,2u,3u})
      for(bool imported:{false,true})for(bool selective:{false,true}){
        Effects candidate, pureWet;
        candidate.prepare(rate);pureWet.prepare(rate);
        candidate.setTI2SendCurve(&t.sustain);
        const auto module=selective?Effects::tiLegacyModuleForMatrixDestination(110):0u;
        candidate.setTILegacyModules(module);pureWet.setTILegacyModules(module);
        EffectsSettings s;s.distortionEnabled=false; // Isolate send/return algebra from native Light dry gain.

        s.chorusMix=s.distortionMix=s.delayMix=0.;
        s.reverbMode=std::uint8_t(mode);
        s.reverbType=3;
        s.reverbPredelayMs=13.;
        s.reverbFeedback=.27;
        s.reverbMix=1.;
        pureWet.setSettings(s,120,true,imported);
        s.reverbMix=56./127.;
        candidate.setSettings(s,120,true,imported);
        Smoother send;
        send.prepare(rate);
        send.reset(s.reverbMix);
        auto other=t.sustain;
        for(unsigned i=1;i+1<other.size();++i)other[i]/=2;
        const auto* table=&t.sustain;
        bool wetHeard=false;
        for(unsigned i=0;i<12000;++i){
            if(i==3000){
                table=&other;
                candidate.setTI2SendCurve(table);
            }
            if(i==5000 || i==9000){
                s.reverbMix=(i==5000?110.:24.)/127.;
                send.target(s.reverbMix);
                candidate.setSettings(s,120,false,imported);
            }
            const Stereo input{.04*std::sin(i*.17),.03*std::cos(i*.09)};
            const auto wet=pureWet.process(input);
            const auto actual=candidate.process(input);
            const double mix=send.next();
            const auto w=ti2::effectSendWeights(*table,mix,false);
            const Stereo expected=imported
                ? Stereo{input.left*w[0]+wet.left*w[1],input.right*w[0]+wet.right*w[1]}
                : Stereo{input.left+mix*(wet.left-input.left),input.right+mix*(wet.right-input.right)};
            if(std::abs(actual.left-expected.left)>1e-15 ||
               std::abs(actual.right-expected.right)>1e-15){
                std::cerr<<"Room Send oracle mismatch at "<<rate<<" Hz, mode "<<mode
                         <<", imported "<<imported<<", selective "<<selective
                         <<", frame "<<i<<"\n";
                return 2;
            }
            wetHeard|=std::abs(wet.left)+std::abs(wet.right)>1e-5;
        }
        assert(wetHeard);
        s.reverbMix=0.;
        candidate.setSettings(s,120,true,imported);
        const auto bypass=candidate.process({.125,-.25});
        assert(bypass.left==.125 && bypass.right==-.25);
        s.reverbMix=64./127.;
        candidate.setSettings(s,120,true,imported);
        for(unsigned i=0;i<4096;++i){
            const auto quiet=candidate.process({});
            assert(quiet.left==0. && quiet.right==0.);
        }
    }
    // A clocked imported room delays the wet input. An ordinary room fed the
    // same delayed signal witnesses the room network and its gain independently.
    for (double rate : {44100., 48000.}) for (double tempo : {75., 150.}) {
        Effects reference, candidate;
        reference.prepare(rate);
        candidate.prepare(rate);
        EffectsSettings room;room.distortionEnabled=false; // Isolated predelay/send oracle.
        room.chorusMix=room.distortionMix=room.delayMix=0.;
        room.reverbMode=1;
        room.reverbMix=.625;
        room.reverbBeats=.25;
        reference.setSettings(room,tempo,true,true);
        room.reverbSync=true;
        candidate.setSettings(room,tempo,true,true);
        // Hall folds the 200 ms division at 75 BPM. At 150 BPM the
        // same final 100 ms period is already within the room's range.
        const auto clockFrames=unsigned(rate*.1);
        for (unsigned frame=0;frame<clockFrames+4096;++frame) {
            const Stereo input{frame==0?.25:0.,frame==17?-.125:0.};
            const Stereo shifted{frame==clockFrames?.25:0.,frame==clockFrames+17?-.125:0.};
            const auto oracle=reference.process(shifted);
            const auto actual=candidate.process(input);
            assert(std::abs(actual.left-(oracle.left+(input.left-shifted.left)*(1.-room.reverbMix)))<1e-15);
            assert(std::abs(actual.right-(oracle.right+(input.right-shifted.right)*(1.-room.reverbMix)))<1e-15);
        }
        // Bypassing clears the wet history, including samples waiting in the
        // predelay; re-enabling must not surface any pre-bypass signal.
        candidate.process({.25,-.125});
        room.reverbMix=0.;
        candidate.setSettings(room,tempo,true,true);
        const auto dry=candidate.process({.125,-.25});
        assert(dry.left==.125 && dry.right==-.25);
        room.reverbMix=.625;
        candidate.setSettings(room,tempo,true,true);
        for (unsigned frame=0;frame<clockFrames+4096;++frame) {
            const auto actual=candidate.process({});
            assert(actual.left==0. && actual.right==0.);
        }
    }
    // Expanded Tape and Feedback Reverb retain their own processors and
    // histories through changes to the legacy send-curve resource.
    for(unsigned family=0;family<3;++family){
        Effects a,b;a.prepare(48000);b.prepare(48000);b.setTI2SendCurve(&t.sustain);
        EffectsSettings s;s.distortionEnabled=false; // Isolate send/return algebra from native Light dry gain.
        s.expanded=true;s.chorusMix=0;s.distortionMix=0;
        if(family==0){s.delayType=3;s.delayMix=.7;s.reverbMode=0;}
        else {s.delayMode=0;s.delayType=0;s.reverbMode=std::uint8_t(family+1);s.reverbMix=.6;}
        a.setSettings(s);b.setSettings(s);
        for(unsigned i=0;i<8192;++i){
            if(i==3001){s.drive=3.3;s.delaySeconds=.03;a.setSettings(s);b.setSettings(s);}
            const Stereo input{.04*std::sin(i*.17),.03*std::cos(i*.09)};
            const auto x=a.process(input),y=b.process(input);
            assert(x.left==y.left&&x.right==y.right);
        }
    }
    const auto playback=[&](bool imported, bool expanded, int overrideMode, bool bindAfterPatch=false) {
        Engine engine;
        Patch patch;
        patch.tiModulation.enabled=imported;
        patch.effects.expanded=expanded;
        patch.effects.delayMode=1;
        patch.effects.delayMix=80./127;
        patch.effects.delaySeconds=.002;
        if (!bindAfterPatch) assert(engine.setTI2EnvelopeTables(t));
        assert(engine.setPatch(patch));
        if (bindAfterPatch) assert(engine.setTI2EnvelopeTables(t));
        if (overrideMode>=0) assert(engine.setTI2EffectSends(overrideMode!=0));
        engine.prepare(48000);
        engine.noteOn(60,100);
        std::array<float,2048> left{},right{};
        engine.render(left.data(),right.data(),left.size());
        return std::array{left,right};
    };
    const auto importedDefault=playback(true,false,-1);
    assert(importedDefault==playback(true,false,1));
    assert(importedDefault==playback(true,false,-1,true));
    assert(importedDefault!=playback(true,false,0));
    assert(playback(false,false,-1)==playback(false,false,0));
    const auto importedExpandedDefault=playback(true,true,-1);
    assert(importedExpandedDefault==playback(true,true,1));
    assert(importedExpandedDefault==playback(true,true,-1,true));
    assert(importedExpandedDefault!=playback(true,true,0));
    assert(playback(false,true,-1)==playback(false,true,0));
    Engine e;assert(!e.setTI2EffectSends(true));assert(e.setTI2EnvelopeTables(t));
    assert(e.setTI2EffectSends(true));e.prepare(48000);e.noteOn(60,100);
    assert(!e.setTI2EffectSends(false));assert(e.activeVoices()==1);
    e.panic();assert(e.setTI2EffectSends(false));
    std::cout<<"PASS: Send signed endpoints, continuous controls, Room and Feedback reverb Send weights, excluded modes and setup guards\n";
}

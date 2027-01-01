// Gate/lifecycle checks preserve the current approximate wet-model policy.
// They do not establish the original TI allocated-Mix0 history contract.
#define VIRION_EFFECTS_TEST_COUNTERS
#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <string>

using namespace virion;
namespace {
void check(bool pass,const char* message) {
    if(!pass){std::cerr<<message<<'\n';std::exit(1);}
}
EffectsSettings dry() {
    EffectsSettings s;
    s.distortionEnabled=false; // Isolate Phaser gates and raw bus boundaries.
    s.distortionMix=s.chorusMix=s.delayMix=s.reverbMix=0;
    s.eqLowGainDb=s.eqMidGainDb=s.eqHighGainDb=0;
    s.characterAmount=0;
    return s;
}
EffectsSettings wet() {
    auto s=dry();
    s.phaserEnabled=true;s.phaserMix=.47;s.phaserStages=4;
    s.phaserRateHz=.81;s.phaserDepth=.61;s.phaserFrequencyHz=850;
    s.phaserFeedback=.37;s.phaserSpread=.73;
    return s;
}
Stereo input(unsigned i,double rate) {
    return {.13*std::sin(2*pi*347*i/rate)+.07*std::sin(2*pi*1879*i/rate),
            .11*std::sin(2*pi*593*i/rate)};
}
bool equal(Stereo a,Stereo b){return a.left==b.left&&a.right==b.right;}
std::uint64_t phaserWork(const Effects& fx){return fx.wetWorkCounts()[unsigned(EffectModule::phaser)];}

// Raw-double output lets the same executable source freeze unchanged profiles
// before and after the source candidate. Hashing/temporary storage is external.
void compatibility(unsigned profile,double rate) {
    Effects fx;fx.prepare(rate);
    const bool imported=profile==0||profile==2||profile==4||profile>=6;
    const bool expanded=profile==1||profile==2;
    const bool research=profile==3||profile==4;
    fx.setTI2ResearchModels(research);
    fx.setTILegacyModules(profile==5||profile==6?4u:0u);
    auto s=wet();s.expanded=expanded;
    if(profile==7)s.phaserMix=0;
    if(profile==8)s.phaserEnabled=false;
    // Profile0: ordinary native, profile9: ordinary imported zero Mix with
    // another admitted module. No routed phaser parameter is silently added.
    bool actualImported=profile==0?false:imported;
    if(profile==9){s.phaserMix=0;fx.setTILegacyModules(32);}
    fx.setSettings(s,120,true,actualImported);fx.reset();
    for(unsigned i=0;i<16384;++i) {
        if(i==2048){s.phaserFrequencyHz=1300;s.phaserRateHz=1.13;fx.setSettings(s,120,false,actualImported);}
        if(i==4096){s.phaserMix=0;fx.setSettings(s,120,false,actualImported);}
        if(i==4224){if(profile!=7&&profile!=9)s.phaserMix=.62;fx.setSettings(s,120,false,actualImported);}
        if(i==6144){s.phaserEnabled=false;fx.setSettings(s,120,false,actualImported);}
        if(i==6272){if(profile!=8)s.phaserEnabled=true;fx.setSettings(s,120,false,actualImported);}
        if(i==8192)fx.reset();
        if(i==10240){s.phaserDepth=.2;s.phaserFeedback=-.31;fx.setSettings(s,150,false,actualImported);}
        if((i==11008||i==11264)&&profile>=1&&profile<=6) {
            actualImported=!actualImported;fx.setSettings(s,150,false,actualImported);
        }
        const auto out=fx.process(i<12288?input(i,rate):Stereo{},[](Stereo x){return Stereo{x.left*.75,x.right*.75};});
        check(std::isfinite(out.left)&&std::isfinite(out.right),"compatibility stream must be finite");
        std::cout.write(reinterpret_cast<const char*>(&out),sizeof(out));
    }
}

void staticResponse() {
    for(double rate:{8000.,44100.,48000.,96000.}) {
        Effects subject,plain;
        subject.prepare(rate);plain.prepare(rate);
        auto s=wet();subject.setSettings(s,120,true,true);
        auto off=s;off.phaserMix=0;plain.setSettings(off,120,true,true);
        double difference=0;unsigned callbackCalls=0;
        for(unsigned i=0;i<4096;++i) {
            const auto x=input(i,rate);
            const auto a=subject.process(x,[&](Stereo signal){++callbackCalls;check(equal(signal,x),"bus callback retains its input boundary");return signal;});
            const auto b=plain.process(x);
            check(std::isfinite(a.left)&&std::isfinite(a.right),"static phaser output is finite");
            check(equal(b,x),"zero Mix is exactly dry");
            difference+=std::abs(a.left-b.left)+std::abs(a.right-b.right);
        }
        check(callbackCalls==4096,"bus callback runs once per sample");
        check(difference>.01,"ordinary imported authored phaser has nonzero response without assignments");
        check(phaserWork(subject)==4096,"ordinary imported authored phaser executes wet work");
        check(phaserWork(plain)==0,"zero Mix executes no wet work");
    }
}

void lifecycle() {
    for(bool disable:{false,true})for(double rate:{44100.,48000.,96000.}) {
        Effects subject;subject.prepare(rate);
        auto s=wet();subject.setSettings(s,120,true,true);
        for(unsigned i=0;i<2048;++i)subject.process(input(i,rate));
        const auto before=phaserWork(subject);
        if(disable)s.phaserEnabled=false;else s.phaserMix=0;
        subject.setSettings(s,120,false,true);
        for(unsigned i=0;i<128;++i) {
            const auto x=input(i,rate);
            check(equal(subject.process(x),x),"disabled or zero-Mix phaser is exactly dry");
        }
        check(phaserWork(subject)==before,"inactive phaser performs no wet work");
        s=wet();subject.setSettings(s,120,false,true);
        for(unsigned i=0;i<128;++i)
            check(equal(subject.process({}),{}),"reactivation cannot revive dormant phaser state");
        for(unsigned i=0;i<1024;++i)subject.process(input(i,rate));
        subject.reset();
        for(unsigned i=0;i<128;++i)
            check(equal(subject.process({}),{}),"explicit reset clears phaser state");
    }
    Effects subject,reference;subject.prepare(48000);reference.prepare(48000);
    const auto s=wet();subject.setSettings(s,120,true,true);reference.setSettings(s,120,true,true);
    for(unsigned i=0;i<4096;++i) {
        if(i%256==0){subject.setTILegacyModules((i/256)%2?4u:32u);subject.setSettings(s,120,false,true);}
        check(equal(subject.process(input(i,48000)),reference.process(input(i,48000))),
              "adding or removing an assignment preserves running imported static phaser history");
    }
    subject.setTILegacyModules(0);
    subject.setSettings(s,120,false,true);
    subject.setSettings(s,120,false,false);
    const auto before=phaserWork(subject);
    for(unsigned i=0;i<128;++i) {
        const auto x=input(i,48000);
        check(equal(subject.process(x),x),"native profile retains its unassigned phaser bypass");
    }
    check(phaserWork(subject)==before,"leaving imported profile stops static phaser work");
    subject.setSettings(s,120,false,true);
    for(unsigned i=0;i<128;++i)
        check(equal(subject.process({}),{}),"imported-native-imported transition retires dormant phaser state");
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<256;++i) {
        auto next=s;next.phaserMix=i%3?.4:0;next.phaserEnabled=i%5!=0;
        subject.setTILegacyModules(i%2?4u:0u);
        subject.setSettings(next,120,false,true);subject.process(input(i,48000));
    }
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"static phaser updates and admission transitions allocate nothing");
}

void routeMasks() {
    Effects fx,plain;fx.prepare(48000);plain.prepare(48000);
    for(unsigned mask:{32u,1u,4u,18u,0u}) {
        auto s=wet();fx.setTILegacyModules(mask);fx.setSettings(s,120,true,true);
        plain.setTILegacyModules(mask);plain.setSettings(s,120,true,true);
        std::array<double,128> offsets{};offsets[102]=.125;
        fx.setTIMatrixModulation(offsets);
        fx.reset();plain.reset();fx.setTIMatrixModulation(offsets);
        double difference=0;
        for(unsigned i=0;i<512;++i) {
            const auto a=fx.process(input(i,48000)),b=plain.process(input(i,48000));
            difference+=std::abs(a.left-b.left)+std::abs(a.right-b.right);
        }
        check((difference>0)==bool(mask&4u),"static admission does not broaden phaser modulation support");
        check(Effects::supportsTIMatrixDestination(117,false,mask)==bool(mask&1u),"EQ mask retained");
        check(Effects::supportsTIMatrixDestination(78,false,mask)==bool(mask&2u),"filterbank mask retained");
        check(Effects::supportsTIMatrixDestination(65,false,mask)==bool(mask&8u),"chorus mask retained");
        check(Effects::supportsTIMatrixDestination(70,false,mask)==bool(mask&16u),"delay mask retained");
        check(Effects::supportsTIMatrixDestination(110,false,mask)==bool(mask&32u),"reverb mask retained");
        offsets={};fx.setTIMatrixModulation(offsets);
        fx.reset();plain.reset();
        for(unsigned i=0;i<512;++i)
            check(equal(fx.process(input(i,48000)),plain.process(input(i,48000))),
                  "retired phaser modulation returns to authored Mix");
    }
}

void rebindExistingOwners() {
    for(double rate:{44100.,48000.,96000.})for(unsigned endProfile=0;endProfile<3;++endProfile) {
        Effects subject,reference;subject.prepare(rate);reference.prepare(rate);
        const auto s=wet();
        subject.setTILegacyModules(4);reference.setTILegacyModules(4);
        subject.setSettings(s,120,true,true);reference.setSettings(s,120,true,true);
        for(unsigned i=0;i<4096;++i) {
            const auto x=input(i,rate);
            check(equal(subject.process(x),reference.process(x)),"assigned warmup exact");
        }
        subject.setTILegacyModules(0);subject.setSettings(s,120,false,false);
        reference.setSettings(s,120,false,false);
        for(unsigned i=0;i<32;++i)
            check(equal(subject.process({}),{}),"unassigned native gap stays dry");
        subject.setTILegacyModules(endProfile==2?0u:4u);
        subject.setSettings(s,120,false,endProfile!=0);
        reference.setSettings(s,120,false,endProfile!=0);
        for(unsigned i=0;i<2048;++i)
            check(equal(subject.process({}),reference.process({})),
                  "rebinding mask before profile preserves pre-existing assigned history");
    }
    for(double rate:{44100.,48000.,96000.}) {
        Effects subject,reference;subject.prepare(rate);reference.prepare(rate);
        const auto s=wet();subject.setTILegacyModules(0);reference.setTILegacyModules(4);
        subject.setSettings(s,120,true,true);reference.setSettings(s,120,true,true);
        for(unsigned i=0;i<4096;++i)
            check(equal(subject.process(input(i,rate)),reference.process(input(i,rate))),
                  "static and assigned owners run same wet consumer");
        subject.setTILegacyModules(4);subject.setSettings(s,120,false,false);
        reference.setSettings(s,120,false,false);
        for(unsigned i=0;i<2048;++i)
            check(equal(subject.process({}),reference.process({})),
                  "static-to-assigned owner transfer preserves history");
    }
}
}
int main(int argc,char** argv) {
    if(argc==4&&std::string(argv[1])=="--compat") {
        compatibility(unsigned(std::stoul(argv[2])),std::stod(argv[3]));return 0;
    }
    staticResponse();lifecycle();routeMasks();rebindExistingOwners();
    std::cout<<"PASS: static imported phaser admission, callback, masks, zero/disabled work, reset/tail lifecycle, rates and allocation\n";
}

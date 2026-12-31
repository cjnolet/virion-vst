#include "virion/extended_effects.hpp"
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <cstring>

// This resource-free test isolates NATIVE admission, not original outer gain.
// A fresh reset zeroes every ring and scalar history. delay() reads before
// writing; the first returned sample is therefore purely its dry coefficient,
// independent of tap times, modulation, feedback, bandwidth or synthetic curve.
// Expected dry values are algebraic integer receiver113/P238 knots from the
// separately original-qualified common mix body, not calls to Send helpers.
static double classicKnot(unsigned raw) {
    if(raw<=95)return 8388607./8388608.;
    if(raw==127)return -262140./8388608.;
    return (127.-raw)/32.;
}
static double tapeKnot(unsigned raw) {
    if(raw<=96)return 8388607./8388608.;
    if(raw==127)return 3./8388608.;
    // Integer plateau/final-quarter law of the separately owned Tape setter.
    const std::int64_t numerator=std::int64_t(8388607)*(128-raw)*65536;
    return double(numerator/2097152)/8388608.;
}
static double interpolated(double coordinate,bool tape) {
    const auto a=unsigned(coordinate),b=std::min(a+1,127u);
    const auto first=tape?tapeKnot(a):classicKnot(a);
    const auto second=tape?tapeKnot(b):classicKnot(b);
    return first+(coordinate-a)*(second-first);
}
int main(int argc,char**argv) {
    using namespace virion;
    const bool baseline=argc>1&&std::string(argv[1])=="--baseline";
    const bool quick=argc>1&&std::string(argv[1])=="--quick";
    ExtendedEffects fx;fx.prepare(48000);
    std::array<std::int32_t,33> curve{};
    // Authored synthetic, deliberately non-linear; no firmware resources.
    for(unsigned i=0;i<33;++i)curve[i]=std::int32_t((std::int64_t(i)*i*8388607)/(32*32));
    const auto optional=[](Stereo x)->std::optional<Stereo>{return x;};
    const auto identity=[](Stereo x){return x;};
    std::uint64_t cases=0,mismatches=0,expectedBaselineMismatches=0;
    std::uint64_t nullHash=1469598103934665603ULL;
    const auto hashWord=[&](double value){std::uint64_t bits;std::memcpy(&bits,&value,8);for(unsigned i=0;i<8;++i){nullHash^=(bits>>(8*i))&255;nullHash*=1099511628211ULL;}};
    for(unsigned type=0;type<4;++type)for(unsigned requestedMode=0;requestedMode<26;++requestedMode) {
        // Exhaust Classic modes plus explicit23+ sanitize witnesses. Tape
        // representatives include Off, Simple, implicatedMultiTap and endpoint.
        if(type&&requestedMode!=0&&requestedMode!=1&&requestedMode!=15&&requestedMode!=22&&requestedMode!=25)continue;
        for(unsigned flags=0;flags<8;++flags)for(unsigned depth=0;depth<130;++depth) {
            if(quick&&depth!=0&&depth!=32&&depth!=96&&depth!=106&&depth!=127&&depth!=129)continue;
            const bool expanded=(flags&1)!=0,imported=(flags&2)!=0,importedSend=(flags&4)!=0;
            const double coordinate=depth<128?double(depth):(depth==128?95.5:106.5);
            const double mix=coordinate/127.;
            fx.setTI2SendCurve(&curve,expanded);
            EffectsSettings s;
            s.characterEnabled=s.filterBankEnabled=s.chorusEnabled=s.phaserEnabled=false;
            s.eqEnabled=s.distortionEnabled=s.reverbEnabled=s.atomizerEnabled=false;
            s.delayEnabled=true;s.delayType=std::uint8_t(type);s.delayMode=std::uint8_t(requestedMode);
            s.delayMix=mix;s.delaySeconds=.37;s.delayFeedback=.4;s.delayModDepthMs=0;
            fx.setSettings(s,120);fx.reset();
            const unsigned mode=std::min(requestedMode,22u);
            if(fx.settings().delayMode!=mode)return 2;
            const Stereo input{.125,-.0625};
            const auto out=fx.process(input,optional,identity,optional,imported,importedSend);
            double dry=1.;
            if((mode||type)&&mix>0) {
                if(type==0&&(expanded||importedSend))dry=interpolated(coordinate,false);
                else if(type==1&&imported)dry=interpolated(coordinate,true);
                else dry=1.-mix;
            }
            const bool mismatch=std::abs(out.left-input.left*dry)>1e-13||std::abs(out.right-input.right*dry)>1e-13;
            const bool knownOldDefect=type==0&&mode>=6&&!expanded&&importedSend&&mix>0;
            ++cases;mismatches+=mismatch;expectedBaselineMismatches+=knownOldDefect;
            if(!knownOldDefect){hashWord(out.left);hashWord(out.right);}
            if(mismatch&&(!baseline||!knownOldDefect)) {
                std::cerr<<"unexpected type="<<type<<" requestedMode="<<requestedMode<<" flags="<<flags<<" depth="<<coordinate<<" observed="<<out.left/input.left<<" expected="<<dry<<'\n';return 1;
            }
            if(baseline&&knownOldDefect&&!mismatch)return 3;
        }
    }
    if(baseline&&mismatches!=expectedBaselineMismatches)return 4;
    std::cout<<"PASS native fresh-zero-ring firstsample cases="<<cases<<" mismatches="<<mismatches<<" expectedBaselineMismatches="<<expectedBaselineMismatches<<" nullOutputFNV1a64="<<nullHash<<" originalExecutions=0 fullPatchAudio=0\n";
}

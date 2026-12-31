#include "virion/effects.hpp"
#include "virion/ti2_output_highpass.hpp"
#include "ti2_distortion_common_fixture.hpp"
#include <iostream>
int main() {
 using namespace virion;
 const ti2::OutputHighpassCoefficients co{2000000,-2000000,3900000};
 unsigned checked=0;
 for(unsigned selector:{7u,16u})for(bool activeEQ:{false,true})for(unsigned rawDrive:{0u,66u,127u})for(double mix:{.25,1.}) {
  Effects actual;actual.prepare(48000.);
  const auto tables=distortion_native_fixture::commonTables();
  if(!actual.setTI2CommonDistortionTables(&tables))return 1;
  ti2::distortion_classic_word::CommonRuntime native;native.prepare(48000.);if(!native.setTables(&tables))return 1;
  ti2::LegacyDistortion shaper;shaper.prepare(48000.);
  ExtendedEffects eq;eq.prepare(48000.);eq.setTIEqualizerProfile(true);
  EffectsSettings s;s.expanded=false;s.chorusMix=s.delayMix=s.reverbMix=0.;
  s.distortionType=selector;s.distortionMix=mix;s.drive=1.+19.*rawDrive/127.;
  s.eqEnabled=true;s.eqLowGainDb=activeEQ?4.:0.;s.eqMidGainDb=activeEQ?12.:0.;s.eqHighGainDb=activeEQ?-3.:0.;
  s.eqMidFrequencyHz=1000.;s.eqMidQ=.5;
  auto configure=[&] {
   actual.setSettings(s,120.,true,true);native.setBase(s,false);
   shaper.configure(selector,s.distortionHighCutHz,true,s.distortionTone,s.distortionTreble);
   auto mapped=s;const auto m=ti2::midEqualizerControls(s.eqMidFrequencyHz,s.eqMidQ,s.eqMidGainDb,48000.);
   mapped.eqMidFrequencyHz=m.frequencyHz;mapped.eqMidQ=m.q;eq.setSettings(mapped,120.);
  };
  configure();
  std::array<ti2::OutputHighpass,2> actualHP{},expectedHP{};
  auto highpass=[&](Stereo v,std::array<ti2::OutputHighpass,2>& state) {
   auto one=[&](double x,unsigned ch){auto w=std::int32_t(std::clamp(std::llround(x*8388608.),-8388608LL,8388607LL));return state[ch].sample(co,w)/8388608.;};
   return Stereo{one(v.left,0),one(v.right,1)};
  };
  auto distort=[&](Stereo v){if(selector==16)return *native.process(v);auto wet=shaper.process({v.left,v.right},s.drive);if(mix==1.)return Stereo{wet[0],wet[1]};const auto weight=ti2::LegacyDistortion::mixWeight(mix);return Stereo{v.left+(wet[0]-v.left)*weight,v.right+(wet[1]-v.right)*weight};};
  for(unsigned i=0;i<4096;++i) {
   if(activeEQ && i==2048){s.eqMidFrequencyHz=280.;configure();}
   const Stereo input{.13*std::sin(2*pi*173*i/48000.)+.02,.09*std::sin(2*pi*1327*i/48000.)};
   // Original-confirmed active EQ order; established flat-EQ path is a null
   // compatibility control, including Drive0 and partial wet blend.
   const auto expected=activeEQ||selector==16?highpass(eq.processTIEqualizer(distort(input)),expectedHP):distort(highpass(input,expectedHP));
   const auto got=actual.process(input,[&](Stereo v){return highpass(v,actualHP);});
   if(got.left!=expected.left || got.right!=expected.right){std::cerr<<"Distortion/EQ/high-pass mismatch "<<selector<<' '<<activeEQ<<' '<<rawDrive<<' '<<mix<<' '<<i<<'\n';return 1;}
   ++checked;
  }
 }
 std::cout<<checked<<" stereo frames: Rectifier retains its qualified order; native Triangle Fold always feeds EQ then HP, including flat EQ/zero Drive/partial Mix\n";
}

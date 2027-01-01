#include "virion/effects.hpp"
#include "virion/ti2_output_highpass.hpp"
#include <cstdlib>
#include <iostream>
int main() {
 using namespace virion;
 // Synthetic stable high-pass coefficients exercise history and saturation;
 // no private firmware words are embedded in this regression.
 const ti2::OutputHighpassCoefficients co{2000000,-2000000,3900000};
 unsigned checked=0;
 for(double rate:{44100.,48000.})for(bool imported:{false,true}) {
  Effects actual;actual.prepare(rate);
  ExtendedEffects eq;eq.prepare(rate);eq.setTIEqualizerProfile(imported);
  std::array<ti2::OutputHighpass,2> actualHP{},expectedHP{};
  EffectsSettings s;s.expanded=false;s.distortionMix=s.chorusMix=s.delayMix=s.reverbMix=0;
  s.distortionEnabled=false; // Isolated EQ/HP order; exclude native Light's real dry gain.
  s.eqEnabled=true;s.eqLowGainDb=3.;s.eqHighGainDb=-4.;s.eqMidGainDb=12.;
  s.eqMidFrequencyHz=900.;s.eqMidQ=1.5;
  auto configure=[&] {
   actual.setSettings(s,120.,true,imported);
   auto mapped=s;
   if(imported){const auto m=ti2::midEqualizerControls(s.eqMidFrequencyHz,s.eqMidQ,s.eqMidGainDb,rate);mapped.eqMidFrequencyHz=m.frequencyHz;mapped.eqMidQ=m.q;}
   eq.setSettings(mapped,120.);
  };
  configure();
  auto filter=[&](Stereo v,std::array<ti2::OutputHighpass,2>& history) {
   auto one=[&](double x,unsigned ch) {
    auto word=std::int32_t(std::clamp(std::llround(x*8388608.),-8388608LL,8388607LL));
    return history[ch].sample(co,word)/8388608.;
   };
   return Stereo{one(v.left,0),one(v.right,1)};
  };
  for(unsigned i=0;i<4096;++i) {
   // Move coefficients without resetting either filter's histories.
   if(i==1024){s.eqMidFrequencyHz=2200.;s.eqMidGainDb=-8.;configure();}
   if(i==2048){s.eqMidGainDb=16.;s.eqLowGainDb=-5.;configure();}
   const Stereo input{.12*std::sin(2*pi*213*i/rate),i==200?.3:.07*std::sin(2*pi*1571*i/rate)};
   const auto expected=imported?filter(eq.processTIEqualizer(input),expectedHP):eq.processTIEqualizer(filter(input,expectedHP));
   const auto result=actual.process(input,[&](Stereo v){return filter(v,actualHP);});
   if(result.left!=expected.left || result.right!=expected.right){std::cerr<<"EQ/high-pass order mismatch "<<rate<<' '<<imported<<' '<<i<<'\n';return 1;}
   ++checked;
  }
 }
 std::cout<<checked<<" stereo frames: imported EQ before high-pass, native order preserved; moving controls/history pass\n";
}

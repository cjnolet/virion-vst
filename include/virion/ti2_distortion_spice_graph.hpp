#pragma once
#include "ti2_distortion_spice_word.hpp"
namespace virion::ti2::distortion_spice_word {
using Audio=std::array<std::array<Word,64>,2>;
struct Visit {
 Sources source{};
 Word mix=0,highcut=0,reload=0;
};
class Inner final {
public:
 bool construct(unsigned s)noexcept {if(!selector(s))return false;*this=Inner{};selector_=s;return true;}
 bool process(const Resources& r,const Coefficients& p,Audio& audio)noexcept {
  if(!selector(selector_)||!r.valid())return false;
  for(auto row:audio)for(auto w:row)if(!character::sampleWord(w))return false;
  for(auto f:p.first)for(auto w:{f.b0,f.b1,f.feedback})if(!character::sampleWord(w))return false;
  for(auto w:{p.band.b0,p.band.b1,p.band.b2,p.band.f1,p.band.f2,p.nonlinear.drive,p.nonlinear.gain})if(!character::sampleWord(w))return false;
  auto next=*this;auto words=audio;
  const auto first=[&](unsigned stage,bool scaled=false){for(unsigned ch=0;ch<2;++ch)for(auto& w:words[ch]){
   if(scaled){auto& h=next.history_[stage][ch];character::BiquadState projected{};projected.input1=h.previousInput;projected.output1=h.previousOutput;
    const auto f=p.first[stage];w=rt::fixedSecondOrder24Q22ShiftedFeedforward<5,rt::FixedFilterRounding::nearestEven>(w,{f.b0,f.b1,0,f.feedback,0},projected);h={projected.input1,projected.output1};
   }else w=character::firstOrder(w,p.first[stage],next.history_[stage][ch]);
  }};
  const auto shape=[&](){for(auto& ch:words)for(auto& w:ch){const auto v=nonlinear(r,selector_,p.nonlinear,w);if(!v)return false;w=*v;}return true;};
  // P59587: filtered feedback is rounded and limited independently. The
  // still-wide rounded result receives the destination buffer before limiting.
  const auto addFirst=[&](unsigned stage,const Audio& input){for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<64;++i){
   auto& h=next.history_[stage][ch];const auto f=p.first[stage];
   const auto sum=rt::dot5I32x2<rt::IntegerDotBackend::portable>({f.b0,f.b1,0,f.feedback,0},{{{input[ch][i],0},{h.previousInput,0},{0,0},{h.previousOutput,0},{0,0}}});
   const auto filtered=rt::roundShiftEvenClampI64x2<22,32,rt::IntegerTransferBackend::portable>(sum)[0];
   h={input[ch][i],c::transfer(std::int64_t(filtered)*c::unit)};
   words[ch][i]=c::transfer((std::int64_t(filtered)+words[ch][i])*c::unit);
  }};
  if(selector_==20){first(0,true);first(1);if(!shape())return false;first(2);first(3);}
  else if(selector_==21){first(0,true);first(1);first(2);if(!shape())return false;}
  else if(selector_==22){first(0,true);if(!shape())return false;const auto input=words;first(1);addFirst(2,input);first(3,true);}
  else if(selector_==23){first(0);first(1);if(!shape())return false;const auto input=words;first(2);addFirst(3,input);first(4,true);}
  else if(selector_==24){first(0,true);for(unsigned ch=0;ch<2;++ch)for(auto& w:words[ch])w=character::biquad(w,p.band,next.band_[ch]);if(!shape())return false;first(1);}
  else {if(!shape())return false;first(0);}
  *this=next;audio=words;return true;
 }
 unsigned selected()const noexcept{return selector_;}
 const auto& history()const noexcept{return history_;}const auto& bandHistory()const noexcept{return band_;}
private:
 unsigned selector_=0;
 std::array<std::array<character::FirstOrderState,2>,6> history_{};
 std::array<character::BiquadState,2> band_{};
};
//56C09's dry split precedes the nested selected graph. Only its highcut uses
// cooldown; the six nested programs always visit their own original nodes.
// All histories here are graph-private. None aliases retained legacy PART.
class Graph final {
public:
 bool construct(unsigned s)noexcept {if(!selector(s))return false;*this=Graph{};return inner_.construct(s);}
 bool processOriginal(const Resources& r,const c::ControlResources& controls,const Visit& visit,Audio& audio)noexcept {
  const auto p=produce(r,controls,inner_.selected(),visit.source);
  const auto highcut=c::highcutCoefficients(controls,visit.highcut,visit.source.unity,visit.source.rate);
  if(!p||!highcut)return false;return process(r,visit,*p,*highcut,audio);
 }
 bool process(const Resources& r,const Visit& visit,const Coefficients& p,const character::BiquadCoefficients& hc,Audio& audio)noexcept {
  if(!selector(inner_.selected()))return false;
  for(auto w:{visit.mix,visit.highcut,visit.reload,visit.source.unity})if(!character::sampleWord(w))return false;
  for(auto w:{hc.b0,hc.b1,hc.b2,hc.f1,hc.f2})if(!character::sampleWord(w))return false;
  auto next=*this;auto words=audio;Audio dry{};const bool mix=visit.mix<0x7ffff0;Word wet=0;
  if(mix){const auto dryGain=c::transfer(2*std::int64_t(visit.source.unity)*(8388608-std::int64_t(visit.mix)));wet=c::transfer(2*std::int64_t(visit.source.unity)*visit.mix);
   for(unsigned ch=0;ch<2;++ch){character::GainVector g;if(!g.begin(dryGain,next.dry_[ch],64,6,false))return false;for(unsigned i=0;i<64;++i){const auto v=g.step(words[ch][i]);if(!v)return false;dry[ch][i]=*v;}}
  }
  if(!next.inner_.process(r,p,words))return false;
  next.countdown_=visit.highcut?visit.reload:std::max<Word>(0,next.countdown_-64);
  if(std::int64_t(visit.highcut)+next.countdown_!=0)for(unsigned ch=0;ch<2;++ch)for(auto& w:words[ch])w=character::biquad(w,hc,next.highcut_[ch]);
  if(mix)for(unsigned ch=0;ch<2;++ch){character::GainVector g;if(!g.begin(wet,next.wet_[ch],64,6,true))return false;for(unsigned i=0;i<64;++i){const auto v=g.stepAdd(words[ch][i],dry[ch][i]);if(!v)return false;words[ch][i]=*v;}}
  *this=next;audio=words;return true;
 }
 const auto& inner()const noexcept{return inner_;}const auto& dryHistory()const noexcept{return dry_;}const auto& wetHistory()const noexcept{return wet_;}
 const auto& highcutHistory()const noexcept{return highcut_;}Word highcutCountdown()const noexcept{return countdown_;}
private:
 Inner inner_{};Word countdown_=0;
 std::array<character::GainHistory,2> dry_{},wet_{};
 std::array<character::BiquadState,2> highcut_{};
};
} // namespace virion::ti2::distortion_spice_word

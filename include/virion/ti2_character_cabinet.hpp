#pragma once
#include "ti2_filterbank_vowel.hpp"
namespace virion::ti2::character::cabinet {
using Word=std::int32_t;
namespace v=virion::ti2_filterbank::vowel;
namespace rt=dsp_lab::runtime;
struct Resources {
 virion::ti2_filterbank::BiquadDenominatorTables denominator{};
 Word amountLow=0,amountHigh=0,gain=0,resonance=0,frequency=0,tuneLow=0,tuneHigh=0;
 static constexpr std::size_t byteSize=32+virion::ti2_filterbank::biquadDenominatorResourceBytes+21;
 bool valid()const noexcept {
  for(auto w:{amountLow,amountHigh,gain,resonance,frequency,tuneLow,tuneHigh})if(!v::word(w))return false;
  for(auto w:denominator.resonance)if(!v::word(w))return false;for(auto w:denominator.frequency)if(!v::word(w))return false;for(auto w:denominator.rateWords)if(!v::word(w))return false;return true;
 }
 static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
  if(!data||size!=byteSize)return {};
  constexpr std::array<unsigned,8> h{{0x42434356,1,8,7,0x5df8c,0x59606,0x5976f,2}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=h[i])return {};
  const auto d=virion::ti2_filterbank::parseBiquadDenominatorTables(data+32,virion::ti2_filterbank::biquadDenominatorResourceBytes);if(!d)return {};
  Resources r;r.denominator=*d;const auto* words=data+32+virion::ti2_filterbank::biquadDenominatorResourceBytes;unsigned i=0;
  for(auto p:{&r.amountLow,&r.amountHigh,&r.gain,&r.resonance,&r.frequency,&r.tuneLow,&r.tuneHigh})*p=Word(dsp_lab::read_signed_word(words,21,i++,{3,24,dsp_lab::ByteOrder::little}));
  if(!r.valid())return {};return r;
 }
};
struct ReceiverControls {Word amount=0,tune=0;};
struct Controls {
 Word amount=0,tune=0;std::array<Word,2> shape{};
 std::array<v::Coefficients,2> coefficients{};Word gain=0;
};
inline std::optional<Controls> controls(const Resources& r,Word amount,Word tune,Word rate)noexcept {
 if(!r.valid()||!v::coordinate(amount)||!v::coordinate(tune)||!v::word(rate))return {};
 Controls c;c.amount=v::transfer(rt::interpolateSigned24Accumulator(r.amountLow,r.amountHigh,amount));c.tune=v::transfer(rt::interpolateSigned24Accumulator(r.tuneLow,r.tuneHigh,tune));c.gain=r.gain;
 c.shape={v::transfer(2*std::int64_t(r.gain)*(8388608-std::int64_t(c.amount))),v::transfer(2*std::int64_t(c.amount)*r.gain)};
 for(unsigned i=0;i<2;++i) {
  const auto d=virion::ti2_filterbank::denominator(i?c.tune:r.frequency,r.resonance,c.shape[i],rate,r.denominator);if(!d)return {};
  const auto a=std::int64_t(c.shape[i])*(std::int64_t(0x400000)+d->f2);
  c.coefficients[i]={v::transfer(a),0,v::transfer(-a),d->f1,d->f2};
 }
 return c;
}
// Original P5DF8C: two parallel stereo bandpasses followed by the original
// scaled gain node. Caller supplies original vector clock and construction.
class Graph final {
public:
 bool construct()noexcept {if(active())return false;*this=Graph{};prepared_=true;return true;}
 bool begin(const Controls& c,unsigned frames,unsigned shift)noexcept {
  if(!prepared_||active()||frames<2||frames>128||(frames&1)||shift>8||!v::word(c.gain))return false;
  for(auto row:c.coefficients)for(auto w:{row.b0,row.b1,row.b2,row.f1,row.f2})if(!v::word(w))return false;
  auto h=gainHistory_;std::array<GainVector,2> g{};for(unsigned ch=0;ch<2;++ch)if(!g[ch].begin(c.gain,h[ch],frames,shift,false))return false;
  controls_=c;gainHistory_=h;gain_=g;size_=frames;index_=0;return true;
 }
 std::optional<WordStereo> step(WordStereo input)noexcept {
  if(!active()||!v::word(input[0])||!v::word(input[1]))return {};
  WordStereo output{};for(unsigned ch=0;ch<2;++ch) {
   const auto first=rt::fixedSecondOrder24Q22(input[ch],controls_.coefficients[0],first_[ch]);
   const auto sum=v::addBiquad(input[ch],first,controls_.coefficients[1],second_[ch],index_,size_);
   const auto out=gain_[ch].stepShifted(sum,2);if(!out)return {};output[ch]=*out;
  }++index_;return output;
 }
 bool active()const noexcept{return index_<size_;}bool prepared()const noexcept{return prepared_;}
 const auto& firstHistory()const noexcept{return first_;}const auto& secondHistory()const noexcept{return second_;}const auto& gainHistory()const noexcept{return gainHistory_;}
private:
 bool prepared_=false;unsigned index_=0,size_=0;Controls controls_{};
 std::array<v::History,2> first_{};std::array<v::AddHistory,2> second_{};
 std::array<GainHistory,2> gainHistory_{};std::array<GainVector,2> gain_{};
};
}

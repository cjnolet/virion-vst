#pragma once
#include "ti2_filterbank_vowel.hpp"
namespace virion::ti2::character_widener {
using Word=std::int32_t;
namespace rt=dsp_lab::runtime;
namespace v=ti2_filterbank::vowel;
// Setup-only private lookup resource. parse validates shape, not provenance;
// use the SHA-authenticated firmware extractor to obtain original data.
struct Resources {
 ti2_filterbank::BiquadDenominatorTables denominator{};
 Word resonance=0,tuneBase=0,tuneStep=0;
 std::array<Word,2> gain{};
 static constexpr unsigned byteSize=32+ti2_filterbank::biquadDenominatorResourceBytes+15;
 bool valid()const noexcept {
  for(auto w:{resonance,tuneBase,tuneStep,gain[0],gain[1]})if(!v::word(w))return false;
  for(auto w:denominator.resonance)if(!v::word(w))return false;
  for(auto w:denominator.frequency)if(!v::word(w))return false;
  for(auto w:denominator.rateWords)if(!v::word(w))return false;
  return true;
 }
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};
  constexpr std::array<unsigned,8> h{{0x44575456,1,7,4,5,225,226,0}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=h[i])return {};
  const auto d=ti2_filterbank::parseBiquadDenominatorTables(bytes+32,ti2_filterbank::biquadDenominatorResourceBytes);if(!d)return {};
  Resources r;r.denominator=*d;const auto* data=bytes+32+ti2_filterbank::biquadDenominatorResourceBytes;unsigned i=0;
  const auto get=[&](){return Word(dsp_lab::read_signed_word(data,15,i++,{3,24,dsp_lab::ByteOrder::little}));};
  r.resonance=get();r.tuneBase=get();r.tuneStep=get();for(auto& w:r.gain)w=get();if(!r.valid())return {};return r;
 }
};
struct RawControls {Word amount=0,tune=0;};
struct Controls {
 std::array<Word,4> frequency{};Word negativeAmount=0;
 std::array<v::Coefficients,4> coefficients{};std::array<Word,2> gain{};
};
// Literal P5DF3A graph: four bandpass branches filter the limited stereo SUM.
// No modulation oscillator, delay, native-rate clock or guessed M/S transfer.
inline std::optional<Controls> controls(const Resources& r,RawControls raw,Word rate)noexcept {
 if(!r.valid()||!v::coordinate(raw.amount)||!v::coordinate(raw.tune)||!v::word(rate))return {};
 Controls c;c.negativeAmount=-raw.amount;c.gain=r.gain;
 c.frequency[0]=rt::roundShiftEvenClampI64x2<24,24>({std::int64_t(r.tuneBase)*v::unit+2*std::int64_t(raw.tune)*r.tuneStep,0})[0];
 for(unsigned i=1;i<4;++i)c.frequency[i]=v::transfer((std::int64_t(c.frequency[i-1])+r.tuneStep)*v::unit);
 for(unsigned i=0;i<4;++i) {
  const auto d=ti2_filterbank::denominator(c.frequency[i],r.resonance,i%2?c.negativeAmount:raw.amount,rate,r.denominator);if(!d)return {};
  const auto a=std::int64_t(i%2?c.negativeAmount:raw.amount)*(std::int64_t(0x400000)+d->f2);
  c.coefficients[i]={v::transfer(a),0,v::transfer(-a),d->f1,d->f2};
 }
 return c;
}
// One original graph owner. Explicit construct clears filter histories and
// restores gain sentinels; begin changes coefficients without clearing tails.
// Complete original even vectors2..128, immutable coefficients during a vector.
// Invalid calls consume no state. Value copies preserve independent continuation.
// No allocation, I/O, locks, native clock or buffering latency. Repeated received
// selector/program events construct a successor owner; existing owners continue.
class Graph final {
public:
 bool construct()noexcept {if(active())return false;*this=Graph{};prepared_=true;return true;}
 bool begin(const Controls& c,unsigned frames=64,unsigned shift=6)noexcept {
  if(!prepared_||active()||frames<2||frames>128||(frames&1)||shift>8)return false;
  for(auto row:c.coefficients)for(auto w:{row.b0,row.b1,row.b2,row.f1,row.f2})if(!v::word(w))return false;
  auto h=gainHistory_;std::array<character::GainVector,2> gains;
  for(unsigned ch=0;ch<2;++ch)if(!gains[ch].begin(c.gain[ch],h[ch],frames,shift,false))return false;
  controls_=c;gainHistory_=h;gains_=gains;index_=0;size_=frames;return true;
 }
 std::optional<std::array<Word,2>> step(std::array<Word,2> input)noexcept {
  if(!active()||!v::word(input[0])||!v::word(input[1]))return {};
  const auto sum=v::transfer((std::int64_t(input[0])+input[1])*v::unit);
  auto filtered=rt::fixedSecondOrder24Q22(sum,controls_.coefficients[0],first_);
  for(unsigned i=0;i<3;++i)filtered=v::addBiquad(sum,filtered,controls_.coefficients[i+1],second_[i],index_,size_);
  std::array<Word,2> out{};for(unsigned ch=0;ch<2;++ch){const auto next=gains_[ch].stepAdd(filtered,input[ch]);if(!next)return {};out[ch]=*next;}
  ++index_;return out;
 }
 bool active()const noexcept{return index_<size_;}
 const auto& firstHistory()const noexcept{return first_;}const auto& secondHistory()const noexcept{return second_;}const auto& gainHistory()const noexcept{return gainHistory_;}
private:
 bool prepared_=false;Controls controls_{};v::History first_{};std::array<v::AddHistory,3> second_{};
 std::array<character::GainHistory,2> gainHistory_{};std::array<character::GainVector,2> gains_{};unsigned index_=0,size_=0;
};
}

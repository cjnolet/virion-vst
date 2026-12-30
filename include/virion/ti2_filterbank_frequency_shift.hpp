#pragma once
#include "ti2_filterbank_ring.hpp"
#include "ti2_main_highpass.hpp"
namespace virion::ti2_filterbank::frequency_shift {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
inline bool word(Word v)noexcept{return ring::word(v);}
inline Word transfer(I v)noexcept{return ring::transfer(v);}
struct Resources {
 ring::Resources oscillator{};
 virion::ti2::main_highpass::Resources allpass{};
 std::array<Word,10> cutoff{};
 static constexpr unsigned byteSize=32+ring::Resources::byteSize+virion::ti2::main_highpass::Resources::byteSize+30;
 bool valid()const noexcept {if(!oscillator.valid()||!allpass.valid()||oscillator.rateWords!=allpass.rateWords)return false;for(auto v:cutoff)if(!word(v))return false;return true;}
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};
  constexpr std::array<unsigned,8> header{{0x53465156,1,2,ring::Resources::byteSize,virion::ti2::main_highpass::Resources::byteSize,10,20,0}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  const auto r=ring::Resources::parse(bytes+32,ring::Resources::byteSize);const auto h=virion::ti2::main_highpass::Resources::parse(bytes+32+ring::Resources::byteSize,virion::ti2::main_highpass::Resources::byteSize);if(!r||!h)return {};
  Resources result;result.oscillator=*r;result.allpass=*h;
  const auto* data=bytes+32+ring::Resources::byteSize+virion::ti2::main_highpass::Resources::byteSize;
  for(unsigned i=0;i<10;++i)result.cutoff[i]=Word(dsp_lab::read_signed_word(data,30,i,{3,24,dsp_lab::ByteOrder::little}));
  if(!result.valid())return {};return result;
 }
};
struct Controls {
 Word phaseRate=0,stereoOffset=0,leftOffset=0,rightOffset=0,dry=0,wet=0,rateFactor=0,frequency=0;
 std::array<virion::ti2::character::FirstOrderCoefficients,10> allpass{};
};
// Original P5772E control graph: common signed frequency/phase helpers,
// direct crossfade (without Ring1's extra gain law), ten P594D2 rows.
inline std::optional<Controls> controls(const Resources& r,const StoredControls& raw,Word rate)noexcept {
 if(!r.valid()||raw.type!=2*65536||!word(rate))return {};
 for(auto q:{raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight})if(q<0||q>0x7fffff)return {};
 auto shared=raw;shared.type=65536;const auto common=ring::controls(r.oscillator,shared,rate);if(!common)return {};
 Controls c;c.phaseRate=common->phaseRate;c.stereoOffset=common->phaseOffset;c.rateFactor=common->rateFactor;c.frequency=common->frequency;
 c.leftOffset=transfer((I(r.oscillator.mixLow)-raw.shapeLeft)*unit);c.rightOffset=transfer((I(r.oscillator.mixLow)-raw.shapeRight)*unit);
 for(unsigned ch=0;ch<2;++ch) {
  const auto p=ch?64*I(raw.mix):32*unit-64*I(raw.mix);const auto index=unsigned(p>>24);if(index>=33)return {};
  const auto value=transfer(rt::interpolateSigned24Accumulator(r.oscillator.mix[index],r.oscillator.mix[index+1],Word((std::uint64_t(p)&0xffffffu)>>1)));
  const auto gain=transfer(2*I(value)*r.allpass.loaderUnity1F04);(ch?c.wet:c.dry)=gain;
 }
 for(unsigned i=0;i<10;++i) {
  const auto row=virion::ti2::main_highpass::produce(r.allpass,{r.cutoff[i],r.allpass.loaderUnity1F04,rate});if(!row)return {};
  const auto feedback=row->coefficients.feedback;
  c.allpass[i]={transfer(-2*I(feedback)*r.allpass.loaderUnity1F04),transfer(2*I(r.allpass.loaderUnity1F04)*0x400000),feedback};
 }
 return c;
}
using Context=virion::ti2::fx_oscillator::Context;
struct Layout {std::array<bool,2> outputInPlace{};};
class Graph final {
public:
 bool construct()noexcept {if(active())return false;*this=Graph{};prepared_=true;return true;}
 bool begin(const Resources& r,const StoredControls& raw,Word rate,unsigned frames,unsigned shift,Context& actual,Layout layout)noexcept {
  if(!prepared_||active()||frames<2||frames>128||(frames&1)||shift>8||!word(actual.stamp54146)||!word(actual.randomY4A)||!word(actual.randomY4B))return false;
  const auto c=controls(r,raw,rate);if(!c)return {};
  auto next=*this;auto context=actual;next.controls_=*c;next.layout_=layout;next.size_=frames;next.index_=0;
  next.skip_=raw.mix==0&&previousMix_==0;next.previousMix_=raw.mix;
  if(!next.skip_) {
   if(!virion::ti2::fx_oscillator::phaseVector(next.phase_,c->phaseRate,r.oscillator.zeroDecay,frames,context,next.phaseWords_[0])||
      !virion::ti2::fx_oscillator::offsetVector(c->stereoOffset,next.offset_[0],next.phaseWords_[0],frames,shift,next.phaseWords_[1])||
      !virion::ti2::fx_oscillator::offsetVector(c->leftOffset,next.offset_[1],next.phaseWords_[0],frames,shift,next.phaseWords_[2])||
      !virion::ti2::fx_oscillator::offsetVector(c->rightOffset,next.offset_[2],next.phaseWords_[1],frames,shift,next.phaseWords_[3]))return false;
   for(unsigned ch=0;ch<2;++ch)if(!next.dry_[ch].begin(c->dry,next.dryHistory_[ch],frames,shift,layout.outputInPlace[ch])||!next.wet_[ch].begin(c->wet,next.wetHistory_[ch],frames,shift,false))return false;
  }
  *this=next;actual=context;return true;
 }
 std::optional<std::array<Word,2>> step(const Resources& r,std::array<Word,2> input,std::array<Word,2> existingOutput)noexcept {
  if(!active())return {};for(auto v:input)if(!word(v))return {};for(auto v:existingOutput)if(!word(v))return {};
  std::array<std::array<Word,2>,2> carrier{};
  if(!skip_)for(unsigned ch=0;ch<2;++ch)for(unsigned b=0;b<2;++b) {
   const auto wave=virion::ti2::fx_oscillator::fixedWave(r.oscillator.wave,phaseWords_[ch+2*b][index_]);if(!wave)return {};
   carrier[b][ch]=*wave;
  }
  auto output=existingOutput;
  for(unsigned ch=0;ch<2;++ch) {
   if(skip_){if(layout_.outputInPlace[ch])output[ch]=input[ch];continue;}
   std::array<Word,2> branch{{input[ch],input[ch]}};
   for(unsigned b=0;b<2;++b) {
    for(unsigned section=0;section<5;++section)branch[b]=virion::ti2::character::firstOrder(branch[b],controls_.allpass[b*5+section],history_[b][ch][section]);
    branch[b]=rt::roundShiftEvenClampI64x2<21,24,rt::IntegerTransferBackend::portable>({I(branch[b])*carrier[b][ch],0})[0];
   }
   const auto sum=transfer((I(branch[0])+branch[1])*unit);
   const auto dry=dry_[ch].step(input[ch]);if(!dry)return {};
   const auto wet=wet_[ch].stepAdd(sum,*dry);if(!wet)return {};output[ch]=*wet;
  }
  ++index_;return output;
 }
 bool active()const noexcept{return index_<size_;}bool skipped()const noexcept{return skip_;}
 Word stamp()const noexcept{return phase_.stamp;}Word phase()const noexcept{return phase_.phase;}Word previousMix()const noexcept{return previousMix_;}
 const auto& offsets()const noexcept{return offset_;}const auto& phaseWords()const noexcept{return phaseWords_;}
 const auto& history()const noexcept{return history_;}const auto& dryHistory()const noexcept{return dryHistory_;}const auto& wetHistory()const noexcept{return wetHistory_;}
private:
 bool prepared_=false,skip_=false;unsigned size_=0,index_=0;Word previousMix_=0;
 Controls controls_{};Layout layout_{};virion::ti2::fx_oscillator::Phase phase_{};
 std::array<Word,3> offset_{{-8388608,-8388608,-8388608}};
 std::array<virion::ti2::fx_oscillator::Vector,4> phaseWords_{};
 std::array<std::array<std::array<virion::ti2::character::FirstOrderState,5>,2>,2> history_{};
 std::array<virion::ti2::character::GainHistory,2> dryHistory_{},wetHistory_{};
 std::array<virion::ti2::character::GainVector,2> dry_{},wet_{};
};
}

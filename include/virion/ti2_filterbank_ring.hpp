#pragma once
#include "ti2_filterbank_controls.hpp"
#include "ti2_fx_oscillator.hpp"
#include "ti2_character_graph.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/words.hpp>
namespace virion::ti2_filterbank::ring {
using Word=std::int32_t;
using I=std::int64_t;
namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
inline Word transfer(I v)noexcept{return rt::floorShiftClampI64x2<24,24>({v,0})[0];}
inline Word wrapWord(I v)noexcept{return Word(dsp_lab::sign_extend(std::uint64_t(v)&0xffffffu,24));}
inline I wrap56(I v)noexcept{return dsp_lab::sign_extend(std::uint64_t(v)&0xffffffffffffffULL,56);}
struct Resources {
 std::array<Word,33> frequency{};
 std::array<Word,65> exponential{};
 std::array<Word,34> mix{};
 std::array<Word,1025> wave{};
 Word carrier=0,mixBase=0,mixLow=0,mixHigh=0,zeroDecay=0,limit=0;
 std::array<Word,2> rateWords{};
 static constexpr unsigned wordCount=33+65+34+1025+8,byteSize=32+wordCount*3;
 bool valid()const noexcept {
  for(auto v:{carrier,mixBase,mixLow,mixHigh,zeroDecay,limit,rateWords[0],rateWords[1]})if(!word(v))return false;
  for(auto v:frequency)if(!word(v))return false;for(auto v:exponential)if(!word(v))return false;
  for(auto v:mix)if(!word(v))return false;for(auto v:wave)if(!word(v))return false;
  return zeroDecay>=0&&zeroDecay<=0x100000;
 }
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};
  constexpr std::array<unsigned,8> header{{0x474e5256,1,1,33,65,34,1025,8}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  Resources r;unsigned index=0;
  const auto get=[&](){return Word(dsp_lab::read_signed_word(bytes+32,wordCount*3,index++,{3,24,dsp_lab::ByteOrder::little}));};
  for(auto& v:r.frequency)v=get();for(auto& v:r.exponential)v=get();for(auto& v:r.mix)v=get();for(auto& v:r.wave)v=get();
  r.carrier=get();r.mixBase=get();r.mixLow=get();r.mixHigh=get();r.zeroDecay=get();r.limit=get();for(auto& v:r.rateWords)v=get();
  if(!r.valid())return {};return r;
 }
};
struct Controls {Word phaseRate=0,phaseOffset=0,dry=0,wet=0,rateFactor=0,frequency=0,mixShape=0,mixGain=0;};
inline std::optional<Controls> controls(const Resources& r,const StoredControls& raw,Word rateWord)noexcept {
 if(!r.valid()||raw.type!=65536||!word(rateWord))return {};
 for(auto v:{raw.mix,raw.frequency,raw.resonance})if(v<0||v>0x7fffff)return {};
 Controls c;
 auto b=I(0x2aaaab)*unit+2*I(0x555555)*(I(r.carrier)+rateWord);
 if(b< -8388608*unit||b>8388607*unit+0xffffff)b=I(r.limit)*unit;
 b=rt::detail::floorShiftI64<19>(b);
 const auto at=std::uint64_t(64*(std::uint64_t(b)&0xffffffu));
 const auto index=unsigned(at>>24);const auto fraction=Word((at&0xffffffu)>>1);
 const auto shift=15-rt::detail::floorShiftI64<24>(b);
 if(index>=64||shift<0||shift>31)return {};
 const auto interpolated=rt::interpolateSigned24Accumulator(r.exponential[index],r.exponential[index+1],fraction);
 c.rateFactor=transfer(interpolated/(I{1}<<shift));
 const auto delta=I(raw.frequency)-0x400000;
 const auto normalized=transfer(std::abs(2*delta)*unit);
 const auto coordinate=64*I(normalized);const auto fi=unsigned(coordinate>>24);
 if(fi>=32)return {};
 auto frequency=rt::interpolateSigned24Accumulator(r.frequency[fi],r.frequency[fi+1],Word((std::uint64_t(coordinate)&0xffffffu)>>1));
 if(delta<0)frequency=-frequency;c.frequency=transfer(frequency);
 c.phaseRate=rt::roundShiftEvenClampI64x2<23,24,rt::IntegerTransferBackend::portable>({I(c.frequency)*c.rateFactor,0})[0];
 c.phaseOffset=transfer((I(raw.resonance)-r.mixLow)*unit);
 const auto shape=transfer(rt::detail::floorShiftI64<1>(I(raw.mix)*unit)+I(r.mixBase)*unit-2*I(raw.mix)*r.mixBase);
 c.mixShape=transfer(4*I(shape)*raw.mix);
 c.mixGain=transfer(I(r.mixLow)*unit+2*I(c.mixShape)*(I(r.mixHigh)-r.mixLow));
 std::array<Word,2> result{};
 for(unsigned i=0;i<2;++i) {
  const auto p=i?64*I(raw.mix):32*unit-64*I(raw.mix);
  const auto n=unsigned(p>>24);if(n>=33)return {};
  const auto value=transfer(rt::interpolateSigned24Accumulator(r.mix[n],r.mix[n+1],Word((std::uint64_t(p)&0xffffffu)>>1)));
  result[i]=transfer(2*I(value)*c.mixGain);
 }
 c.dry=result[0];c.wet=result[1];return c;
}
// Actual shared executing-DSP context. Graph visits return its changes instead
// of seeding an independent oscillator or consuming a native random generator.
using Context=virion::ti2::fx_oscillator::Context;
struct Layout {std::array<bool,2> outputInPlace{};};
class Graph final {
public:
 bool construct()noexcept {if(active())return false;*this=Graph{};prepared_=true;return true;}
 bool begin(const Resources& resources,const StoredControls& raw,Word rate,unsigned frames,unsigned shift,
            Context& actual,Layout layout)noexcept {
  if(!prepared_||active()||frames<2||frames>128||(frames&1)||shift>8||!word(actual.stamp54146)||!word(actual.randomY4A)||!word(actual.randomY4B))return false;
  const auto c=controls(resources,raw,rate);if(!c)return false;
  auto g=*this;auto context=actual;g.controls_=*c;g.layout_=layout;g.size_=frames;g.index_=0;
  g.skip_=raw.mix==0&&previousMix_==0;g.previousMix_=raw.mix;
  if(!g.skip_) {
   if(!virion::ti2::fx_oscillator::phaseVector(g.phase_,c->phaseRate,resources.zeroDecay,frames,context,g.phaseWords_[0])||
      !virion::ti2::fx_oscillator::offsetVector(c->phaseOffset,g.offset_,g.phaseWords_[0],frames,shift,g.phaseWords_[1]))return false;
   for(unsigned channel=0;channel<2;++channel)if(!g.dry_[channel].begin(c->dry,g.dryHistory_[channel],frames,shift,false)||!g.wet_[channel].begin(c->wet,g.wetHistory_[channel],frames,shift,false))return false;
  }
  *this=g;actual=context;return true;
 }
 std::optional<std::array<Word,2>> step(const Resources& resources,std::array<Word,2> input,std::array<Word,2> existingOutput)noexcept {
  if(!active())return {};for(auto v:input)if(!word(v))return {};for(auto v:existingOutput)if(!word(v))return {};
  auto output=existingOutput;
  for(unsigned ch=0;ch<2;++ch) {
   if(skip_) {if(layout_.outputInPlace[ch])output[ch]=input[ch];continue;}
   const auto carrier=virion::ti2::fx_oscillator::fixedWave(resources.wave,phaseWords_[ch][index_]);if(!carrier)return {};
   const auto product=rt::roundShiftEvenClampI64x2<20,24,rt::IntegerTransferBackend::portable>({I(input[ch])*(*carrier),0})[0];
   const auto dry=dry_[ch].stepShifted(input[ch],1);if(!dry)return {};
   const auto wet=wet_[ch].stepAdd(product,*dry);if(!wet)return {};output[ch]=*wet;
  }
  ++index_;return output;
 }
 bool active()const noexcept{return index_<size_;}bool skipped()const noexcept{return skip_;}
 Word stamp()const noexcept{return phase_.stamp;}Word phase()const noexcept{return phase_.phase;}Word offset()const noexcept{return offset_;}Word previousMix()const noexcept{return previousMix_;}
 const auto& phaseWords()const noexcept{return phaseWords_;}
 const auto& dryHistory()const noexcept{return dryHistory_;}const auto& wetHistory()const noexcept{return wetHistory_;}
private:
 bool prepared_=false,skip_=false;unsigned size_=0,index_=0;
 virion::ti2::fx_oscillator::Phase phase_{};Word offset_=-8388608,previousMix_=0;
 Controls controls_{};Layout layout_{};std::array<std::array<Word,128>,2> phaseWords_{};
 std::array<virion::ti2::character::GainHistory,2> dryHistory_{},wetHistory_{};
 std::array<virion::ti2::character::GainVector,2> dry_{},wet_{};
};
}

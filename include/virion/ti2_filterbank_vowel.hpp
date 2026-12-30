#pragma once
#include "ti2_filterbank_controls.hpp"
#include "ti2_biquad_denominator_resources.hpp"
#include "ti2_character_graph.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/words.hpp>
namespace virion::ti2_filterbank {
namespace vowel {
using Word=std::int32_t;
namespace rt=dsp_lab::runtime;
using Coefficients=rt::FixedSecondOrder24Q22Coefficients;
using History=rt::FixedSecondOrder24Q22State;
inline constexpr std::int64_t unit=std::int64_t{1}<<24;
inline bool word(Word w)noexcept{return w>=-8388608&&w<=8388607;}
inline Word transfer(std::int64_t a)noexcept{return rt::floorShiftClampI64x2<24,24>({a,0})[0];}
inline std::int64_t wrap(std::int64_t a)noexcept{return dsp_lab::sign_extend(std::uint64_t(a)&0xffffffffffffffULL,56);}
struct Resources {
 BiquadDenominatorTables denominator{};
 std::array<std::array<Word,13>,2> formant{};
 std::array<Word,65> attenuation{};
 std::array<Word,34> mix{};
 Word resonanceScale=0,resonanceBase=0,slopeGain=0,slopeScale=0,weightScale=0,shapeGain=0,mixGain=0;
 static constexpr unsigned controlWords=132,byteSize=32+biquadDenominatorResourceBytes+controlWords*3;
 bool valid()const noexcept {
  for(auto w:{resonanceScale,resonanceBase,slopeGain,slopeScale,weightScale,shapeGain,mixGain})if(!word(w))return false;
  for(auto row:formant)for(auto w:row)if(!word(w))return false;
  for(auto w:attenuation)if(!word(w))return false;for(auto w:mix)if(!word(w))return false;
  for(auto w:denominator.resonance)if(!word(w))return false;for(auto w:denominator.frequency)if(!word(w))return false;
  for(auto w:denominator.rateWords)if(!word(w))return false;
  return weightScale>=0&&weightScale<=0x200000;
 }
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};
  constexpr std::array<unsigned,8> h{{0x4c565456,1,3,2,13,65,34,controlWords}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=h[i])return {};
  const auto d=parseBiquadDenominatorTables(bytes+32,biquadDenominatorResourceBytes);if(!d)return {};
  Resources r;r.denominator=*d;std::size_t i=0;const auto* data=bytes+32+biquadDenominatorResourceBytes;
  const auto get=[&](){return Word(dsp_lab::read_signed_word(data,controlWords*3,i++,{3,24,dsp_lab::ByteOrder::little}));};
  for(auto& row:r.formant)for(auto& w:row)w=get();for(auto& w:r.attenuation)w=get();for(auto& w:r.mix)w=get();
  r.resonanceScale=get();r.resonanceBase=get();r.slopeGain=get();r.slopeScale=get();r.weightScale=get();r.shapeGain=get();r.mixGain=get();
  if(!r.valid())return {};return r;
 }
};
struct Controls {
 std::array<Word,4> frequency{};Word resonance=0,shape=0,dry=0,wet=0;
 std::array<Coefficients,4> coefficients{};
};
inline bool coordinate(Word w)noexcept{return w>=0&&w<=0x7fffff;}
// P57867's original scalar helpers, then four P595BD/P5960E rows.
inline std::optional<Controls> controls(const Resources& r,const StoredControls& raw,Word rate)noexcept {
 if(!r.valid()||raw.type!=3*65536||!coordinate(raw.mix)||!coordinate(raw.frequency)||
    !coordinate(raw.resonance)||!coordinate(raw.slope)||!word(rate))return {};
 Controls out;
 std::array<Word,2> f{};
 const auto phase=24*std::int64_t(raw.frequency);const auto at=unsigned(phase/unit);const auto fraction=Word((std::uint64_t(phase)&0xffffff)>>1);
 if(at>=12)return {};
 for(unsigned n=0;n<2;++n)f[n]=transfer(rt::interpolateSigned24Accumulator(r.formant[n][at],r.formant[n][at+1],fraction));
 const auto spread=transfer(std::int64_t(r.resonanceBase)*unit-2*std::int64_t(8388608)*r.resonanceScale+4*std::int64_t(raw.resonance)*r.resonanceScale);
 out.frequency={transfer((std::int64_t(f[0])+spread)*unit),transfer((std::int64_t(f[0])-spread)*unit),
                transfer((std::int64_t(f[1])-spread)*unit),transfer((std::int64_t(f[1])+spread)*unit)};
 const auto temporary=transfer(-393216*unit+2*std::int64_t(raw.slope)*r.slopeScale);
 out.resonance=transfer(0x400000*unit+2*std::int64_t(temporary)*r.slopeGain);
 auto coordinate=(std::int64_t(out.resonance)-0x400000)*unit+2*std::int64_t(r.weightScale)*(0x400000-out.resonance);
 coordinate=rt::detail::floorShiftI64<16>(coordinate);coordinate=std::max<std::int64_t>(0,coordinate);
 const auto index=32+rt::detail::floorShiftI64<24>(coordinate);
 if(index<0||index>=64)return {};
 const auto weight=transfer(rt::interpolateSigned24Accumulator(r.attenuation[unsigned(index)],r.attenuation[unsigned(index)+1],Word((std::uint64_t(coordinate)&0xffffff)>>1)));
 out.shape=transfer(2*std::int64_t(r.shapeGain)*(std::int64_t(weight)+0x4000));
 const std::array<std::int64_t,2> mixPhase{{32*unit-64*std::int64_t(raw.mix),64*std::int64_t(raw.mix)}};
 std::array<Word,2> gains{};
 for(unsigned n=0;n<2;++n) {
  const auto i=unsigned(mixPhase[n]/unit);if(i>=33)return {};
  const auto value=transfer(rt::interpolateSigned24Accumulator(r.mix[i],r.mix[i+1],Word((std::uint64_t(mixPhase[n])&0xffffff)>>1)));
  gains[n]=transfer(2*std::int64_t(value)*r.mixGain);
 }
 out.dry=gains[0];out.wet=gains[1];
 for(unsigned n=0;n<4;++n) {
  const auto d=denominator(out.frequency[n],out.resonance,out.shape,rate,r.denominator);if(!d)return {};
  const auto accumulator=rt::detail::floorShiftI64<1>(wrap(1024*std::int64_t(out.shape)*(std::int64_t(0x400000)+d->f2)));
  out.coefficients[n]={transfer(accumulator),0,transfer(-accumulator),d->f1,d->f2};
 }
 return out;
}
struct AddHistory {History history{};Word b1=0,b2=0;};
// P5976F retains the preceding vector's b1/b2 on its first two samples.
// The rounded, still-wide filtered result is added before output saturation;
// feedback history receives only the limited filtered result, never that sum.
inline Word addBiquad(Word input,Word addend,const Coefficients& c,AddHistory& s,unsigned index,unsigned size)noexcept {
 const auto b1=index==0?s.b1:c.b1,b2=index<2?s.b2:c.b2;
 const auto a=rt::dot5I32x2<rt::IntegerDotBackend::portable>({c.b0,b1,b2,c.f1,c.f2},{{{input,0},{s.history.input1,0},{s.history.input2,0},{s.history.output1,0},{s.history.output2,0}}});
 const auto filtered=rt::roundShiftEvenClampI64x2<22,32,rt::IntegerTransferBackend::portable>(a)[0];
 s.history={input,s.history.input1,transfer(std::int64_t(filtered)*unit),s.history.output1};
 if(index+1==size){s.b1=c.b1;s.b2=c.b2;}
 return transfer((std::int64_t(filtered)+addend)*unit);
}
struct Layout {std::array<bool,2> dryInPlace{};};
class Graph final {
public:
 bool construct()noexcept {if(active())return false;*this=Graph{};prepared_=true;return true;}
 bool begin(const Controls& c,unsigned frames,unsigned shift,Layout layout)noexcept {
  if(!prepared_||active()||frames<2||frames>128||(frames&1)||shift>8)return false;
  for(auto w:{c.dry,c.wet})if(!word(w))return false;
  for(auto row:c.coefficients)for(auto w:{row.b0,row.b1,row.b2,row.f1,row.f2})if(!word(w))return false;
  auto dry=dryHistory_,wet=wetHistory_;std::array<virion::ti2::character::GainVector,2> d{},w{};
  for(unsigned ch=0;ch<2;++ch)if(!d[ch].begin(c.dry,dry[ch],frames,shift,layout.dryInPlace[ch])||!w[ch].begin(c.wet,wet[ch],frames,shift,false))return false;
  controls_=c;dryHistory_=dry;wetHistory_=wet;dry_=d;wet_=w;index_=0;size_=frames;return true;
 }
 std::optional<std::array<Word,2>> step(std::array<Word,2> input)noexcept {
  if(!active()||!word(input[0])||!word(input[1]))return {};
  std::array<Word,2> output{};
  for(unsigned ch=0;ch<2;++ch) {
   const auto first=rt::fixedSecondOrder24Q22(input[ch],controls_.coefficients[ch],first_[ch]);
   const auto filtered=addBiquad(input[ch],first,controls_.coefficients[ch+2],second_[ch],index_,size_);
   const auto dry=dry_[ch].step(input[ch]);if(!dry)return {};
   const auto combined=wet_[ch].stepAdd(filtered,*dry);if(!combined)return {};output[ch]=*combined;
  }
  ++index_;return output;
 }
 bool active()const noexcept{return index_<size_;}
 const auto& firstHistory()const noexcept{return first_;}const auto& secondHistory()const noexcept{return second_;}
 const auto& dryHistory()const noexcept{return dryHistory_;}const auto& wetHistory()const noexcept{return wetHistory_;}
private:
 bool prepared_=false;Controls controls_{};
 std::array<History,2> first_{};std::array<AddHistory,2> second_{};
 std::array<virion::ti2::character::GainHistory,2> dryHistory_{},wetHistory_{};
 std::array<virion::ti2::character::GainVector,2> dry_{},wet_{};
 unsigned index_=0,size_=0;
};
}
}

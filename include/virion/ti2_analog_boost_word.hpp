#pragma once
#include "ti2_main_highpass.hpp"
namespace virion::ti2::analog_boost_word {
using Word=std::int32_t;
namespace rt=dsp_lab::runtime;
struct Resources {
 main_highpass::Resources filter{};
 std::array<Word,65> shape{}; // Y46D2C..Y46D6C; original interpolation neighborhood
 Word tuneLow=0,tuneHigh=0;
 static constexpr std::size_t byteSize=32+main_highpass::Resources::byteSize+201;
 static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
  if(!data||size!=byteSize)return {};
  constexpr std::array<unsigned,8> header{{0x57424156,1,65,0x46d2c,0x57c8d,0x57cdf,225,226}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  auto hp=main_highpass::Resources::parse(data+32,main_highpass::Resources::byteSize);if(!hp)return {};Resources r;r.filter=*hp;std::size_t offset=32+main_highpass::Resources::byteSize;
  const auto get=[&](){const auto w=dsp_lab::read_unsigned_word(data+offset,3,0,{3,24,dsp_lab::ByteOrder::little});offset+=3;return Word(dsp_lab::sign_extend(w,24));};
  for(auto& v:r.shape)v=get();r.tuneLow=get();r.tuneHigh=get();return r;
 }
 bool valid()const noexcept {if(!filter.valid()||!main_highpass::word(tuneLow)||!main_highpass::word(tuneHigh))return false;for(auto v:shape)if(!main_highpass::word(v))return false;return true;}
};
inline Word transfer(std::int64_t a)noexcept {return rt::floorShiftClampI64x2<24,24>({a,0})[0];}
inline bool control(Word w)noexcept{return w>=0&&w<=0x7fffff;}
struct Controls {Word amount=0,tune=0;};
struct Coefficients {character::FirstOrderCoefficients filter{};Word cutoff=0;};
namespace detail {
using I=std::int64_t;
inline constexpr I unit=I{1}<<24;

inline std::array<Word,2> driveWords(Word amount,Word tune)noexcept {
 const auto lower=std::max<Word>(0,tune-0x180000);
 const auto upper=I(0x580000-lower)*(unit/2);
 const auto biased=upper+dsp_lab::runtime::detail::floorShiftI64<2>(upper)+0x180000*unit;
 return {transfer(-2*I(amount)*lower),transfer(2*I(amount)*transfer(biased))};
}

inline I shapeCoordinate(Word drive)noexcept {return I(0x46d4c)*unit+16*I(drive);}
inline Word shapeWord(I interpolated)noexcept {return transfer((interpolated+0x400000*unit)/2);}

inline std::array<I,2> feedAccumulators(Word low,Word high,Word negative,Word positive)noexcept {
 return {8*(I(low)*positive+I(high)*negative),8*(I(low)*positive-I(high)*negative)};
}
} // namespace detail
// P5BA12 -> P594A8 (unflagged callback0) -> P57C8D. Controls
// are actual receiver Q16 words, including continuous/interpolated values.
inline std::optional<Coefficients> produce(const Resources& r,Word amount,Word tune,Word rateWord)noexcept {
 if(!r.valid()||!control(amount)||!control(tune)||!main_highpass::word(rateWord))return {};
 constexpr auto unit=std::int64_t{1}<<24;
 const Word cutoff=transfer(rt::interpolateSigned24Accumulator(r.tuneLow,r.tuneHigh,tune));
 const auto coordinate=std::max<Word>(0,transfer((std::int64_t(cutoff)+rateWord)*unit));
 const auto index=unsigned(coordinate)/65536;const auto frac=Word((unsigned(coordinate)%65536)*128);
 const auto interpolate=[&](Word a,Word b){return rt::roundShiftEvenClampI64x2<24,24>({rt::interpolateSigned24Accumulator(a,b,frac),0})[0];};
 const auto first=interpolate(r.filter.curve[index],r.filter.curve[index+1]);
 const auto second=interpolate(r.filter.curve[index+129],r.filter.curve[index+130]);
 const auto feedback=transfer((std::int64_t(first)-second)*unit);
 const auto drive=detail::driveWords(amount,tune);
 const auto shape=[&](Word y)->Word {
  const auto accumulator=detail::shapeCoordinate(y);
  const auto at=transfer(accumulator)-0x46d4c;
  const auto fraction=Word((std::uint64_t(accumulator)&0xffffffu)>>1);
  const auto value=rt::interpolateSigned24Accumulator(r.shape[unsigned(at+32)],r.shape[unsigned(at+33)],fraction);
  return detail::shapeWord(value);
 };
 const auto positive=shape(drive[1]),negative=shape(drive[0]);
 const auto feed=detail::feedAccumulators(second,first,negative,positive);
 return Coefficients{{transfer(feed[0]),transfer(feed[1]),feedback},cutoff};
}
// One retained original graph. A coefficient visit is explicit; no native-rate
// smoothing, nearest-grid lookup, or invented graph reconstruction occurs.
class Owner final {
public:
 bool receive(unsigned ordinal,Word rawQ16)noexcept {if(!control(rawQ16)||(ordinal!=225&&ordinal!=226))return false;(ordinal==225?amount_:tune_)=rawQ16;return true;}
 bool visit(const Resources& r,Word rateWord)noexcept {
  if(!r.valid()||!main_highpass::word(rateWord))return false;
  const bool active=amount_!=0||previousAmount_!=0;
  if(active){auto c=produce(r,amount_,tune_,rateWord);if(!c)return false;coefficients_=*c;}
  previousAmount_=amount_;active_=active;return true;
 }
 std::array<Word,2> process(std::array<Word,2> input)noexcept {if(active_)for(unsigned i=0;i<2;++i)input[i]=character::firstOrder(input[i],coefficients_.filter,history_[i]);return input;}
 bool active()const noexcept{return active_;}
 const Coefficients& coefficients()const noexcept{return coefficients_;}
 const std::array<character::FirstOrderState,2>& history()const noexcept{return history_;}
 Word amount()const noexcept{return amount_;} Word tune()const noexcept{return tune_;} Word previousAmount()const noexcept{return previousAmount_;}
private:
 Word amount_=0,tune_=0,previousAmount_=0;bool active_=false;
 Coefficients coefficients_{};std::array<character::FirstOrderState,2> history_{};
};
}

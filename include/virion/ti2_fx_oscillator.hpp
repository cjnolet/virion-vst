#pragma once
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/runtime.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <optional>
#include <cstdint>
namespace virion::ti2::fx_oscillator {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
using Vector=std::array<Word,128>;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
inline Word raw(I v)noexcept{return Word(dsp_lab::sign_extend(std::uint64_t(v)&0xffffffu,24));}
inline I wrap56(I v)noexcept{return dsp_lab::sign_extend(std::uint64_t(v)&0xffffffffffffffULL,56);}
struct Context {Word stamp54146=0,randomY4A=0,randomY4B=0;};
struct Phase {Word stamp=0,phase=-0x600000;};
// P58EFC with the literal P58EEC constructor. A stamp mismatch consumes the
// actual shared Y4A/Y4B only for nonzero rate. Zero-rate relaxation retains the
// original A1 feedback transfer and discards fractional history per visit.
inline bool phaseVector(Phase& state,Word rate,Word zeroDecay,unsigned frames,
                        Context& actual,Vector& output)noexcept {
 if(frames<2||frames>128||(frames&1)||!word(state.stamp)||!word(state.phase)||!word(rate)||!word(zeroDecay)||
    !word(actual.stamp54146)||!word(actual.randomY4A)||!word(actual.randomY4B))return false;
 auto s=state;auto c=actual;auto result=output;
 if(s.stamp!=c.stamp54146) {
  s.phase=-0x600000;
  if(rate) {
   s.phase=c.randomY4A;const auto sum=I(c.randomY4A)+c.randomY4B;
   c.randomY4A=raw(sum);c.randomY4B=raw(sum+rt::detail::floorShiftI64<1>(I(c.randomY4B)));
  }
  s.stamp=c.stamp54146;
 }
 if(rate)for(unsigned i=0;i<frames;++i){s.phase=raw(I(s.phase)+rate);result[i]=s.phase;}
 else {
  auto difference=(I(s.phase)+0x600000)*unit;auto held=raw(rt::detail::floorShiftI64<24>(difference));
  for(unsigned i=0;i<frames;++i){difference=wrap56(difference-2*I(held)*zeroDecay);result[i]=raw(rt::detail::floorShiftI64<24>(difference)-0x600000);held=raw(rt::detail::floorShiftI64<24>(difference));}
  s.phase=result[frames-1];
 }
 state=s;actual=c;output=result;return true;
}
// P59023's original offset-vector node, including its A1-only difference
// transfer, minimum-word constructor sentinel and actual Y20 ramp shift.
inline bool offsetVector(Word target,Word& previous,const Vector& input,unsigned frames,
                         unsigned shift,Vector& output)noexcept {
 if(!word(target)||!word(previous)||frames<2||frames>128||(frames&1)||shift>8)return false;
 for(unsigned i=0;i<frames;++i)if(!word(input[i]))return false;
 const auto initial=previous==-8388608?target:previous;
 auto current=-I(initial)*unit;
 const auto step=(I(raw(I(initial)-target))*unit)/(I{1}<<shift);
 const auto later=I(rt::floorShiftClampI64x2<24,24>({step,0})[0])*unit;
 auto result=output;
 for(unsigned i=0;i<frames;++i){current=wrap56(current+(i?later:step));result[i]=raw(rt::detail::floorShiftI64<24>(I(input[i])*unit-current));}
 previous=target;output=result;return true;
}
// P59121 under P591CE's exact fixed shape: X table centered at5F986,
// Y34=512,Y37=0,Y38=8000. No native sin() or phase normalization.
inline std::optional<Word> fixedWave(const std::array<Word,1025>& table,Word phase)noexcept {
 if(!word(phase))return {};
 const auto coordinate=I(phase)*1024;
 const auto index=512+rt::detail::floorShiftI64<24>(coordinate);
 if(index<0||index>=1024)return {};
 const auto a=table[unsigned(index)],b=table[unsigned(index)+1];if(!word(a)||!word(b))return {};
 return rt::floorShiftClampI64x2<24,24>({rt::interpolateSigned24Accumulator(a,b,Word((std::uint64_t(coordinate)&0xffffffu)>>1)),0})[0];
}
}

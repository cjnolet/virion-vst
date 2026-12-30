#pragma once
#include "ti2_matrix_source_receivers.hpp"
#include "ti2_wave_cache_producer.hpp"
namespace virion::ti2::canonical_control_tables {
using Word=std::int32_t;using I=std::int64_t;using Space=wave_cache::Space;
// Visit-local views of original current canonical words. The reader must
// forward the same pending transaction. No view is retained or owns a table.
template<class Read> struct Curves {
 const Read* read=nullptr;
 std::optional<I> interpolate(unsigned base,I coordinate)const noexcept {
  const auto index=dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);
  const auto address=I(base)+index;if(!read||address<0||address>=0xbffff)return {};
  const auto a=(*read)(Space::y,unsigned(address)),b=(*read)(Space::y,unsigned(address)+1);
  if(!a||!b||!part_control::word(*a)||!part_control::word(*b))return {};
  return dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(coordinate)&0xffffffu)>>1));
 }
};
template<class Read> struct Primary {
 Curves<Read> curves;
 std::optional<std::array<Word,2>> wave(unsigned index)const noexcept {
  if(!curves.read||index>64)return {};
  const auto a=(*curves.read)(Space::y,0x40002+2*index),b=(*curves.read)(Space::y,0x40003+2*index);
  if(!a||!b)return {};return std::array<Word,2>{{*a,*b}};
 }
 std::optional<I> lookup(unsigned kind,I coordinate)const noexcept {
  if(kind>2)return {};return curves.interpolate(std::array<unsigned,3>{{0x59280,0x46a7f,0x46d05}}[kind],coordinate);
 }
 std::optional<std::array<Word,4>> mix(unsigned selector)const noexcept {
  if(!curves.read||selector>=3)return {};
  const auto a=(*curves.read)(Space::x,0xb2a),b=(*curves.read)(Space::y,0xb2a),
   c=(*curves.read)(Space::x,0xb2a+selector),d=(*curves.read)(Space::y,0xb2a+selector);
  if(!a||!b||!c||!d)return {};return std::array<Word,4>{{*a,*b,*c,*d}};
 }
};
template<class Read> struct Lfo {
 Curves<Read> curves;
 std::optional<I> lookup(I coordinate)const noexcept {return curves.interpolate(0x4696d,coordinate);}
 std::optional<Word> wave(unsigned index)const noexcept {if(!curves.read||index>=6)return {};return (*curves.read)(Space::y,0x46992+index);}
 std::optional<Word> clock(unsigned index)const noexcept {if(!curves.read||index>=22)return {};return (*curves.read)(Space::y,0x48575+index);}
 std::optional<lfo_control::ClockRow> ratio(Word divisor)const noexcept {
  if(!curves.read)return {};
  for(unsigned row=0;row<22;++row){const auto at=0x56148+3*row;
   const auto value=(*curves.read)(Space::x,at);if(!value)return {};
   if(*value!=divisor)continue;
   const auto hi=(*curves.read)(Space::x,at+1),lo=(*curves.read)(Space::x,at+2);
   if(!hi||!lo)return {};return lfo_control::ClockRow{*value,*hi,*lo};
  }return {};
 }
};
template<class Read> struct Envelope {
 Curves<Read> curves;
 std::optional<I> lookup(unsigned kind,std::uint64_t numerator,unsigned denominator)const noexcept {
  if(kind>2||!denominator)return {};const auto span=std::uint64_t(262144)*denominator;
  const auto index=numerator/span;const auto fraction=(numerator%span)*(8388608/span);
  if(index>0xbffff)return {};
  // Match the original lookup's fractional construction before P1A8; signed
  // current words are allowed even when bootstrap tables were nonnegative.
  const I coordinate=I(index)*0x1000000+I(fraction)*2;
  return curves.interpolate(std::array<unsigned,3>{{0x4694c,0x4696d,0x46d05}}[kind],coordinate);
 }
};
} // namespace virion::ti2::canonical_control_tables

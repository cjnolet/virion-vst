#pragma once
#include "ti2_tape_delay_graph.hpp"
#include "ti2_distortion_spice_word.hpp"
#include <cmath>

namespace virion::ti2::modern_chorus {
using Word=std::int32_t;using I=std::int64_t;namespace t=tape_delay;namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
inline bool word(Word v)noexcept{return t::word(v);}
inline Word transfer(I a)noexcept{return t::transfer(a);}
inline I wrap(I a)noexcept{return t::wrap(a);}
inline I shift(I a,unsigned n)noexcept{return t::shift(a,n);}
inline I floor(I a,unsigned n)noexcept{return t::floor(a,n);}
inline Word rounded(I a)noexcept{return t::rounded(a);}

// The two original Hyper spread tables, including their predecessor cells.
// Their words remain private resources; no curve is fitted or extrapolated.
struct HyperTables {
 std::array<Word,9> spread{}; // Y5C574..5C57C
 std::array<Word,10> mix{};  // Y5C5B2..5C5BB
 bool valid()const noexcept{for(auto v:spread)if(!word(v))return false;for(auto v:mix)if(!word(v))return false;return true;}
};

// P5C590. The three independent affine rows retain their own full56 MACs.
inline std::optional<std::array<Word,3>> spread(const HyperTables& r,Word coordinate,Word amount)noexcept {
 if(!r.valid()||!word(coordinate)||!word(amount))return {};
 const bool upper=coordinate>=0x400000;
 const auto centered=I(coordinate)-(upper?0x400000:0);
 const auto phase=transfer(shift(centered*unit,1));
 const unsigned offset=upper?1:0;
 std::array<Word,3> result{};
 for(unsigned i=0;i<3;++i){const auto first=r.spread[offset+3*i],second=r.spread[offset+3*i+1];const auto coefficient=transfer(I(first)*unit+2*I(phase)*(I(second)-first));result[i]=transfer(shift(2*I(amount)*coefficient,1));}
 return result;
}

// P5C5D0. Both stages round at their original MACR boundaries; subsequent
// output splits retain the full accumulator until their separate word stores.
inline std::optional<std::array<Word,4>> hyperMix(const HyperTables& r,Word first,Word second,Word offsetY16)noexcept {
 if(!r.valid()||!word(first)||!word(second)||!word(offsetY16))return {};
 auto a=floor(I(first)*unit,1)-I(0x400000)*unit;
 const bool firstUpper=a>=0;
 if(!firstUpper)a+=I(0x400000)*unit;
 if(a)a=shift(a,1);
 const auto y1=transfer(a);
 auto b=I(second)*unit-I(0x400000)*unit;
 const bool secondUpper=b>=0;
 if(!secondUpper)b+=I(0x400000)*unit;
 if(b)b=shift(b,1);
 const auto y0=transfer(b);
 const I table=I(firstUpper?offsetY16:0)+(secondUpper?3:0);
 if(table<0||table+4>=I(r.mix.size()))return {};
 const auto at=unsigned(table);
 const auto roundWide=[](I v){return I(rt::roundShiftEvenClampI64x2<24,32>({v,0})[0])*unit;};
 const auto left=roundWide(I(r.mix[at])*unit+2*I(y1)*(I(r.mix[at+1])-r.mix[at]));
 const auto right=roundWide(I(r.mix[at+3])*unit+2*I(y1)*(I(r.mix[at+4])-r.mix[at+3]));
 a=roundWide(left+2*I(y0)*(I(transfer(right))-transfer(left)));
 const auto gain=transfer(a),halfFirst=transfer(floor(I(first)*unit,1));
 a=shift(wrap(a-2*I(halfFirst)*gain),1);
 b=shift(2*I(halfFirst)*gain,1);
 std::array<Word,4> out{{transfer(a),transfer(b),0,0}};
 const auto y=transfer(b);
 a=shift(I(second)*unit,1);const auto before=transfer(a);
 a=std::max<I>(0,a-I(0x800000)*unit);
 out[2]=transfer(2*I(y)*before);out[3]=transfer(2*I(y)*transfer(a));return out;
}

// P5C618's TI-specific pitch-limit design. CLB observes a word loaded into
// B1 with zero B0. ilogb is an exact integer exponent for these24-bit values;
// the zero and all-leading-one cases preserve the two original special cases.
inline std::optional<Word> frequencyLimit(Word input,Word base,Word minimum,Word rateY43,Word offsetY16)noexcept {
 for(auto v:{input,base,minimum,rateY43,offsetY16})if(!word(v))return {};
 int count=0;
 if(input){const auto magnitude=input<0?(~std::uint32_t(input)&0xffffffu):std::uint32_t(input);count=magnitude?std::ilogb(double(magnitude))-22:-23;}
 auto b=I(input)*unit;
 b=count<0?shift(b,unsigned(-count)):floor(b,unsigned(count));
 const auto exponent=input?count:-22;
 auto a=I(offsetY16)*unit-2*I(exponent)*0xc0000-2*I(0xc0000)*15;
 a=shift(a,23);
 b=shift(wrap(b-I(0x800000)*unit),1);
 a=wrap(a+I(base)*unit-I(rateY43)*unit-2*I(transfer(b))*0xc0000);
 return std::max(minimum,transfer(a));
}

// P5D00E retains the condition flags from the global gate when its ASR is
// skipped or conditionally executed. In particular the second output is zero for a zero global gate.
inline std::optional<std::array<Word,2>> rotaryCrossfade(Word input,Word gate)noexcept {
 if(!word(input)||!word(gate))return {};const auto first=gate?transfer(floor(I(input)*unit,1)):input;
 return std::array<Word,2>{{first,gate>0?first:gate}};
}
inline std::optional<Word> rotaryPhaseOffset(Word first,Word gain,Word base)noexcept {
 if(!word(first)||!word(gain)||!word(base))return {};return transfer((I(base)-gain)*unit+4*I(first)*gain);
}
inline std::optional<Word> rotaryTime(Word time,Word inverseY45)noexcept {
 if(!word(time)||!word(inverseY45))return {};return transfer(shift(2*I(transfer(2*I(time)*0x42aaab))*inverseY45,10));
}
template<class Lookup> std::optional<std::array<Word,2>> rotaryPan(Word coordinate,Word gain,const Lookup& lookup)noexcept {
 if(!word(coordinate)||!word(gain))return {};std::array<Word,2> output{};
 for(unsigned i=0;i<2;++i){const auto phase=I(0x5bb36+(i?0:32))*unit+(i?64:-64)*I(coordinate);const auto at=floor(phase,24);const auto first=lookup(at),second=lookup(at+1);if(!first||!second)return {};output[i]=transfer(2*I(gain)*transfer(rt::interpolateSigned24Accumulator(*first,*second,Word((std::uint64_t(phase)&0xffffffu)>>1))));}
 return output;
}

// P5BA2D and P5EE65 are Rotary-specific scalar transfer designs.
inline std::optional<Word> rotaryShape(Word first,Word second)noexcept {
 if(!word(first)||!word(second))return {};
 const auto shape=transfer(floor(I(first)*unit,1)+I(second)*unit-2*I(first)*second);
 return transfer(shift(2*I(shape)*first,1));
}
inline std::optional<Word> rotaryAttenuation(Word coordinate,Word gain)noexcept {
 if(!word(coordinate)||!word(gain))return {};
 auto x=transfer((I(0x400000)-coordinate)*unit);x=transfer(2*I(x)*x);const auto square=2*I(x)*x;x=transfer(square);
 const auto shaped=transfer(floor(wrap(square+2*I(x)*x),1));return transfer(2*I(gain)*shaped);
}
} // namespace virion::ti2::modern_chorus

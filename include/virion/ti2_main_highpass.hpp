#pragma once
#include "ti2_character_kernels.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <array>
#include <optional>

namespace virion::ti2::main_highpass {
using Word=std::int32_t;
inline bool word(Word value)noexcept{return value>=-8388608&&value<=8388607;}
// Original shared Y5988E..Y5998F; no coefficient snapshot or authored Hz law.
struct Resources {
    std::array<Word,258> curve{};
    Word loaderCutoff4F0BC=0,loaderUnity1F04=0;
    std::array<Word,2> rateWords{}; // original44100 /48000 contexts
    bool valid()const noexcept {
        for(auto v:curve)if(!word(v))return false;
        return word(loaderCutoff4F0BC)&&word(loaderUnity1F04)&&word(rateWords[0])&&word(rateWords[1]);
    }
    static constexpr std::size_t byteSize=32+262*3;
    static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return std::nullopt;
        constexpr dsp_lab::WordFormat header{4,32,dsp_lab::ByteOrder::little};
        constexpr std::array<std::uint32_t,8> expected{{0x50484d56,1,258,2,0x4f0bc,0x1f04,0x594a8,0x594cd}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,header)!=expected[i])return std::nullopt;
        constexpr dsp_lab::WordFormat payload{3,24,dsp_lab::ByteOrder::little};
        Resources r;unsigned i=0;
        const auto get=[&](){return Word(dsp_lab::sign_extend(dsp_lab::read_unsigned_word(data+32,size-32,i++,payload),24));};
        for(auto& v:r.curve)v=get();r.loaderCutoff4F0BC=get();r.loaderUnity1F04=get();
        for(auto& v:r.rateWords)v=get();return r;
    }
};
// Actual shared cells read by MAIN's coefficient node on an original visit.
// These are not raw preset parameters, normalized gain or native sample rate.
struct Sources {Word cutoff4F0BC=0,unity1F04=0,rate43=0;};
struct Result {character::FirstOrderCoefficients coefficients{};Word gain34=0;
    unsigned tableIndex=0;Word fractionQ23=0;};
// Original P594A8..594C7 with flagged shape callback594CD..594D1.
// All scalar arguments and table entries are signed24. No state/allocation,
// interpolation clock, native conversion or hidden coefficient warmup.
inline std::optional<Result> produce(const Resources& resources,Sources source)noexcept {
    namespace rt=dsp_lab::runtime;
    if(!resources.valid()||!word(source.cutoff4F0BC)||!word(source.unity1F04)||!word(source.rate43))return std::nullopt;
    constexpr auto unit=std::int64_t{1}<<24;
    const auto coordinate=std::max<Word>(0,rt::floorShiftClampI64x2<24,24>(
        {(std::int64_t(source.cutoff4F0BC)+source.rate43)*unit,0})[0]);
    const auto index=unsigned(coordinate)/65536;
    const auto fraction=Word((unsigned(coordinate)%65536)*128);
    const auto interpolate=[&](Word a,Word b){return rt::roundShiftEvenClampI64x2<24,24>(
        {rt::interpolateSigned24Accumulator(a,b,fraction),0})[0];};
    const auto first=interpolate(resources.curve[index],resources.curve[index+1]);
    const auto second=interpolate(resources.curve[index+129],resources.curve[index+130]);
    const auto feedback=rt::floorShiftClampI64x2<24,24>({(std::int64_t(first)-second)*unit,0})[0];
    const auto feed=rt::floorShiftClampI64x2<23,24>({std::int64_t(first)*source.unity1F04,-std::int64_t(first)*source.unity1F04});
    return Result{{feed[0],feed[1],feedback},source.unity1F04,index,fraction};
}
inline std::optional<Sources> loaderSources(const Resources& resources,unsigned sampleRate)noexcept {
    if(!resources.valid()||(sampleRate!=44100&&sampleRate!=48000))return std::nullopt;
    return Sources{resources.loaderCutoff4F0BC,resources.loaderUnity1F04,resources.rateWords[sampleRate==48000]};
}
// Explicit original shared-cell publication. A backend calls this at the real
// coefficient node service; equal cells still regenerate without clearing HP
// audio histories. This owns no sample timer or independent mutable cutoff.
class Producer final {
public:
    bool publish(const Resources& resources,Sources actual)noexcept {
        auto result=produce(resources,actual);if(!result)return false;
        source_=actual;result_=result;return true;
    }
    const std::optional<Result>& current()const noexcept{return result_;}
    const std::optional<Sources>& sources()const noexcept{return source_;}
private:
    std::optional<Sources> source_;
    std::optional<Result> result_;
};
} // namespace virion::ti2::main_highpass

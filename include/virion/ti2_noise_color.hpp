#pragma once
#include "ti2_channel_volume.hpp"
#include <dsp_lab/runtime_fixed_filters.hpp>
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <optional>

namespace virion::ti2::noise_color {
using Word=std::int32_t;using Acc=std::int64_t;
namespace rt=dsp_lab::runtime;
inline bool word(Word value)noexcept{return value>=-8388608&&value<=8388607;}
inline Word transfer(Acc value)noexcept{return rt::floorShiftClampI64x2<24,24>({value,0})[0];}
struct Resources {
    std::array<Word,5> shape{};
    std::array<Word,64> curve{};
    EnvelopeTables volume;
    bool valid()const noexcept {
        for(auto v:shape)if(!word(v))return false;
        for(auto v:curve)if(!word(v))return false;
        for(auto v:volume.sustain)if(!word(v))return false;
        return true;
    }
    static constexpr std::size_t byteSize=32+102*3;
    static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> expected{{0x53494f4e,1,5,64,33,0x46ac4,0x46cc1,0x46d05}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=expected[i])return {};
        unsigned index=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+32,size-32,index++,{3,24,dsp_lab::ByteOrder::little}));};
        Resources r;for(auto& v:r.shape)v=get();for(auto& v:r.curve)v=get();for(auto& v:r.volume.sustain)v=get();
        return r;
    }
};
struct Scratch {
    std::uint32_t partTargetR4=0;
    Word interpolationY4847A=0,halfFrames4856E=0;
    // Per-callback Y:E store publication; not another authoritative global cell.
    std::optional<Word> sourceSelectorWrite{};
    bool valid()const noexcept{return partTargetR4<=0xffffff&&word(interpolationY4847A)&&word(halfFrames4856E)&&
        (!sourceSelectorWrite||word(*sourceSelectorWrite));}
};
struct Coefficients {
    bool highpass=false;
    Word feed=0,feedback=0,initialLowpassOutput=0,coordinate=0,shape=0;
};
// Actual P4FE5B..79 and P503B0 coefficient entry, with explicit executing-DSP
// X484B7. The original interpolators retain their complete accumulators.
inline std::optional<Coefficients> produce(const Resources& resources,Word color,Word rate)noexcept {
    if(!resources.valid()||color<0||color>0x7fffff||!word(rate))return {};
    constexpr Acc unit=Acc{1}<<24;
    Acc coordinate=4*Acc(color)*0x600000-2*Acc(0x300000)*unit;
    const bool highpass=coordinate>0;
    Word shape=0;
    if(!highpass) {
        coordinate+=Acc(0x7f0000)*unit;
        const auto low=transfer(coordinate);
        const Acc position=8*Acc(low);
        const auto at=rt::detail::floorShiftI64<24>(position);
        if(at<0||at+1>=5)return {};
        shape=transfer(rt::interpolateSigned24Accumulator(resources.shape[unsigned(at)],resources.shape[unsigned(at)+1],Word((std::uint64_t(position)&0xffffffu)>>1)));
        coordinate=Acc(low)*unit;
    }
    const auto control=std::max<Word>(0,transfer(coordinate+Acc(rate)*unit));
    const Acc position=rt::detail::floorShiftI64<8>(2*Acc(control)*0x1f00);
    const auto at=rt::detail::floorShiftI64<24>(position);
    if(at<0||at>=31)return {};
    const Word fraction=Word((std::uint64_t(position)&0xffffffu)>>1);
    const auto first=rt::interpolateSigned24Accumulator(resources.curve[2*unsigned(at)],resources.curve[2*unsigned(at)+2],fraction);
    const auto second=rt::interpolateSigned24Accumulator(resources.curve[2*unsigned(at)+1],resources.curve[2*unsigned(at)+3],fraction);
    const auto feedback=transfer(first-second);
    const auto lowSecond=transfer(second);
    const auto feed=highpass?transfer(first):transfer(16*Acc(lowSecond)*shape);
    return Coefficients{highpass,feed,feedback,lowSecond,control,shape};
}
// Caller owns XexpandedF/10. P503D0 and503EE use floor transfer in scaling mode.
inline bool filter(std::int32_t* source,unsigned frames,const Coefficients& c,
                   rt::FixedFirstOrder24Q22State& history)noexcept {
    if(!source||frames<64||frames>512||(frames&(frames-1))||!word(c.feed)||!word(c.feedback)||
       (c.highpass&&c.feed==-8388608)||!word(c.initialLowpassOutput)||!word(history.previousInput)||!word(history.previousOutput))return false;
    for(unsigned i=0;i<frames;++i)if(!word(source[i]))return false;
    auto state=history;
    if(!c.highpass)state.previousOutput=c.initialLowpassOutput;
    const rt::FixedFirstOrder24Q22Coefficients coefficients{c.feed,c.highpass?-c.feed:c.feed,c.feedback};
    for(unsigned i=0;i<frames;++i)source[i]=rt::fixedFirstOrder24Q22Floor(source[i],coefficients,state);
    history=state;return true;
}
// P4FE8D ->P238 and its final ASR3. P23D limits the completed lookup to
// signed24 before its ASRs; raw Q16 endpoints/fractions are not UI-rounded.
inline std::optional<Word> amount(const Resources& resources,Word raw)noexcept {
    if(!resources.valid()||raw<0||raw>0x7fffff)return {};
    const auto lookup=channelVolumeAccumulator(resources.volume,raw);if(!lookup)return {};
    const auto expanded=std::min<Acc>(0x7fffff,Acc(raw)*66052/65536);
    Acc a=expanded*(Acc{1}<<24);a=rt::detail::floorShiftI64<2>(a);
    // P23D parallel MOVE A,B limits to a word before the shifts.
    const auto half=rt::detail::floorShiftI64<1>(Acc(transfer(*lookup))*(Acc{1}<<24));
    a+=half;a+=rt::detail::floorShiftI64<1>(half);
    return transfer(rt::detail::floorShiftI64<3>(a));
}
} // namespace virion::ti2::noise_color

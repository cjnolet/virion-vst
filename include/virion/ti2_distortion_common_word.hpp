#pragma once
#include "ti2_distortion_classic_controls.hpp"

namespace virion::ti2::distortion_classic_word {
// Actual memory cells consumed by the additional common56B80 inner programs.
// The caller owns the memory epoch. In particular40042..40143 is mutable wave
// memory, and is never certified from a loader/reset image alone.
struct CommonResources {
    std::array<Word,258> wave{};
    std::array<std::uint8_t,258> waveKnown{};
    std::array<Word,518> folding{};
    std::array<std::uint8_t,518> foldingKnown{};
    std::array<std::array<Word,9>,2> gain{};
    std::array<Word,64> rectifier{};
    std::array<std::array<Word,3>,6> record{};
    static constexpr unsigned words=258+518+18+64+18,byteSize=32+3*words+258+518;
    static std::optional<CommonResources> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x4d434456,2,258,518,18,64,0x56b80,words}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        CommonResources r;unsigned at=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+32,3*words,at++,{3,24,dsp_lab::ByteOrder::little}));};
        for(auto& v:r.wave)v=get();for(auto& v:r.folding)v=get();for(auto& row:r.gain)for(auto& v:row)v=get();for(auto& v:r.rectifier)v=get();for(auto& row:r.record)for(auto& v:row)v=get();
        at=32+3*words;for(auto& v:r.waveKnown)v=data[at++];for(auto& v:r.foldingKnown)v=data[at++];
        if(!r.valid())return {};return r;
    }
    bool valid()const noexcept {
        for(unsigned i=0;i<wave.size();++i)if(!character::sampleWord(wave[i])||waveKnown[i]>1||(!waveKnown[i]&&wave[i]))return false;
        for(unsigned i=0;i<folding.size();++i)if(!character::sampleWord(folding[i])||foldingKnown[i]>1||(!foldingKnown[i]&&folding[i]))return false;
        for(auto row:gain)for(auto v:row)if(!character::sampleWord(v))return false;
        for(auto v:rectifier)if(!character::sampleWord(v))return false;
        for(auto row:record)for(auto v:row)if(!character::sampleWord(v))return false;
        return true;
    }
};
inline constexpr bool commonSelector(unsigned s)noexcept{return (s>=1&&s<=7)||(s>=12&&s<=17);}
inline std::optional<LegacyOwner> commonLegacyOwner(Word owner,Word x34,Word y34)noexcept {
    if(const auto classic=legacyOwner(owner,x34,y34))return classic;
    if(!character::sampleWord(x34)||!character::sampleWord(y34))return {};
    for(unsigned i=0;i<3;++i)if(owner==std::array<Word,3>{{0x3453f4,0x7453f8,0x0453fc}}[i])return LegacyOwner{i+5,{x34,y34}};
    return {};
}
inline Word rawWord(std::int64_t value)noexcept {
    return Word(dsp_lab::sign_extend(std::uint64_t(value)&0xffffffu,24));
}
inline std::optional<Controls> commonLegacyControls(const Resources& r,const CommonResources& x,unsigned s,RawControls raw)noexcept {
    if(s<=4)return controls(r,s,raw);
    if(!r.valid()||!x.valid()||s<5||s>7||!character::sampleWord(raw.x34)||!character::sampleWord(raw.y34))return {};
    if(s==7)return Controls{0,transfer(4*std::int64_t(raw.x34)*0x7fffff)};
    const auto coordinate=std::max<std::int64_t>(0,2*(std::int64_t(raw.y34)-0x400000));
    const auto phase=16*coordinate;const auto at=unsigned(phase/unit);if(at>=8)return {};
    const auto fraction=Word((std::uint64_t(phase)&0xffffffu)>>1);
    const auto drive=transfer(rt::interpolateSigned24Accumulator(r.drive[at],r.drive[at+1],fraction));
    const auto gain=transfer(rt::interpolateSigned24Accumulator(x.gain[s-5][at],x.gain[s-5][at+1],fraction));
    return Controls{s==5?transfer(4*std::int64_t(drive)):64,transfer(4*std::int64_t(raw.x34)*gain)};
}
struct CommonLegacyState {std::array<std::array<Word,2>,2> history{};};
template<std::size_t N>
inline bool processCommonLegacy(const Resources& r,const CommonResources& x,unsigned selector,RawControls raw,Word rateOffset,
        CommonLegacyState& state,std::array<std::array<Word,N>,2>& words)noexcept {
    if(selector<=4)return processLegacy(r,selector,raw,words);
    for(auto row:state.history)for(auto w:row)if(!character::sampleWord(w))return false;
    if(N!=64||!character::sampleWord(rateOffset))return false;
    const auto c=commonLegacyControls(r,x,selector,raw);if(!c)return false;
    const auto driveCoordinate=std::max<std::int64_t>(0,2*(std::int64_t(raw.y34)-0x400000));
    const auto phase=16*driveCoordinate;const auto at=unsigned(phase/unit);if(at>=8&&selector!=7)return false;
    const auto fraction=Word((std::uint64_t(phase)&0xffffffu)>>1);
    const auto drive=selector==7?0x7fffff:transfer(rt::interpolateSigned24Accumulator(r.drive[at],r.drive[at+1],fraction));
    auto audio=words;auto next=state;
    Word hp=0,feedback=0;
    if(selector==7){
        const auto p=rt::detail::floorShiftI64<8>(2*std::int64_t(std::max(0,rateOffset))*0x1f00);
        const auto i=unsigned(p/unit)*2;const auto f=Word((std::uint64_t(p)&0xffffffu)>>1);if(i+3>=x.rectifier.size())return false;
        const auto a=rt::interpolateSigned24Accumulator(x.rectifier[i],x.rectifier[i+2],f);
        const auto b=rt::interpolateSigned24Accumulator(x.rectifier[i+1],x.rectifier[i+3],f);
        hp=transfer(a);feedback=transfer(a-b);
    }
    for(unsigned channel=0;channel<2;++channel)for(auto& input:audio[channel]){
        if(!character::sampleWord(input))return false;
        if(selector==5){
            auto v=transfer(4*std::int64_t(input)*drive);
            v=transfer(128*std::int64_t(v)*drive);
            v=transfer(16*std::int64_t(v)*unit);
            input=transfer(8*std::int64_t(v)*c->gain);
        }else if(selector==6){
            const auto pre=transfer(4*std::int64_t(input)*drive);
            const auto shifted=rawWord(std::int64_t(pre)*64);
            const auto p=std::int64_t(0x400c2)*unit+128*std::int64_t(shifted);
            const auto i=rt::detail::floorShiftI64<24>(p)-0x40042;
            if(i<0||i+1>=std::int64_t(x.wave.size())||!x.waveKnown[unsigned(i)]||!x.waveKnown[unsigned(i)+1])return false;
            const auto f=Word((std::uint64_t(p)&0xffffffu)>>1);
            const auto shaped=transfer(rt::interpolateSigned24Accumulator(x.wave[unsigned(i)],x.wave[unsigned(i)+1],f));
            input=transfer(2*std::int64_t(shaped)*c->gain);
        }else {
            auto driveValue=std::int64_t(raw.y34)-0x7e0000;
            if(driveValue>=0)driveValue*=2;
            driveValue+=0x7e0000;
            const auto a=std::max<std::int64_t>(0,driveValue-0x400000);
            const auto level=transfer((a+0x400000)*unit);
            const auto rectification=transfer((0x800000-4*a)*unit);
            auto acc=4*std::int64_t(input)*level;
            const auto limited=transfer(acc);
            if(acc>0)acc=2*std::int64_t(rectification)*limited;
            const auto shaped=transfer(acc);
            auto& h=next.history[channel];
            input=transfer(4*(std::int64_t(hp)*(std::int64_t(shaped)-h[0])+std::int64_t(feedback)*h[1]));
            h={shaped,input};
        }
    }
    state=next;words=audio;return true;
}
struct CommonControls {Word drive=0,gain=0;};
inline std::optional<CommonControls> commonControls(const ControlResources& r,const CommonResources& x,unsigned selector,Word drive,Word offset,Word coordinate)noexcept {
    if(!r.valid()||!x.valid()||selector<12||selector>17||!character::sampleWord(drive)||!character::sampleWord(offset)||!character::sampleWord(coordinate))return {};
    const auto first=std::max<std::int64_t>(0,(-std::int64_t(0x180000)+offset)*unit+2*std::int64_t(0x500000)*drive);
    const auto y1=transfer(first);
    const auto a=transfer(first+(-std::int64_t(x.record[selector-12][2])-0x5a0000+coordinate)*unit);
    const auto scale=exponential143(r,a);if(!scale)return {};
    auto g=std::max<std::int64_t>(0,(std::int64_t(0x1e0000)-y1+offset)*unit);
    if(g>std::int64_t(0x300000)*unit)g-=std::int64_t(0x180000)*unit;
    else {
        auto v=transfer(32*std::int64_t(0x155555)*transfer(g));
        v=transfer(2*std::int64_t(v)*v);
        g=2*std::int64_t(0x180000)*v;
    }
    const auto gain=exponential143(r,transfer(g+(std::int64_t(coordinate)-offset-0x60000)*unit));if(!gain)return {};
    return CommonControls{*scale,*gain};
}
// P5BD77's original overflow pre-pass is part of the bounce/Wide arithmetic.
inline bool commonOverflow(CommonControls c,unsigned selector)noexcept {
    const auto shift=7;
    (void)selector;
    const auto extended=std::int64_t(c.drive)*(std::int64_t{1}<<shift);
    return extended>0x7fffff||extended< -0x800000;
}
inline std::optional<Word> commonTransfer(const CommonResources& r,unsigned selector,CommonControls c,Word input)noexcept {
    if(selector<12||selector>17||!character::sampleWord(c.drive)||!character::sampleWord(c.gain)||!character::sampleWord(input))return {};
    if(selector<=14&&commonOverflow(c,selector)){
        input=transfer(std::int64_t(input)*128*unit);
        c.drive=Word(rt::detail::floorShiftI64<7>(c.drive));
    }
    const auto acc=2*std::int64_t(c.drive)*input;
    if(selector==12){
        const auto v=dsp_lab::sign_extend(std::uint64_t(acc*32768)&0xffffffffffffffULL,56);
        const auto x=transfer(v);
        auto a=dsp_lab::sign_extend(std::uint64_t(v*2)&0xffffffffffffffULL,56);
        if(v>0)a=dsp_lab::sign_extend(std::uint64_t(a-2*std::int64_t(x)*x)&0xffffffffffffffULL,56);
        else if(v<0)a=dsp_lab::sign_extend(std::uint64_t(a+2*std::int64_t(x)*x)&0xffffffffffffffULL,56);
        return transfer(2*std::int64_t(transfer(a))*c.gain);
    }
    const auto scaled=selector>=15?rawWord(rt::detail::floorShiftI64<9>(acc)):transfer(dsp_lab::sign_extend(std::uint64_t(acc*32768)&0xffffffffffffffULL,56));
    const Word slope=r.record[selector-12][1];
    const Word center=r.record[selector-12][0];
    const auto phase=std::int64_t(center)*unit+2*std::int64_t(slope)*scaled;
    const auto address=rt::detail::floorShiftI64<24>(phase);
    const auto i=address-0x5bf54;
    if(i<0||i+1>=std::int64_t(r.folding.size())||!r.foldingKnown[unsigned(i)]||!r.foldingKnown[unsigned(i)+1])return {};
    const auto fraction=Word((std::uint64_t(phase)&0xffffffu)>>1);
    const auto shaped=transfer(rt::interpolateSigned24Accumulator(r.folding[unsigned(i)],r.folding[unsigned(i)+1],fraction));
    return transfer(2*std::int64_t(shaped)*c.gain);
}
} // namespace virion::ti2::distortion_classic_word

#pragma once
#include "ti2_distortion_classic_word.hpp"
#include "ti2_main_highpass.hpp"
#include "ti2_biquad_denominator_resources.hpp"

namespace virion::ti2::distortion_classic_word {
struct ControlResources {
    main_highpass::Resources firstOrder;
    ti2_filterbank::BiquadDenominatorTables denominator;
    std::array<Word,65> exponential{};
    Word half=0,frequencyBase=0,frequencyScale=0,frequencyOffset=0,zero=0;
    Word highcutLow=0,highcutHigh=0,resonance=0;
    static constexpr unsigned byteSize=32+main_highpass::Resources::byteSize+ti2_filterbank::biquadDenominatorResourceBytes+73*3;
    bool valid()const noexcept {
        if(!firstOrder.valid())return false;
        for(auto w:denominator.frequency)if(!character::sampleWord(w))return false;
        for(auto w:denominator.resonance)if(!character::sampleWord(w))return false;
        for(auto w:denominator.rateWords)if(!character::sampleWord(w))return false;
        for(auto w:exponential)if(!character::sampleWord(w)||w<0)return false;
        for(auto w:{half,frequencyBase,frequencyScale,frequencyOffset,zero,highcutLow,highcutHigh,resonance})if(!character::sampleWord(w))return false;
        return true;
    }
    static std::optional<ControlResources> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x43434456,1,65,73,0x5ac7a,0x56b80,0x595f1,228}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        unsigned at=32;const auto hp=main_highpass::Resources::parse(data+at,main_highpass::Resources::byteSize);if(!hp)return {};at+=main_highpass::Resources::byteSize;
        const auto d=ti2_filterbank::parseBiquadDenominatorTables(data+at,ti2_filterbank::biquadDenominatorResourceBytes);if(!d)return {};at+=ti2_filterbank::biquadDenominatorResourceBytes;
        ControlResources r;r.firstOrder=*hp;r.denominator=*d;unsigned i=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+at,size-at,i++,{3,24,dsp_lab::ByteOrder::little}));};
        for(auto& w:r.exponential)w=get();for(auto p:{&r.half,&r.frequencyBase,&r.frequencyScale,&r.frequencyOffset,&r.zero,&r.highcutLow,&r.highcutHigh,&r.resonance})*p=get();if(!r.valid())return {};return r;
    }
};
inline Word rounded(std::int64_t a)noexcept {return rt::roundShiftEvenClampI64x2<24,24>({a,0})[0];}
inline std::optional<Word> exponential143(const ControlResources& r,Word input)noexcept {
    auto b=std::int64_t(0x2aaaab)*unit+2*std::int64_t(0x555555)*input;
    b=rt::detail::floorShiftI64<18>(b);
    const auto coordinate=64*(std::uint64_t(b)&0xffffffu);const auto at=unsigned(coordinate>>24);
    const auto fraction=Word((coordinate&0xffffffu)>>1);const auto shift=31-rt::detail::floorShiftI64<24>(b);
    if(at>=64||shift<0||shift>47)return {};
    return transfer(rt::interpolateSigned24Accumulator(r.exponential[at],r.exponential[at+1],fraction)/(std::int64_t{1}<<shift));
}
inline std::optional<character::FirstOrderCoefficients> trebleCoefficients(const ControlResources& r,Word treble,Word rate)noexcept {
    if(!r.valid()||treble<0||treble>0x7fffff||!character::sampleWord(rate))return {};
    const auto u=rounded(2*std::int64_t(treble)*r.half);
    const auto f=rounded(std::int64_t(r.frequencyBase)*unit+2*std::int64_t(u)*r.frequencyScale);
    const auto g=rounded(std::int64_t(f)*unit+2*std::int64_t(u)*r.half);
    const auto cutoff=transfer((std::int64_t(u)+r.frequencyOffset)*unit);
    const auto first=exponential143(r,f),second=exponential143(r,g);if(!first||!second)return {};
    // Unflagged P594A8 retains the two rounded curve words and their limiting
    // difference, before P59509's separate complete-sum feedforward MACs.
    const auto coordinate=std::max<Word>(0,transfer((std::int64_t(cutoff)+rate)*unit));
    const auto at=unsigned(coordinate)/65536;const auto fraction=Word((unsigned(coordinate)%65536)*128);
    const auto a=rounded(rt::interpolateSigned24Accumulator(r.firstOrder.curve[at],r.firstOrder.curve[at+1],fraction));
    const auto b=rounded(rt::interpolateSigned24Accumulator(r.firstOrder.curve[at+129],r.firstOrder.curve[at+130],fraction));
    return character::FirstOrderCoefficients{transfer(2*(std::int64_t(b)* *first+std::int64_t(a)* *second)),transfer(2*(std::int64_t(b)* *first-std::int64_t(a)* *second)),transfer((std::int64_t(a)-b)*unit)};
}
inline std::optional<character::BiquadCoefficients> highcutCoefficients(const ControlResources& r,Word highcut,Word unity,Word rate)noexcept {
    if(!r.valid()||highcut<0||highcut>0x7fffff||!character::sampleWord(unity)||!character::sampleWord(rate))return {};
    const auto frequency=transfer(rt::interpolateSigned24Accumulator(r.highcutLow,r.highcutHigh,highcut));
    const auto d=ti2_filterbank::denominator(frequency,r.resonance,unity,rate,r.denominator);if(!d)return {};
    const auto a=std::int64_t(unity)*(std::int64_t(0x400000)-d->f2-d->f1);
    const auto b0=transfer(rt::detail::floorShiftI64<1>(a)),b1=transfer(a);
    return character::BiquadCoefficients{b0,b1,b0,d->f1,d->f2};
}
} // namespace virion::ti2::distortion_classic_word

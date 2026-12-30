#pragma once
#include "ti2_distortion_common_word.hpp"

namespace virion::ti2::distortion_rate_word {
namespace c=distortion_classic_word;
using c::Word;using c::transfer;using c::unit;
namespace rt=dsp_lab::runtime;
// Actual coefficient-table snapshot for this resource epoch. Every entry is
// required; extraction never fills absent firmware or live-memory cells.
struct Resources {
    std::array<Word,9> oldBit{};
    std::array<Word,23> oldRate{};
    std::array<Word,64> firstOrder{};
    std::array<Word,34> rate{};
    std::array<Word,10> bit{};
    static constexpr unsigned words=140,byteSize=32+3*words;
    bool valid()const noexcept {for(auto row:{std::pair<const Word*,unsigned>{oldBit.data(),9},{oldRate.data(),23},{firstOrder.data(),64},{rate.data(),34},{bit.data(),10}})for(unsigned i=0;i<row.second;++i)if(!character::sampleWord(row.first[i]))return false;return true;}
    static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x52534456,1,9,23,64,34,0x56bd5,words}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        Resources r;unsigned at=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+32,3*words,at++,{3,24,dsp_lab::ByteOrder::little}));};
        for(auto& w:r.oldBit)w=get();for(auto& w:r.oldRate)w=get();for(auto& w:r.firstOrder)w=get();for(auto& w:r.rate)w=get();for(auto& w:r.bit)w=get();if(!r.valid())return {};return r;
    }
};
inline constexpr bool selector(unsigned s)noexcept{return (s>=8&&s<=11)||s==18||s==19;}
inline std::optional<c::LegacyOwner> legacyOwner(Word owner,Word x34,Word y34)noexcept {
    if(const auto common=c::commonLegacyOwner(owner,x34,y34))return common;
    if(!character::sampleWord(x34)||!character::sampleWord(y34))return {};
    for(unsigned i=0;i<4;++i)if(owner==std::array<Word,4>{{0x345400,0x45404,0x4540c,0x45414}}[i])return c::LegacyOwner{i+8,{x34,y34}};
    return {};
}
template<std::size_t N>
inline std::optional<Word> interpolate(const std::array<Word,N>& table,std::int64_t phase)noexcept {
    const auto at=rt::detail::floorShiftI64<24>(phase);if(at<0||at+1>=std::int64_t(N))return {};
    return transfer(rt::interpolateSigned24Accumulator(table[unsigned(at)],table[unsigned(at)+1],Word((std::uint64_t(phase)&0xffffffu)>>1)));
}
struct LegacyControls {Word scale=0,gain=0,feedback=0;};
inline std::optional<LegacyControls> legacyControls(const Resources& r,unsigned s,c::RawControls raw,Word rateScale,Word rateOffset)noexcept {
    if(!r.valid()||s<8||s>11||!character::sampleWord(raw.x34)||!character::sampleWord(raw.y34)||!character::sampleWord(rateScale)||!character::sampleWord(rateOffset))return {};
    const auto gain=transfer(4*std::int64_t(raw.x34)*0x7fffff);
    if(s==8){
        const auto coordinate=std::max<std::int64_t>(0,2*std::int64_t(raw.y34)-0x800000);
        const auto scale=interpolate(r.oldBit,16*coordinate);if(!scale||*scale<=0)return {};
        // DSP DIV executes24 restoring steps; the positive numerator is $800
        // in the high accumulator word, producing the unsigned quotient.
        const auto quotient=std::int64_t(0x800)*0x800000/ *scale;
        return LegacyControls{*scale,transfer(2*quotient*gain),0};
    }
    if(s==9){
        auto coordinate=(0x800000-std::int64_t(raw.y34))*2;
        coordinate=std::max<std::int64_t>(0,transfer(coordinate*(unit+unit/128+unit/16384)));
        const auto value=interpolate(r.oldRate,44*coordinate);if(!value)return {};
        auto a=std::int64_t(*value);if(a>=0x400000)a*=2;
        // Conditional MPY and ASL retain the table-value comparison flags.
        if(*value<0x400000)a=rt::detail::floorShiftI64<24>(4*std::int64_t(*value)*rateScale);
        return LegacyControls{transfer(a*unit),gain,0};
    }
    const auto coordinate=transfer(std::max<std::int64_t>(0,std::max<std::int64_t>(0,s==10?2*(0x800000-std::int64_t(raw.y34)):2*std::int64_t(raw.y34)-0x800000)+rateOffset)*unit);
    const auto phase=rt::detail::floorShiftI64<8>(2*std::int64_t(coordinate)*0x1f00);
    const auto at=unsigned(phase/unit)*2;const auto fraction=Word((std::uint64_t(phase)&0xffffffu)>>1);if(at+3>=r.firstOrder.size())return {};
    const auto a=rt::interpolateSigned24Accumulator(r.firstOrder[at],r.firstOrder[at+2],fraction);
    const auto b=rt::interpolateSigned24Accumulator(r.firstOrder[at+1],r.firstOrder[at+3],fraction);
    return LegacyControls{transfer(s==10?b:a),gain,transfer(a-b)};
}
// Actual X35/Y35/X36/Y36, indexed by channel then input/output. Supplied by
// the common PART owner; never reset or inferred from a selected graph.
using LegacyHistory=decltype(c::CommonLegacyState::history);
inline bool processLegacy(const Resources& r,unsigned s,c::RawControls raw,Word rateScale,Word rateOffset,
        LegacyHistory& history,std::array<std::array<Word,64>,2>& words)noexcept {
    const auto controls=legacyControls(r,s,raw,rateScale,rateOffset);if(!controls)return false;
    for(auto row:history)for(auto w:row)if(!character::sampleWord(w))return false;
    auto audio=words;auto next=history;
    for(unsigned ch=0;ch<2;++ch){auto phase=std::int64_t(next[ch][0]);for(auto& w:audio[ch]){
        if(!character::sampleWord(w))return false;auto& h=next[ch];
        if(s==8){w=transfer(4*std::int64_t(0x7fffff)*w);const auto quantized=c::rounded(rt::detail::floorShiftI64<10>(2*std::int64_t(w)*controls->scale));w=transfer(2*std::int64_t(quantized)*controls->gain*4194304);}
        else if(s==9){phase+=controls->scale;const bool latch=(std::uint64_t(phase)&0x800000u)!=0;phase=std::int64_t(std::uint64_t(phase)&~std::uint64_t(0x800000u));const auto previous=h[1];if(latch)h[1]=w;w=previous;}
        else {const auto input=w;const auto sum=s==10?std::int64_t(w)+h[0]:std::int64_t(w)-h[0];w=transfer(4*(sum*controls->scale+std::int64_t(h[1])*controls->feedback));h={input,w};}
    }
    if(s==9)next[ch][0]=transfer(phase*unit);}
    words=audio;history=next;return true;
}

struct ModernControls {Word increment=0,gain=0;};
// P59234 uses its own half-rate exponent coordinate and shift origin.
inline std::optional<Word> increment(const c::ControlResources& r,Word cutoff,Word rate,Word unity)noexcept {
    auto full=std::int64_t(0x2aaaab)*unit+2*std::int64_t(0x555555)*(std::int64_t(cutoff)+rate);
    if(full>=std::int64_t(0x800000)*unit||full< -std::int64_t(0x800000)*unit)full=std::int64_t(unity)*unit;
    auto b=rt::detail::floorShiftI64<19>(full);
    const auto coordinate=64*(std::uint64_t(b)&0xffffffu);const auto at=unsigned(coordinate>>24);
    const auto fraction=Word((coordinate&0xffffffu)>>1);const auto shift=15-rt::detail::floorShiftI64<24>(b);
    if(at>=64||shift< -47||shift>47)return {};
    const auto acc=rt::interpolateSigned24Accumulator(r.exponential[at],r.exponential[at+1],fraction);
    if(shift<0)return transfer(dsp_lab::sign_extend((std::uint64_t(acc)<<unsigned(-shift))&0xffffffffffffffULL,56));
    return transfer(acc/(std::int64_t{1}<<shift));
}
template<std::size_t N>
inline std::optional<Word> metadataCurve(const std::array<Word,N>& table,Word control,Word offset)noexcept {
    const auto phase=std::max<std::int64_t>(std::int64_t(offset)*unit,std::int64_t(offset)*unit+2*std::int64_t(table[0])*control);
    return interpolate(table,phase);
}
inline std::optional<ModernControls> modernControls(const Resources& r,const c::ControlResources& controls,unsigned s,
        Word drive,Word smoothing,Word tableOffset,Word rate,Word cutoffHigh,Word exponentUnity)noexcept {
    if(!r.valid()||!controls.valid()||(s!=18&&s!=19))return {};
    for(auto v:{drive,smoothing,tableOffset,rate,cutoffHigh,exponentUnity})if(!character::sampleWord(v))return {};
    const auto gain=metadataCurve(r.rate,smoothing,tableOffset);if(!gain)return {};
    if(s==19){const auto bits=metadataCurve(r.bit,drive,tableOffset);if(!bits)return {};return ModernControls{*bits,*gain};}
    const auto cutoff=transfer(rt::interpolateSigned24Accumulator(controls.highcutLow,cutoffHigh,drive));
    const auto step=increment(controls,cutoff,rate,exponentUnity);if(!step)return {};return ModernControls{*step,*gain};
}
struct RateState {Word phase=0,current=0,previous=0;};
inline bool processRate(ModernControls controls,RateState& state,const std::array<Word,64>& input,std::array<Word,64>& output)noexcept {
    for(auto v:{controls.increment,controls.gain,state.phase,state.current,state.previous})if(!character::sampleWord(v))return false;
    for(auto v:input)if(!character::sampleWord(v))return false;
    auto next=state;auto phase=std::int64_t(state.phase);auto result=output;
    for(unsigned i=0;i<64;++i){
        phase+=controls.increment;const bool latch=(std::uint64_t(phase)&0x800000u)!=0;
        phase=std::int64_t(std::uint64_t(phase)&~std::uint64_t(0x800000u));
        if(controls.gain>=0x7f0000){if(latch)next.current=input[i];result[i]=next.current;}
        else {
            if(latch){next.previous=next.current;next.current=input[i];}
            const auto fraction=transfer(512*std::int64_t(controls.gain)*transfer(phase*unit));
            result[i]=transfer(rt::interpolateSigned24Accumulator(next.previous,next.current,fraction));
        }
    }
    next.phase=transfer(phase*unit);if(controls.gain>=0x7f0000)next.previous=state.previous;
    state=next;output=result;return true;
}
inline std::int64_t wrap56(std::uint64_t value)noexcept{return dsp_lab::sign_extend(value&0xffffffffffffffULL,56);}
inline std::optional<std::pair<std::int64_t,unsigned>> exponentialParts(const c::ControlResources& r,Word value)noexcept {
    auto b=rt::detail::floorShiftI64<18>(std::int64_t(0x2aaaab)*unit+2*std::int64_t(0x555555)*value);
    const auto coordinate=64*(std::uint64_t(b)&0xffffffu);const auto at=unsigned(coordinate>>24);const auto shift=31-rt::detail::floorShiftI64<24>(b);
    if(at>=64||shift<0||shift>47)return {};
    const auto acc=rt::interpolateSigned24Accumulator(r.exponential[at],r.exponential[at+1],Word((coordinate&0xffffffu)>>1));
    // Preserve the original ASR followed by ASL, including discarded low bits.
    const auto shifted=acc/(std::int64_t{1}<<shift);
    return std::pair<std::int64_t,unsigned>{wrap56(std::uint64_t(shifted)<<unsigned(shift)),unsigned(shift)};
}
inline std::optional<Word> processBit(const c::ControlResources& r,ModernControls controls,Word limit,Word unity,Word input)noexcept {
    for(auto v:{controls.increment,controls.gain,limit,unity,input})if(!character::sampleWord(v))return {};
    const auto difference=std::min<std::int64_t>(0,std::int64_t(limit)-2*std::int64_t(controls.increment));
    const auto first=exponentialParts(r,transfer((difference+unity)*unit));
    const auto second=exponentialParts(r,transfer((std::int64_t(unity)-transfer(difference*unit)-0x780000)*unit));if(!first||!second||second->second>20)return {};
    auto a=2*std::int64_t(input)*transfer(first->first);const auto divisor=std::int64_t{1}<<first->second;a=a/divisor-((a<0&&a%divisor)?1:0);
    const auto low=std::uint64_t(a)&0xffffffu;
    auto b=wrap56(std::uint64_t(2*std::int64_t(controls.gain)*(std::int64_t(low)-0x800000))<<8);
    const auto high=transfer(a);const auto residual=transfer(b);
    const auto scale=transfer(second->first);
    a=2*std::int64_t(scale)*0x800000+2*std::int64_t(scale)*residual;
    const auto extended=std::uint64_t(2*std::int64_t(scale)*high)*256+std::uint64_t(rt::detail::floorShiftI64<16>(a));
    const auto shifted=std::int64_t(extended<<(20-second->second));
    return rt::floorShiftClampI64x2<32,24>({shifted,0})[0];
}
} // namespace virion::ti2::distortion_rate_word

#pragma once
#include "ti2_filterbank_controls.hpp"
#include "ti2_filterbank_xfade.hpp"
#include "ti2_biquad_denominator.hpp"
#include "ti2_fx_oscillator.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/words.hpp>

namespace virion::ti2_filterbank::varislope {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24,half=0x400000;
inline bool word(Word w)noexcept{return XFadeGraph::word(w);}
inline Word transfer(I a)noexcept{return rt::floorShiftClampI64x2<24,24>({a,0})[0];}
inline I wrap(I a)noexcept{return virion::ti2::fx_oscillator::wrap56(a);}
inline bool selector(unsigned s)noexcept{return s>=9&&s<=11;}
struct Resources {
    enum Constant {frequencyBias,zero,unity,resonanceScale,bpShapeScale,denominatorShape,slopeScale,weightScale};
    std::array<Word,8> constants{};
    std::array<Word,17> pole{},slope{},resonance{};
    std::array<std::array<Word,3>,2> stage{};
    std::array<Word,65> attenuation{};
    // Includes the literal word after the clamped endpoint: the original
    // interpolator still reads that neighbor when its fraction is zero.
    std::array<Word,50> nonlinear{};
    BiquadDenominatorTables denominator;
    static constexpr unsigned wordCount=3665,byteSize=32+wordCount*3;
    bool valid()const noexcept {
        for(auto row:{constants})for(auto w:row)if(!word(w))return false;
        for(auto row:{pole,slope,resonance})for(auto w:row)if(!word(w))return false;
        for(auto row:stage)for(auto w:row)if(!word(w))return false;
        for(auto w:attenuation)if(!word(w))return false;for(auto w:nonlinear)if(!word(w))return false;
        for(auto w:denominator.resonance)if(!word(w))return false;
        for(auto w:denominator.frequency)if(!word(w))return false;
        for(auto w:denominator.rateWords)if(!word(w))return false;
        return true;
    }
    static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
        if(!bytes||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x504c5356,1,wordCount,17,65,50,26,129}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        Resources r;unsigned n=0;const auto next=[&](){return Word(dsp_lab::read_signed_word(bytes+32,size-32,n++,{3,24,dsp_lab::ByteOrder::little}));};
        for(auto& w:r.constants)w=next();for(auto& w:r.pole)w=next();for(auto& w:r.slope)w=next();
        for(auto& row:r.stage)for(auto& w:row)w=next();for(auto& w:r.resonance)w=next();
        for(auto& w:r.attenuation)w=next();for(auto& w:r.nonlinear)w=next();
        for(auto& w:r.denominator.resonance)w=next();for(auto& w:r.denominator.frequency)w=next();for(auto& w:r.denominator.rateWords)w=next();
        return r.valid()?std::optional<Resources>{r}:std::nullopt;
    }
};
// Actual executing-DSP globals. No host-rate conversion or invented reload.
struct Context {
    Word tableOffsetY16=0,cooldownReloadX1FA7=0;
    bool valid()const noexcept{return tableOffsetY16==1&&cooldownReloadX1FA7>=0&&word(cooldownReloadX1FA7);}
};
template<std::size_t N> inline std::optional<I> interpolate(const std::array<Word,N>& table,I coordinate)noexcept {
    const auto index=rt::detail::floorShiftI64<24>(coordinate);
    if(index<0||index+1>=I(N))return {};
    const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
    return rt::interpolateSigned24Accumulator(table[std::size_t(index)],table[std::size_t(index)+1],fraction);
}
template<std::size_t N> inline std::optional<Word> table(const std::array<Word,N>& data,Word input)noexcept {
    const auto a=interpolate(data,std::max<I>(0,2*I(N-1)*input));if(!a)return {};return transfer(*a);
}
// Original P5AB4F, P5ABAA/P5ABDA, P5AB72 and P5AC42 transfer boundaries.
inline Word slopeWord(Word source,Word gain,const Resources& r)noexcept {
    const auto t=transfer(-393216*unit+2*I(source)*r.constants[Resources::slopeScale]);
    return transfer(half*unit+2*I(t)*gain);
}
inline std::optional<Word> weight(Word slope,bool band,const Resources& r)noexcept {
    I coordinate=2*I(r.constants[Resources::weightScale])*(half-slope);
    if(band)coordinate+=(I(slope)-half)*unit;
    coordinate=rt::detail::floorShiftI64<16>(coordinate);
    coordinate=band?std::max<I>(0,coordinate):std::min<I>(0,coordinate);
    const auto a=interpolate(r.attenuation,32*unit+coordinate);if(!a)return {};
    return transfer(2*I(r.constants[Resources::unity])*(I(transfer(*a))+0x4000)*(band?1:512));
}
struct LaterControl {Word slope=0,resonance=0;};
inline std::optional<LaterControl> later(Word base,Word right,Word amount,const Resources& r)noexcept {
    const auto difference=transfer((I(base)-half)*unit);
    const auto a=interpolate(r.resonance,32*I(amount));if(!a)return {};
    return LaterControl{transfer(half*unit+2*I(amount)*difference),transfer(2*I(right)*0x40000+*a)};
}
struct NonlinearControl {Word resonance=0,weight=0;};
inline std::optional<NonlinearControl> nonlinear(Word slope,Word right,Word scale,const Resources& r)noexcept {
    const I coordinate=rt::detail::floorShiftI64<16>((I(slope)-half)*unit+2*I(r.constants[Resources::weightScale])*(half-slope));
    const auto attenuation=interpolate(r.attenuation,32*unit+coordinate);if(!attenuation)return {};
    const auto level=transfer(2*I(r.constants[Resources::unity])*(I(transfer(*attenuation))+0x4000));
    const I shaped=2*I(right)*scale;
    const auto gain=interpolate(r.nonlinear,std::min<I>(48*unit,rt::detail::floorShiftI64<15>(shaped)));if(!gain)return {};
    return NonlinearControl{transfer(I(slope)*unit-shaped),transfer(2*I(level)*transfer(*gain))};
}
using ProducedScratch=CoefficientWrites;
inline std::optional<ProducedScratch> coefficients(unsigned model,Word frequency,Word slope,Word right,Word nonlinearScale,
        Word rate,const Resources& r)noexcept {
    if(model==11){
        const auto amount=weight(slope,true,r);if(!amount)return {};
        const auto poles=denominator(frequency,right,*amount,rate,r.denominator);if(!poles)return {};
        const auto value=rt::detail::floorShiftI64<1>(wrap(2*I(*amount)*(half+poles->f2)*512));
        return ProducedScratch{*amount,{transfer(value),0,transfer(-value),poles->f1,poles->f2}};
    }
    const auto low=weight(slope,false,r);const auto shaped=nonlinear(slope,right,nonlinearScale,r);if(!low||!shaped)return {};
    const auto poles=denominator(frequency,shaped->resonance,r.constants[Resources::denominatorShape],rate,r.denominator);if(!poles)return {};
    const auto row=xfadeNumerator(model==9?std::array<Word,3>{{*low,shaped->weight,r.constants[Resources::zero]}}:
        std::array<Word,3>{{r.constants[Resources::zero],shaped->weight,*low}},poles->f1,poles->f2);
    if(!row)return {};return ProducedScratch{r.constants[Resources::denominatorShape],*row};
}
struct Gate {Word remaining=0;};
inline bool advance(Gate& state,Word amount,Word reload,unsigned frames)noexcept {
    state.remaining=std::max<Word>(0,state.remaining-Word(frames));if(amount)state.remaining=reload;
    return I(amount)+state.remaining!=0;
}
struct Control {
    Word frequency=0,pole=0,slopeGain=0,slope=0;
    std::array<Word,2> amount{};
};
inline std::optional<Control> controls(const StoredControls& raw,const Resources& r)noexcept {
    if(raw.type%65536||!selector(unsigned(raw.type/65536)))return {};
    if(!word(raw.mix)||!word(raw.resonance))return {};
    for(auto w:{raw.frequency,raw.shapeLeft,raw.shapeRight,raw.slope})if(w<0||!word(w))return {};
    const auto p=table(r.pole,raw.shapeLeft);if(!p)return {};const auto gain=table(r.slope,*p);if(!gain)return {};
    const auto a=table(r.stage[0],*p),b=table(r.stage[1],*p);if(!a||!b)return {};
    auto source=raw.slope;
    if(raw.type==11*65536)source=rt::roundShiftEvenClampI64x2<24,24>({I(raw.slope)*unit+2*I(raw.shapeRight)*r.constants[Resources::bpShapeScale],0})[0];
    return Control{transfer((I(raw.frequency)+r.constants[Resources::frequencyBias])*unit),*p,*gain,slopeWord(source,*gain,r),{{*a,*b}}};
}
class Graph final {
public:
    bool construct(unsigned model)noexcept{if(!selector(model))return false;*this=Graph{};selector_=model;return true;}
    template<std::size_t Frames> bool process(const Resources& r,const Context& context,const StoredControls& raw,Word rate,
            std::array<std::array<Word,Frames>,2>& audio,unsigned frames=Frames)noexcept {
        if(!selector(selector_)||Frames<2||Frames>128||frames<2||frames>Frames||frames%2||!r.valid()||!context.valid()||raw.type!=Word(selector_*65536)||
           (rate!=r.denominator.rateWords[0]&&rate!=r.denominator.rateWords[1]))return false;
        for(const auto& row:audio)for(unsigned i=0;i<frames;++i)if(!word(row[i]))return false;
        const auto c=controls(raw,r);if(!c)return false;
        auto next=*this;auto result=audio;auto row=coefficients(selector_,c->frequency,c->slope,selector_==11?c->slope:raw.shapeRight,0x40000,rate,r);if(!row)return false;
        next.executed_={{true,false,false}};next.produced_=*row;
        const auto apply=[&](unsigned stage){for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i)result[ch][i]=rt::fixedSecondOrder24Q22(result[ch][i],row->row,next.histories_[stage][ch]);next.executed_[stage]=true;};
        apply(0);
        for(unsigned stage=1;stage<3;++stage){
            if(!advance(next.gates_[stage-1],c->amount[stage-1],context.cooldownReloadX1FA7,frames))break;
            if(c->amount[stage-1]<0x7ffff0){
                const auto values=later(c->slope,selector_==11?r.constants[Resources::zero]:raw.shapeRight,c->amount[stage-1],r);if(!values)return false;
                const auto resonance=selector_==11?transfer((I(values->slope)-values->resonance)*unit):values->resonance;
                row=coefficients(selector_,c->frequency,values->slope,resonance,0x7fffff,rate,r);if(!row)return false;
                next.produced_=*row;
            }
            apply(stage);
        }
        next.control_=*c;*this=next;audio=result;return true;
    }
    unsigned selected()const noexcept{return selector_;}
    const auto& histories()const noexcept{return histories_;}
    const auto& gates()const noexcept{return gates_;}
    const auto& executed()const noexcept{return executed_;}
    const auto& producedScratch()const noexcept{return produced_;}
    const auto& control()const noexcept{return control_;}
private:
    unsigned selector_=0;std::array<std::array<XFadeHistory,2>,3> histories_{};
    std::array<Gate,2> gates_{};std::array<bool,3> executed_{};std::optional<ProducedScratch> produced_;Control control_{};
};
} // namespace virion::ti2_filterbank::varislope

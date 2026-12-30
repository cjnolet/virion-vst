#pragma once
#include "ti2_fx_oscillator.hpp"
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2::fx_global {
using Word=std::int32_t;using I=std::int64_t;
using Context=fx_oscillator::Context;
using Vector=std::array<Word,512>;
inline bool valid(const Context& c)noexcept {
    return fx_oscillator::word(c.stamp54146)&&fx_oscillator::word(c.randomY4A)&&fx_oscillator::word(c.randomY4B);
}
// Authenticated bootstrap resource. The marker is an actual original memory
// word, not a native generation counter. Restored live contexts remain explicit.
struct Resources {
    Context boot{};
    Word zeroDecay=0;
    static constexpr unsigned byteSize=44;
    bool valid()const noexcept {
        return fx_global::valid(boot)&&boot.stamp54146>0&&zeroDecay>=0&&fx_oscillator::word(zeroDecay);
    }
    static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> h{{0x4f475846,1,0x54146,0x4a,0x4b,0x53111,0x59360,4}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=h[i])return {};
        const auto read=[&](unsigned i){return Word(dsp_lab::read_signed_word(data+32,12,i,{3,24,dsp_lab::ByteOrder::little}));};
        Resources r{{read(0),read(1),read(2)},read(3)};if(!r.valid())return {};return r;
    }
};
struct Draw {
    Word previousA=0,previousB=0;
    I accumulatorA=0,accumulatorB=0; // actual signed56 registers,24 fraction bits
};
// One executing DSP's Y4A/Y4B, shared by global clock service and FX graphs.
// It is distinct from X4C000 source-noise state. Callers serialize actual visits;
// neither host callback geometry nor MIDI events imply an additional advance.
class Owner final {
public:
    bool initialize(const Resources& original)noexcept {
        if(!original.valid())return false;
        context_=original.boot;zeroDecay_=original.zeroDecay;initialized_=true;return true;
    }
    bool initialized()const noexcept{return initialized_;}
    std::optional<Context> snapshot()const noexcept {
        return initialized_?std::optional<Context>{context_}:std::nullopt;
    }
    // Explicit original snapshot restore, never an invented MIDI/host reset.
    bool restoreActual(const Context& actual)noexcept {
        if(!initialized_||!valid(actual))return false;context_=actual;return true;
    }
    // Existing FX processors return their transaction's actual shared words.
    // Their callbacks do not change X54146. Bootstrap/restore has a separate API.
    bool publish(const Context& actual)noexcept {
        if(!initialized_||!valid(actual)||actual.stamp54146!=context_.stamp54146)return false;
        context_=actual;return true;
    }
    // P53111, reached at the END of P53105 after musical-clock helpers. ADDR
    // uses full A plus arithmetic-half B. Raw A1/B1 stores wrap, not saturate.
    // Other actual callers of this ADD/ADDR pair may use the same primitive;
    // their branch/dispatch ownership must be established by their own caller.
    std::optional<Draw> serviceGlobal()noexcept {
        if(!initialized_)return {};
        Draw d{context_.randomY4A,context_.randomY4B};
        d.accumulatorA=(I(d.previousA)+d.previousB)*fx_oscillator::unit;
        d.accumulatorB=d.accumulatorA+dsp_lab::runtime::detail::floorShiftI64<1>(I(d.previousB)*fx_oscillator::unit);
        context_.randomY4A=fx_oscillator::raw(dsp_lab::runtime::detail::floorShiftI64<24>(d.accumulatorA));
        context_.randomY4B=fx_oscillator::raw(dsp_lab::runtime::detail::floorShiftI64<24>(d.accumulatorB));
        return d;
    }
    // P59360's random-vector node. Parallel stores use PRE-operation A1/B1;
    // full56 fractions/extensions persist between pairs until final publication.
    // This is deliberately not repeated serviceGlobal(), which reloads words.
    std::optional<Draw> randomVector(unsigned frames,unsigned outputOffset,Vector& output)noexcept {
        if(!initialized_||frames<2||frames>512||(frames&1)||outputOffset>512-frames)return {};
        Draw d{context_.randomY4A,context_.randomY4B};
        I a=I(d.previousA)*fx_oscillator::unit,b=I(d.previousB)*fx_oscillator::unit;
        auto result=output;
        for(unsigned i=0;i<frames;i+=2) {
            result[outputOffset+i]=fx_oscillator::raw(dsp_lab::runtime::detail::floorShiftI64<24>(a));
            a=fx_oscillator::wrap56(a+b);
            result[outputOffset+i+1]=fx_oscillator::raw(dsp_lab::runtime::detail::floorShiftI64<24>(b));
            b=fx_oscillator::wrap56(a+dsp_lab::runtime::detail::floorShiftI64<1>(b));
        }
        d.accumulatorA=a;d.accumulatorB=b;
        context_.randomY4A=fx_oscillator::raw(dsp_lab::runtime::detail::floorShiftI64<24>(a));
        context_.randomY4B=fx_oscillator::raw(dsp_lab::runtime::detail::floorShiftI64<24>(b));
        output=result;return d;
    }
    bool phase(fx_oscillator::Phase& instance,Word rate,unsigned frames,
               fx_oscillator::Vector& output)noexcept {
        return initialized_&&fx_oscillator::phaseVector(instance,rate,zeroDecay_,frames,context_,output);
    }
private:
    Context context_{};Word zeroDecay_=0;bool initialized_=false;
};
} // namespace virion::ti2::fx_global

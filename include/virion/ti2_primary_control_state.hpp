#pragma once
#include "ti2_primary_word_ingress.hpp"
#include "ti2_part_control_owner.hpp"

namespace virion::ti2::primary_control {
using Word=std::int32_t;
using I=std::int64_t;
namespace arithmetic=classic_detail;
constexpr I Q=arithmetic::Q;
// Literal shared DSP inputs read by P72F. These are live original cells, never
// normalized pitch, host time, a native voice frequency, or captured work caches.
struct Inputs {
    Word randomX4C000=0,tuningX485A3=0,modX4815B=0,modX4815F=0,pitchY46A75=0;
    Word qualityX4816D=0,rateX484B7=0,rateX1E70=0,controllerX1F81=0;
    Word unitY16=1;
    unsigned exponent55FDA=6,frames55FD9=64;
    bool valid()const noexcept {
        for(auto v:{randomX4C000,tuningX485A3,modX4815B,modX4815F,pitchY46A75,
                    qualityX4816D,rateX484B7,rateX1E70,controllerX1F81,unitY16})if(!primary_word::word(v))return false;
        return unitY16==1&&exponent55FDA>=6&&exponent55FDA<=9&&frames55FD9==(1u<<exponent55FDA);
    }
};
// Shared cells outside B1C..B27 and46A45..60. Preserve across retained visits.
struct Scratch {
    Word xB1A=0,xB1B=0,yB1A=0,yB1B=0,y34=0,y46A6E=0,y46A70=0;
    std::array<Word,20> x566B2{}; // literal X566B2..C5 advanced descriptor bank
    bool valid()const noexcept {
        for(auto v:{xB1A,xB1B,yB1A,yB1B,y34,y46A6E,y46A70})if(!primary_word::word(v))return false;
        for(auto v:x566B2)if(!primary_word::word(v))return false;return true;
    }
};
// Borrowed canonical owners needed by P8AA's unconditional P4FE33 call when
// the internal-noise FM callback is selected. These are visit-local views, not
// copied persistent bindings or a second noise/expanded state owner.
struct NoisePreparation {
    shared_noise::Owner* shared=nullptr;
    const noise_color::Resources* resources=nullptr;
    part_control::Expanded* expanded=nullptr;
    noise_color::Scratch* scratch=nullptr;
    bool valid(const part_control::PartSnapshot& part)const noexcept {
        return shared&&shared->initialized()&&resources&&resources->valid()&&
            expanded&&expanded->valid()&&scratch&&scratch->valid()&&
            scratch->partTargetR4==part.originalR1+(part.originalR1>=0x4000?0x169u:0u);
    }
};
enum class Status {applied,invalidInput,unsupportedModel,unsupportedTuning,
    unsupportedAdvanced,unsupportedCoupling,unsupportedQuality,unsupportedWaveform,unsupportedPitchRange,noiseUnavailable};
struct Result {
    primary_word::Visit visit;
    bool dirtyPitch=false;
    unsigned ordinarySources=2;
    bool splitRouting=false;
};
namespace detail {
inline I shl(I a,unsigned n)noexcept {return arithmetic::wrap(I((std::uint64_t(a)<<n)&0x00ffffffffffffffULL));}
inline I shr(I a,unsigned n)noexcept {return a>>n;}
inline I mul(I a,I b)noexcept{return 2*a*b;}
// P8F5..904. The high-pitch branch returns WITHOUT publishing Y46A4F;
// it does not reject or clamp A to that threshold. A/B retain full56-bit
// accumulator fractions until the caller performs its actual word stores.
inline I boundPitch(I& pitch,Word& retained46A4F)noexcept {
    pitch=std::max(pitch,I(0xc000)*Q);
    const auto beforeShift=arithmetic::wrap(-pitch+I(0xb8000)*Q);
    auto amplitude=shl(beforeShift,6);
    // ASL6 sets V when its seven-bit sign window is not uniform. The
    // following TLT tests N xor V, retaining the literal overflow behavior.
    constexpr std::uint64_t signWindow=0xfe000000000000ULL;
    const auto shiftedBits=std::uint64_t(beforeShift)&signWindow;
    const bool overflow=shiftedBits!=0&&shiftedBits!=signWindow;
    if((amplitude<0)!=overflow)amplitude=0;
    if(pitch<=I(0x4e2d0)*Q)retained46A4F=0x4e2d0;
    return amplitude;
}
inline Word w(I a)noexcept{return Word(arithmetic::word(a));}
inline I l(Word hi,Word lo)noexcept{return I(hi)*Q+I(std::uint32_t(lo)&0xffffffu);}
inline void storeL(I a,Word& hi,Word& lo)noexcept {
    if(arithmetic::ext(a)){hi=a<0?-8388608:8388607;lo=a<0?0:-1;}
    else {hi=Word(arithmetic::s24(a>>24));lo=Word(arithmetic::s24(a));}
}
}
} // namespace virion::ti2::primary_control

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
struct Result {primary_word::Visit visit;bool dirtyPitch=false;};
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
// Actual ordinary P72F -> P566C6 frontend, ending at P430 before the source
// vector. Part X and target Y are DISTINCT segments; physical L26 retains its
// low word. Y7..YD must come from source_owner::service at the original phase.
// The ordinary single/coupled primary cohort admits all64 waveform descriptors
// via real partX4/X5, live glide/drift/LFO/envelope/keyfollow/shape/mix controls.
// Unsupported selected paths reject without committing any owner or result.
inline Status prepare(const part_control::PartSnapshot& part,const source_owner::Sources& sources,
        part_control::PhysicalWorkingCopy& physical,primary_word::Cache& cache,
        primary_word::Globals& global,Scratch& scratch,const Inputs& in,Result& result,
        NoisePreparation* noise=nullptr,
        quality_owner::OscillatorCode code=quality_owner::OscillatorCode::ordinary)noexcept {
    using namespace detail;
    if(!part.valid()||!scratch.valid()||!in.valid())return Status::invalidInput;
    for(auto v:sources.words)if(!primary_word::word(v))return Status::invalidInput;
    for(auto v:physical.x)if(!primary_word::word(v))return Status::invalidInput;
    for(auto v:physical.y)if(!primary_word::word(v))return Status::invalidInput;
    for(auto v:cache.x)if(!primary_word::word(v))return Status::invalidInput;
    for(auto v:cache.y)if(!primary_word::word(v))return Status::invalidInput;
    for(auto v:global.y46A45)if(!primary_word::word(v))return Status::invalidInput;
    if(!primary_word::word(global.priorYB1B)||!primary_word::word(global.sourceSelectorE))return Status::invalidInput;
    const auto px=[&](int n)->I{return part.readX(n);};const auto py=[&](int n)->I{return part.readY(n);};
    if(px(0x111))return Status::unsupportedModel;
    if(in.tuningX485A3&&!px(0xf))return Status::unsupportedTuning;
    if(px(0x127)||py(0x127))return Status::unsupportedAdvanced;
    if(code==quality_owner::OscillatorCode::ordinary) {
        if(global.y46A45[0x46a5d - 0x46a45]!=1||global.y46A45[0x46a5e - 0x46a45])return Status::unsupportedQuality;
    } else if(code==quality_owner::OscillatorCode::alternate) {
        if(global.y46A45[0x46a5c - 0x46a45]!=2||global.y46A45[0x46a5d - 0x46a45]<64||global.y46A45[0x46a5e - 0x46a45]!=0xc000)return Status::unsupportedQuality;
    } else return Status::unsupportedQuality;
    if(px(9)!=0x685&&px(9)!=0x6a0&&px(9)!=0x6aa&&px(9)!=0x6bc)return Status::unsupportedCoupling;
    // The original internal-FM instruction families are explicit Visit state;
    // the coupled vector consumes them with the same canonical source owner.
    const bool prepareNoise=px(9)==0x6bc;
    if(prepareNoise&&(!noise||!noise->valid(part)||in.randomX4C000!=noise->shared->cells()[0]))return Status::noiseUnavailable;
    std::optional<shared_noise::Owner> noiseNext;
    std::optional<part_control::Expanded> noiseExpanded;
    noise_color::Scratch noiseScratch;
    if(prepareNoise){noiseNext=*noise->shared;noiseExpanded=*noise->expanded;noiseScratch=*noise->scratch;}
    auto p=physical;auto c=cache;auto g=global;auto s=scratch;auto& x=p.x;auto& y=p.y;
    const auto gy=[&](unsigned address)->Word&{return g.y46A45[address-0x46a45];};
    const auto cx=[&](unsigned address)->Word&{return c.x[address-0xb1c];};
    const auto cy=[&](unsigned address)->Word&{return c.y[address-0xb1c];};
    const I y8=sources.words[1],yb=sources.words[4],yc=sources.words[5],yd=sources.words[6];
    g.sourceSelectorE=x[0x2f];const I ye=g.sourceSelectorE;
    I a=0,b=py(-0xa)*Q;
    if(b<=I(0x300000)*Q) {
        a=I(x[0x2a])*Q;b=shl(shr(I(y[0x2a])*Q,7),in.exponent55FDA);a=arithmetic::wrap(a+b);
        x[0x2a]=w(a);
        if(arithmetic::ext(a)) {
            I drift=shr(I(0x400000)*Q+mul(in.randomX4C000,0x200000),7);
            if(b>0)drift=-drift;y[0x2a]=w(drift);a=I(x[0x2a])*Q;
        }
    }
    gy(0x46a4e)=w(shr(a,2));
    a=l(x[0x26],y[0x26]);
    const bool dirty=(std::uint32_t(x[0x26])&0x400000u)!=0;
    if(dirty) {
        x[0x26]=Word(arithmetic::s24(std::uint32_t(x[0x26])&0xbfffffu));a=l(x[0x26],y[0x26]);
        gy(0x46a4f)=s.y46A70=w(a);
    }
    const I target=x[0x27];b=arithmetic::wrap(target*Q-a);const I delta=w(shl(b,1));
    if(b) {
        I step=mul(delta,px(-0xc))+mul(px(-0xc),y[0x27]);
        a=arithmetic::wrap(a+shl(shr(step,7),in.exponent55FDA));
        if((b>0&&a>target*Q)||(b<0&&a<target*Q))a=target*Q;
    }
    storeL(a,x[0x26],y[0x26]);
    const I noteHigh=x[0x28],noteLow=y[0x28];
    b=mul(noteHigh,noteLow);const I noteProduct=w(b);
    a=arithmetic::wrap(a+mul(px(-0xa),0x80000)+mul(px(-8),0x40000)+mul(noteProduct,in.modX4815B)+mul(in.pitchY46A75,0x800));
    b=mul(noteLow,py(-8));const I mod=w(b);
    a=arithmetic::wrap(a+mul(mod,y[0x30])+mul(noteLow,px(-2)));
    b=a;a=arithmetic::wrap(a+mul(px(-6),yb)+mul(px(-5),yd));gy(0x46a45)=w(b);
    a=arithmetic::wrap(a+mul(px(-4),0x40000)+mul(py(-4),x[0x2e])-mul(py(-4),0x3c0000));
    b=boundPitch(a,gy(0x46a4f));gy(0x46a55)=w(b);
    b=I(gy(0x46a45))*Q;gy(0x46a45)=w(a);
    a=mul(py(-0xa),noteLow);const I early=w(a);
    a=arithmetic::wrap(a+b+mul(early,noteHigh)+mul(early,gy(0x46a4e))+mul(py(-6),yb)+mul(py(-5),yd)+mul(y8,py(2))+mul(px(-3),0x40000)+mul(py(-3),x[0x2e])-mul(py(-3),0x3c0000));
    s.y46A6E=w(b);b=boundPitch(a,gy(0x46a4f));gy(0x46a56)=w(b);
    gy(0x46a46)=w(a);
    // Shape calculation and callback selection P7BB..827. Primary saw/pulse
    // callback54A selects the original ordinary saw/pulse vector.
    const auto shape=[&](bool second)->Status {
        I v=(second?py(1):px(1))*Q+mul(second?py(3):px(3),ye)+mul(px(2),yc);
        v=std::max(I(0),v)-I(0x400000)*Q;
        const bool positive=v>=0;
        if(positive) {
            I correction=shr(mul(yb,px(7))-mul(x[0x29],px(7)),in.exponent55FDA);
            correction=w(mul(w(shl(correction,7)),y[0x29]));
            const I amount=w(std::max(I(0),shl(v,2)-2*I(0x400000)*Q));
            gy(second?0x46a46:0x46a45)=w(I(gy(second?0x46a46:0x46a45))*Q-mul(correction,amount));
        }
        gy(second?0x46a51:0x46a50)=second?(positive?0x564:0x584):(positive?0x54a:0x559);
        gy(second?0x46a60:0x46a5f)=w(v);
        v=std::abs(std::min(v,I(0x400000)*Q));const I magnitude=w(v);
        I mix=second?py(0):px(0);if(second)s.yB1A=Word(mix);else s.xB1B=Word(mix);
        // P7D0..7D8/P806..80E preserve the authored scratch mix above,
        // then normalize only the working ring-source shape coefficient.
        if(px(0xd)&&px(0x20)!=0x50201)mix=0x200000;
        const I factor=w(mul(mix,gy(second?0x46a56:0x46a55)));
        I aa=mul(magnitude,factor),bb=-mul(-0x400000+magnitude,factor);
        cx(second?0xb22:0xb1f)=w(bb);
        if((second&&positive)||(!second&&positive))aa=shr(aa,1);
        gy(second?0x46a54:0x46a53)=w(aa+shr(aa,1));return Status::applied;
    };
    auto status=shape(false);if(status!=Status::applied)return status;
    status=shape(true);if(status!=Status::applied)return status;
    cy(0xb20)=x[0x25];cy(0xb23)=y[0x25];cx(0xb20)=Word(px(4));cy(0xb1f)=Word(px(5));cx(0xb23)=Word(py(4));cy(0xb22)=Word(py(5));
    a=mul(yb,px(7));a+=mul(yb,px(7));a+=mul(py(7),ye);b=I(w(a))*Q;a+=px(6)*Q;a+=mul(yd,px(8));a+=mul(yd,px(8));b+=py(6)*Q;
    gy(0x46a47)=w(a);
    I folded=yd+in.modX4815F;if(folded>0x400000)folded=-folded+0x800000;
    b+=mul(py(8),w(folded*Q));b+=mul(py(8),w(folded*Q));gy(0x46a48)=w(b);
    gy(0x46a49)=x[0x24];gy(0x46a4a)=y[0x24];x[0x24]=gy(0x46a47);y[0x24]=gy(0x46a48);
    a=mul(py(0xb),ye)+mul(yc,px(0xb))+mul(y8,py(0xa))+px(0xa)*Q;a=std::max(I(0),a);
    s.x566B2[0x10]=w(a);gy(0x46a4b)=w(a);gy(0x46a4d)=Word(py(-2));
    // P6BC retains the unhalved advanced scratch, but publishes its ASR1
    // amount and literal internal-noise pointer offset to the ordinary loop.
    if(px(9)==0x6bc){gy(0x46a4b)=w(shr(a,1));gy(0x46a4c)=0x4b400;}
    // Original coupling gate, including the authored ring amount. Zero retains
    // the actual single-source gate; nonzero selects the coupled word vector.
    gy(0x46a52)=Word(arithmetic::s24(py(-1)+0x800000+px(0xd)));s.xB1A=Word(px(0xd));
    // P88B -> P60A restores the alternate patch when requested. It compares
    // the retained outer count to literal64, not the normalized prior span.
    const bool split=px(0x20)==0x50201;
    if(split) {
        gy(0x46a52)=0x10000;gy(0x46a5d)=1;gy(0x46a5c)=64;gy(0x46a5e)=0;
        code=quality_owner::OscillatorCode::ordinary;
    } else if(in.qualityX4816D&&gy(0x46a5d)!=64) {
        gy(0x46a5d)=64;gy(0x46a5c)=2;gy(0x46a5e)=0xc000;
        code=quality_owner::OscillatorCode::alternate;
    }
    x[0x29]=Word(yb);gy(0x46a57)=w(px(0x10)*Q+mul(py(0x10),yd));
    cy(0xb1c)=(y[0x2c]==-0x30000||y[0x2c]==0x20000)?1:gy(0x46a5b);
    // P8AA invokes P4FE33 even when the resulting FM amount is zero. Its
    // shared buffer, expanded F/10 and interpolation/Y:E effects precede566C6.
    if(prepareNoise) {
        shared_noise::Owner::rt_history history{noiseExpanded->at(0xf),noiseExpanded->at(0x10)};
        if(!noiseNext->generateShared(*noise->resources,in.frames55FD9,Word(py(0x13)),
                                     in.rateX484B7,history,noiseScratch))return Status::noiseUnavailable;
        noiseExpanded->at(0xf)=history.previousInput;noiseExpanded->at(0x10)=history.previousOutput;
        if(noiseScratch.sourceSelectorWrite)g.sourceSelectorE=*noiseScratch.sourceSelectorWrite;
    }
    // P566C6 ordinary path still prepares every actual descriptor cell, even
    // when neither advanced oscillator service runs.
    const auto desc=[&](unsigned at)->Word&{return s.x566B2[at-0x566b2];};
    desc(0x566c5)=0;desc(0x566b8)=w(shl(px(0)*Q,2));desc(0x566bf)=w(shl(py(0)*Q,2));
    desc(0x566c0)=Word(px(0xc));desc(0x566c1)=Word(px(0xd));
    a=I(s.x566B2[0x10])*Q-px(0xa)*Q+py(-0xc)*Q;desc(0x566bd)=w(a);desc(0x566b6)=py(-2)?w(a):0;s.x566B2[0x10]=w(a);
    a=shl(px(0xf)*Q,1);b=I(-0x800000)*Q;
    if(a>0){a+=I(-0x800000)*Q;a+=Q;}else if(a==0)b=0;
    desc(0x566be)=w(a);desc(0x566b7)=w(b);
    desc(0x566c3)=px(9)==0x685?0x10000:0x20000;desc(0x566c4)=split?0x50201:0;s.y34=2;
    g.priorYB1B=s.yB1B;g.xB1A=s.xB1A;g.xB1B=s.xB1B;g.yB1A=s.yB1A;
    Result r;r.dirtyPitch=dirty;r.visit={in.frames55FD9,in.exponent55FDA,0xc00,in.unitY16,code,Word(py(0xd)),Word(px(9)),px(0xd)!=0,split};
    if(prepareNoise){*noise->shared=*noiseNext;*noise->expanded=*noiseExpanded;*noise->scratch=noiseScratch;}
    physical=p;cache=c;global=g;scratch=s;result=r;return Status::applied;
}
} // namespace virion::ti2::primary_control

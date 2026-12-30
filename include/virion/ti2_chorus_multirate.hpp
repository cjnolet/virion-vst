#pragma once
#include "ti2_fx_oscillator.hpp"
#include <dsp_lab/runtime_addressing.hpp>
#include <dsp_lab/runtime_memory.hpp>

namespace virion::ti2::chorus_multirate {
using Word=std::int32_t;
using I=std::int64_t;
namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
// Literal executing-DSP state. Geometry is Y20..26, saved is Y5B2B6..BE.
// The unused saved[7] cell is retained, rather than reconstructed.
struct State {
    Word unitY16=0;
    std::array<Word,7> geometry{};
    Word prefixY27=0,exponentY2D=0,framesY2E=0;
    Word rateY43=0,periodY44=0,inverseY45=0;
    std::array<Word,9> saved{};
    bool valid()const noexcept {
        for(auto w:{unitY16,prefixY27,exponentY2D,framesY2E,rateY43,periodY44,inverseY45})
            if(!fx_oscillator::word(w))return false;
        for(auto w:geometry)if(!fx_oscillator::word(w))return false;
        for(auto w:saved)if(!fx_oscillator::word(w))return false;
        return true;
    }
};
// These kernels are qualified for the original linear M0/M1/M2 profile.
// Zero-initialized or unobserved modifier state does not grant admission.
struct Addressing { unsigned m0=0,m1=0,m2=0; };
enum class Status {applied,invalidInput,missingGeometry,missingBuffer,unsupportedAddressing};
inline Word transfer(I value)noexcept {
    return rt::floorShiftClampI64x2<24,24>({value,0})[0];
}
inline unsigned advance(unsigned address,Word displacement)noexcept {
    return *rt::advanceCircularAddress24(address,displacement,
        {0x1000000,0xffffff},rt::AddressDirection::add);
}
inline I left(I value,unsigned shift)noexcept {
    return dsp_lab::sign_extend((std::uint64_t(value)<<shift)&0xffffffffffffffULL,56);
}
inline I right(I value,unsigned shift)noexcept {
    for(unsigned i=0;i<shift;++i)value=rt::detail::floorShiftI64<1>(value);
    return value;
}
// Lookup supplies the seven actual words at the requested Y-space address.
// P018E reads a private eight-word-stride table, not a calculated frame policy.
template<class Lookup>
Status geometry(State& actual,Word exponent,const Addressing& modifiers,const Lookup& lookup)noexcept {
    if(!actual.valid()||!fx_oscillator::word(exponent))return Status::invalidInput;
    if(modifiers.m0!=0xffffff||modifiers.m1!=0xffffff)return Status::unsupportedAddressing;
    const auto address=unsigned(transfer(left(I(exponent)*unit,3)+I(0x4f000)*unit))&0xffffffu;
    const auto words=lookup(address);
    if(!words)return Status::missingGeometry;
    for(auto w:*words)if(!fx_oscillator::word(w))return Status::invalidInput;
    actual.geometry=*words;return Status::applied;
}
// P5B2CA; actualSelector is the observed X1F0E word in the Rotary graph.
// Counts0..9 cover the qualified vector table, including fractional Q16 input.
template<class Lookup>
Status setup(State& actual,Word actualSelector,const Addressing& modifiers,const Lookup& lookup)noexcept {
    if(!actual.valid()||!fx_oscillator::word(actualSelector))return Status::invalidInput;
    const Word count=actualSelector>=0x10000?actualSelector/65536:actualSelector;
    if(count<0||count>9)return Status::invalidInput;
    auto next=actual;
    next.saved[6]=actual.geometry[0];next.saved[8]=actual.rateY43;
    next.saved[0]=count;next.saved[1]=transfer(left(I(actual.unitY16)*unit,unsigned(count)));
    next.periodY44=transfer(left(I(actual.periodY44)*unit,unsigned(count)));
    next.inverseY45=transfer(right(I(actual.inverseY45)*unit,unsigned(count)));
    next.rateY43=transfer(fx_oscillator::wrap56(I(actual.rateY43)*unit+
        left(2*I(0xc0000)*count,23)));
    next.saved[5]=next.saved[3]=actual.prefixY27;
    next.saved[4]=actual.geometry[2];
    next.exponentY2D=transfer((I(actual.geometry[0])-count)*unit);
    const auto status=geometry(next,next.exponentY2D,modifiers,lookup);
    if(status!=Status::applied)return status;
    next.saved[2]=next.framesY2E=next.geometry[2];actual=next;return Status::applied;
}
template<class Lookup>
Status restore(State& actual,const Addressing& modifiers,const Lookup& lookup)noexcept {
    if(!actual.valid()||actual.saved[0]<0||actual.saved[0]>9)return Status::invalidInput;
    auto next=actual;next.rateY43=actual.saved[8];next.geometry[0]=next.exponentY2D=actual.saved[6];
    const auto status=geometry(next,next.exponentY2D,modifiers,lookup);
    if(status!=Status::applied)return status;
    next.periodY44=transfer(right(I(actual.periodY44)*unit,unsigned(actual.saved[0])));
    next.inverseY45=transfer(left(I(actual.inverseY45)*unit,unsigned(actual.saved[0])));
    next.framesY2E=next.geometry[2];actual=next;return Status::applied;
}
struct History { Word previousRaw=0,previousFiltered=0; };
inline std::array<Word,1> setupArguments(Word selectorPointer)noexcept{return {{selectorPointer}};}
inline std::array<Word,2> joinArguments(Word source,Word destination)noexcept{return {{source,destination}};}
inline std::array<Word,4> sampleArguments(Word source,Word destination)noexcept{return {{source,destination,0,0}};}
using Journal=rt::FixedWriteJournal<Word,unsigned,1024>;
struct SamplerResult { Journal writes{};History history{};unsigned r1=0,r2=0; };
struct JoinResult { Journal writes{};unsigned r1=0,r2=0; };
// Read returns an optional actual X-space word; writable checks that a store
// is backed. Results are staged only. The graph owner publishes them in order.
// Own writes are forwarded before read() so overlapping/in-place ports retain
// original load/store order, including the direct branch's post-vector reads.
template<class Read,class Writable>
Status sample(const State& state,History history,unsigned source,unsigned destination,
              const Addressing& modifiers,const Read& read,const Writable& writable,SamplerResult& result)noexcept {
    if(!state.valid()||!fx_oscillator::word(history.previousRaw)||!fx_oscillator::word(history.previousFiltered)||
       source>0xffffff||destination>0xffffff||state.saved[2]<1||state.saved[2]>512||state.saved[4]<1||state.saved[4]>512||
       (state.saved[0]&&(state.saved[2]<2||(state.saved[2]&1))))return Status::invalidInput;
    if(modifiers.m1!=0xffffff||modifiers.m2!=0xffffff)return Status::unsupportedAddressing;
    SamplerResult next;next.history=history;
    const auto load=[&](unsigned at)->std::optional<Word>{
        if(const auto w=next.writes.latest(at))return w;
        const auto w=read(at);return w&&fx_oscillator::word(*w)?w:std::nullopt;
    };
    const auto store=[&](unsigned at,Word value){return writable(at)&&next.writes.stage(at,value);};
    unsigned r1=advance(advance(advance(source,state.saved[3]),-1),state.saved[2]);
    unsigned r2=advance(advance(advance(destination,state.saved[5]),-1),state.saved[4]);
    if(!state.saved[0]) {
        for(Word i=0;i<state.saved[2];++i){const auto value=load(r1);if(!value||!store(r2,*value))return Status::missingBuffer;r1=advance(r1,1);r2=advance(r2,1);}
    }else {
        for(Word i=0;i<state.saved[2];++i){const auto value=load(r1);if(!value||!store(r2,*value))return Status::missingBuffer;r1=advance(r1,-1);r2=advance(r2,-2);}
        r2=advance(r2,2);r1=r2;
        const auto first=load(r1);if(!first)return Status::missingBuffer;r1=advance(r1,2);
        Word raw=*first;
        const auto round=[](I value){return I(rt::roundShiftEvenClampI64x2<24,32,rt::IntegerTransferBackend::portable>({value,0})[0])*unit;};
        I a=round(I(history.previousRaw)*unit+2*I(raw)*0x400000-2*I(history.previousFiltered)*0x400000);
        r2=advance(r2,-1);
        for(Word i=0;i<state.saved[2]/2-1;++i){
            const auto second=load(r1);if(!second)return Status::missingBuffer;r1=advance(r1,2);
            I b=I(raw)*unit+2*I(*second)*0x400000;
            const auto filteredA=transfer(a);if(!store(r2,filteredA))return Status::missingBuffer;r2=advance(r2,2);
            b=round(b-2*I(filteredA)*0x400000);
            const auto third=load(r1);if(!third)return Status::missingBuffer;r1=advance(r1,2);
            raw=*third;a=I(*second)*unit+2*I(raw)*0x400000;
            const auto filteredB=transfer(b);if(!store(r2,filteredB))return Status::missingBuffer;r2=advance(r2,2);
            a=round(a-2*I(filteredB)*0x400000);
        }
        const auto last=load(r1);if(!last)return Status::missingBuffer;r1=advance(r1,2);
        I b=I(raw)*unit+2*I(*last)*0x400000;
        const auto filteredA=transfer(a);if(!store(r2,filteredA))return Status::missingBuffer;r2=advance(r2,2);
        b=round(b-2*I(filteredA)*0x400000);
        next.history={*last,transfer(b)};if(!store(r2,next.history.previousFiltered))return Status::missingBuffer;r2=advance(r2,2);
    }
    next.r1=r1;next.r2=r2;result=next;return Status::applied;
}
template<class Read,class Writable>
Status join(const State& state,unsigned source,unsigned destination,const Addressing& modifiers,
            const Read& read,const Writable& writable,JoinResult& result)noexcept {
    if(!state.valid()||source>0xffffff||destination>0xffffff||state.saved[2]<1||state.saved[2]>512)return Status::invalidInput;
    if(modifiers.m1!=0xffffff||modifiers.m2!=0xffffff)return Status::unsupportedAddressing;
    JoinResult next;
    unsigned r1=advance(advance(advance(source,state.saved[5]),-1),state.saved[1]);
    unsigned r2=advance(destination,state.saved[3]);
    for(Word i=0;i<state.saved[2];++i){
        const auto pending=next.writes.latest(r1);const auto value=pending?pending:read(r1);
        if(!value||!fx_oscillator::word(*value)||!writable(r2)||!next.writes.stage(r2,*value))return Status::missingBuffer;
        r1=advance(r1,state.saved[1]);r2=advance(r2,1);
    }
    next.r1=r1;next.r2=r2;result=next;return Status::applied;
}
} // namespace virion::ti2::chorus_multirate

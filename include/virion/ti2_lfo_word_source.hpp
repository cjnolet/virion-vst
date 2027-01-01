#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <array>
#include <istream>
#include <string>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

namespace virion::ti2::lfo_words {
namespace shared=dsp_lab::runtime;
// Original three L-memory pairs. No field is a normalized native LFO value.
struct State {
    std::int32_t rateBasis=0,unusedY0=0; // X/Y:lane+0
    std::int32_t phase=0,phaseHistory=0; // X/Y:lane+1
    std::int32_t waveHistory=0,randomHistory=0; // X/Y:lane+2
};
struct Descriptor {
    std::int32_t rate=0; // X:descriptor+0
    std::uint32_t waveform=0; // X:descriptor+1, ORIGINAL callback address
    std::int32_t offset=0; // Y:descriptor+2
    std::int32_t contour=0; // Y:descriptor+0
    std::uint32_t flags=0; // Y:descriptor+1
    std::int32_t clock=0; // Y:descriptor+3
};
inline std::int64_t customCoordinate(const std::array<std::int32_t,2>& record,
                                     std::int32_t warped) noexcept {
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    return shared::detail::floorShiftI64<4>(std::int64_t(record[0])*unit+
        2*std::int64_t(record[1])*warped)+0x40000*unit;
}
// Only authenticated original private words emitted by the extractor are valid.
struct Resources {
    std::array<std::int32_t,129> sine{};
    std::array<std::int32_t,110> exponential{};
    // P1CC inverse curve and P4F579 private waveform records/table. Version3
    // retains deterministic compatibility; version4 admits the new callbacks.
    std::array<std::int32_t,5> inverse{};
    std::array<std::array<std::int32_t,2>,64> customRecords{};
    std::vector<std::int32_t> customWords;
    bool extended=false;
    std::optional<std::int64_t> customSample(unsigned wave,std::int32_t warped)const noexcept {
        if(wave>=customRecords.size()||customWords.size()!=0x53be)return {};
        const auto coordinate=customCoordinate(customRecords[wave],warped);
        const auto index=shared::detail::floorShiftI64<24>(coordinate)-0x40000;
        if(index<0||std::uint64_t(index+1)>=customWords.size())return {};
        return shared::interpolateSigned24Accumulator(customWords[std::size_t(index)],
            customWords[std::size_t(index)+1],std::int32_t((std::uint64_t(coordinate)&0xffffffu)>>1));
    }
};
// X4C000 is produced once by the original shared noise owner. Callers must
// publish its actual word; this source never invents a voice-local PRNG.
struct SourceContext {std::int32_t noise4C000=0;};
inline bool loadResources(std::istream& input,Resources& output) {
    std::string magic;unsigned version=0;
    if(!(input>>magic>>version)||magic!="VirionLfoWords"||(version!=3&&version!=4))return false;
    Resources candidate;
    for(auto* values:{&candidate.sine[0],&candidate.exponential[0]}) {
        const unsigned count=values==&candidate.sine[0]?129:110;
        for(unsigned i=0;i<count;++i) {
            auto& value=values[i];
            std::int64_t word;if(!(input>>word)||word< -8388608||word>8388607)return false;
            value=std::int32_t(word);
        }
    }
    if(version==4) {
        const auto read=[&](std::int32_t& value){std::int64_t word;
            if(!(input>>word)||word< -8388608||word>8388607)return false;
            value=std::int32_t(word);return true;};
        for(auto& value:candidate.inverse)if(!read(value))return false;
        for(auto& row:candidate.customRecords)for(auto& value:row)if(!read(value))return false;
        candidate.customWords.resize(0x53be);
        for(auto& value:candidate.customWords)if(!read(value))return false;
        candidate.extended=true;
    }
    input>>std::ws;if(!input.eof())return false;
    output=candidate;return true;
}
struct Result {
    std::int32_t bipolar=0,unipolar=0;
    // Actual P00312 callback-return A, including its fraction and extension.
    // Consumers of the original word interface retain their established fields.
    std::optional<std::int64_t> bipolarAccumulator{};
};
inline std::int32_t transfer(std::int64_t a) noexcept {
    return shared::floorShiftClampI64x2<24,24>({a,0})[0];
}
inline std::int32_t wrap(std::int64_t word) noexcept {
    return std::int32_t(dsp_lab::sign_extend(std::uint64_t(word)&0xffffffu,24));
}
// Original ASL on a56-bit accumulator wraps before an accumulator-to-word
// transfer. Mutable canonical curve epochs can reach this boundary even when
// the loader's ordinary positive coefficients do not.
inline std::int64_t shiftedAccumulator(std::int64_t value,unsigned shift)noexcept {
    return dsp_lab::sign_extend((std::uint64_t(value)<<shift)&0xffffffffffffffu,56);
}
// Exact P334..354 value law, independent of phase/clock/history owners.
// Caller supplies signed24 phase, contour in0..0x7fffff and authenticated
// signed24 exponential110 words. Returns canonical A/B and full A accumulator.
// No allocation, mutation, phase advance, fade or envelope selection occurs.
template<class Exponential> inline Result triangleAtGivenPhase(std::int32_t phase,std::int32_t contour,
    const Exponential& exponential) noexcept {
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    Result result;std::optional<std::int64_t> accumulator;
        // P334..354: original contour-dependent triangle, including the
        // distinct equality path. Do not replace with a geometric triangle.
        const auto u=shared::detail::floorShiftI64<1>(std::int64_t(phase)*unit)+0x400000*unit;
        if(u==std::int64_t(contour)*unit) {
            const auto a=0x400000*unit-u;
            result={transfer(a),transfer(0x400000*unit+a)};accumulator=a;
        } else {
            const auto c=u<std::int64_t(contour)*unit?0x7fffff-contour:contour;
            const auto level=u<std::int64_t(contour)*unit?transfer(u):transfer(0x800000*unit-u);
            const auto coordinate=std::int64_t(c)*32;
            const auto ci=std::size_t(coordinate>>24);
            const auto cf=std::int32_t((std::uint64_t(coordinate)&0xffffffu)>>1);
            const auto coefficient=transfer(shared::interpolateSigned24Accumulator(
                exponential[0x4c+ci],exponential[0x4c+ci+1],cf));
            const auto levelWord=transfer(shiftedAccumulator(2*std::int64_t(coefficient)*level,16));
            result={transfer((std::int64_t(levelWord)-0x400000)*unit),levelWord};
            accumulator=(std::int64_t(levelWord)-0x400000)*unit;
        }
    result.bipolarAccumulator=accumulator;return result;
}
// Exact P4F4EB callback VALUE law, factored without changing its arithmetic.
// Signed24 phase, original expanded contour and authenticated original curves.
// Pure: no source clock, phase/history update, fade or envelope selection.
template<class Exponential,class Inverse> inline std::optional<Result> sawAtGivenPhase(
    std::int32_t phase,std::int32_t contourWord,const Exponential& exponentialCurve,
    const Inverse& inverseCurve) noexcept {
    if(phase< -8388608||phase>8388607||contourWord<0||contourWord>0x7fffff)return {};
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    Result result;std::optional<std::int64_t> accumulator;
        const auto contour=2*(std::int64_t(contourWord)-0x400000);
        if(contour==0) {
            const auto value=-shared::detail::floorShiftI64<1>(std::int64_t(phase)*unit);
            result={transfer(value),transfer(value+0x400000*unit)};accumulator=value;
        } else if(contour>0) {
            const auto coordinate=contour*32;
            const auto ci=std::size_t(coordinate>>24);
            const auto cf=std::int32_t((std::uint64_t(coordinate)&0xffffffu)>>1);
            const auto coefficient=transfer(shared::interpolateSigned24Accumulator(exponentialCurve[0x4c+ci],exponentialCurve[0x4c+ci+1],cf));
            const auto negated=transfer(-std::int64_t(phase)*unit);
            const auto value=transfer(shiftedAccumulator(2*std::int64_t(coefficient)*negated,16));
            const auto half=shared::detail::floorShiftI64<1>(std::int64_t(value)*unit);
            result={transfer(half),transfer(half+0x400000*unit)};accumulator=half;
        } else {
            const auto u=transfer(shared::detail::floorShiftI64<1>(std::int64_t(phase)*unit)+0x400000*unit);
            auto inverseInput=-contour;
            if(inverseInput>=0x7e0000)inverseInput=2*(inverseInput-0x7e0000)+0x7e0000;
            const auto invCoordinate=std::int64_t(transfer(inverseInput*unit))*8;
            const auto ii=std::size_t(invCoordinate>>24);
            const auto fraction=std::int32_t((std::uint64_t(invCoordinate)&0xffffffu)>>1);
            if(ii+1>=inverseCurve.size())return {};
            const auto inverse=transfer(shared::interpolateSigned24Accumulator(inverseCurve[ii],inverseCurve[ii+1],fraction));
            const auto y0=transfer(2*std::int64_t(u)*inverse);
            const auto coordinate=0x4b*unit-16*std::int64_t(y0);
            const auto ci=shared::detail::floorShiftI64<24>(coordinate);
            if(ci<0||std::uint64_t(ci+1)>=exponentialCurve.size())return {};
            const auto cf=std::int32_t((std::uint64_t(coordinate)&0xffffffu)>>1);
            const auto coefficient=transfer(shared::interpolateSigned24Accumulator(exponentialCurve[std::size_t(ci)],exponentialCurve[std::size_t(ci+1)],cf));
            const auto value=2*std::int64_t(coefficient)*transfer((0x800000-std::int64_t(u))*unit);
            result={transfer(value-0x400000*unit),transfer(value)};accumulator=value-0x400000*unit;
        }
    result.bipolarAccumulator=accumulator;return result;
}
// Execute the original callback after its common phase owner. statusY1 is the
// captured pre-offset ADD status (bit5 extension), or the actual initializer
// Y1. historyX1 is zero for service, full descriptor flags on initialization.
template<class Resource> inline std::optional<Result> dispatchWith(State& s,const Descriptor& d,std::int32_t phase,
    std::uint32_t statusY1,std::int32_t historyX1,const Resource* resources,
    const SourceContext* context=nullptr) noexcept {
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    if(d.contour<0||d.contour>0x7fffff||d.flags>0xffffffu)return {};
    for(auto word:{s.rateBasis,s.unusedY0,s.phase,s.phaseHistory,s.waveHistory,
                   s.randomHistory,phase,historyX1})if(word< -8388608||word>8388607)return {};
    const bool random=d.waveform==0x4f549||d.waveform==0x4f55c;
    if(random&&(!context||context->noise4C000< -8388608||context->noise4C000>8388607))return {};
    const bool extended=d.waveform==0x4f4eb||d.waveform==0x4f579;
    if(extended&&(!resources||!resources->extended))return {};
    if(d.waveform!=0x4f51a&&!random&&!extended&&
       ((d.waveform!=0x4f525&&d.waveform!=0x334)||!resources))return {};
    Result result;std::optional<std::int64_t> accumulator;
    if(d.waveform==0x4f51a) {
        const bool negative=std::int64_t(phase)>2*(std::int64_t(d.contour)-0x400000);
        const std::int32_t b=negative?-0x7fffff:0x7fffff;
        result={transfer(std::int64_t(b)*unit/2),negative?0:b};
        accumulator=std::int64_t(b)*unit/2;
    } else if(d.waveform==0x4f549) {
        const auto previous=s.waveHistory;s.waveHistory=phase;s.phaseHistory=historyX1;
        if((statusY1&0x20u)&&previous>=-0x700000)s.randomHistory=context->noise4C000;
        result.bipolar=transfer(shared::detail::floorShiftI64<1>(std::int64_t(s.randomHistory)*unit));
        result.unipolar=result.bipolar;
        accumulator=shared::detail::floorShiftI64<1>(std::int64_t(s.randomHistory)*unit);
    } else if(d.waveform==0x4f55c) {
        if(statusY1&0x20u) {
            const auto previous=s.randomHistory;
            const auto next=shared::detail::floorShiftI64<1>(std::int64_t(context->noise4C000)*unit);
            s.waveHistory=previous;s.randomHistory=transfer(next);
            const auto magnitude=std::abs(next-std::int64_t(previous)*unit);
            const auto y0=transfer(shared::detail::floorShiftI64<1>(magnitude-0x400000*unit));
            s.phaseHistory=transfer(-2*std::int64_t(y0)*0x40000);
            result={previous,previous};accumulator=std::int64_t(previous)*unit;
        } else {
            const auto u=transfer(shared::detail::floorShiftI64<1>(std::int64_t(phase)*unit)+0x400000*unit);
            const auto delta=transfer((std::int64_t(s.randomHistory)-s.waveHistory)*unit);
            const auto value=transfer(std::int64_t(s.waveHistory)*unit+2*std::int64_t(delta)*u);
            result={value,value};accumulator=std::int64_t(s.waveHistory)*unit+2*std::int64_t(delta)*u;
        }
    } else if(d.waveform==0x4f579) {
        const unsigned wave=d.flags&0xffffu;
        const auto factor=d.contour?transfer(2*std::int64_t(d.contour)*unit):0x10000;
        const auto u=transfer(shared::detail::floorShiftI64<1>(std::int64_t(phase)*unit)+0x400000*unit);
        const auto warped=transfer(2*(2*std::int64_t(u)*factor-0x400000*unit));
        const auto value=resources->customSample(wave,warped);if(!value)return {};
        result={transfer(shared::detail::floorShiftI64<1>(*value)),transfer(shared::detail::floorShiftI64<1>(*value)+0x400000*unit)};
        accumulator=shared::detail::floorShiftI64<1>(*value);s.phaseHistory=historyX1;
    } else if(d.waveform==0x4f4eb) {
        const auto value=sawAtGivenPhase(phase,d.contour,resources->exponential,resources->inverse);
        if(!value)return {};
        result=*value;accumulator=value->bipolarAccumulator;s.phaseHistory=historyX1;
    } else if(d.waveform==0x334) {
        result=triangleAtGivenPhase(phase,d.contour,resources->exponential);
        accumulator=result.bipolarAccumulator;
    } else {
        // P525..52D then P1A8. P1AA LSL changes A1 only; P1AB ASR
        // halves A0, yielding the nonnegative Q23 interpolation fraction.
        const auto coordinate=std::int64_t(wrap(std::int64_t(phase)+0x400000))*128;
        const auto index=shared::detail::floorShiftI64<24>(coordinate)+64;
        const auto fraction=std::int32_t((std::uint64_t(coordinate)&0xffffffu)>>1);
        auto wave=shared::interpolateSigned24Accumulator(resources->sine[std::size_t(index)],
            resources->sine[std::size_t(index)+1],fraction);
        if(d.contour>0x400000) {
            const auto c=std::int64_t(2)*(d.contour-0x400000)*32;
            const auto ci=std::size_t(c>>24);
            const auto cf=std::int32_t((std::uint64_t(c)&0xffffffu)>>1);
            const auto coefficient=transfer(shared::interpolateSigned24Accumulator(
                resources->exponential[0x4c+ci],resources->exponential[0x4c+ci+1],cf));
            wave=std::int64_t(transfer(shiftedAccumulator(2*std::int64_t(coefficient)*transfer(wave),16)))*unit;
        } else if(d.contour<0x400000) {
            const auto first=2*std::int64_t(2*d.contour)*transfer(wave);
            const auto second=2*std::int64_t(d.contour==0?0x7fffff:0x800000-2*d.contour)*(0x400000-std::abs(std::int64_t(phase)));
            wave=shared::detail::floorShiftI64<1>(first)+second;
        }
        const auto bipolar=d.contour<0x400000?wave:shared::detail::floorShiftI64<1>(wave);
        result={transfer(bipolar),transfer(bipolar+0x400000*unit)};accumulator=bipolar;
    }
    if(d.waveform==0x4f51a||d.waveform==0x334||d.waveform==0x4f525)s.phaseHistory=historyX1;
    result.bipolarAccumulator=accumulator;return result;
}
// Existing decoded-resource boundary preserves its exact arithmetic and call
// sites. Canonical owners can supply current-word views to dispatchWith.
inline std::optional<Result> dispatch(State& s,const Descriptor& d,std::int32_t phase,
    std::uint32_t statusY1,std::int32_t historyX1,const Resources* resources,
    const SourceContext* context=nullptr) noexcept {
    return dispatchWith(s,d,phase,statusY1,historyX1,resources,context);
}
// P35C -> P305, common to LFO1/2. Caller supplies original owner cadence.
template<class ResourceView>inline std::optional<Result> serviceWith(State& state,const Descriptor& d,unsigned shift,
    const ResourceView* resources,const SourceContext* context=nullptr) noexcept {
    if(shift>7||d.clock!=0||d.contour<0||d.contour>0x7fffff||d.flags>0xffffffu)return {};
    for(auto word:{state.rateBasis,state.unusedY0,state.phase,state.phaseHistory,
                   state.waveHistory,state.randomHistory,d.rate,d.offset})
        if(word< -8388608||word>8388607)return {};
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    auto s=state;
    auto increment=2*std::int64_t(d.rate)*(std::int64_t(s.rateBasis)+s.phaseHistory);
    const bool envelope=(d.flags&0x20000u)!=0;
    if(!envelope&&increment>0x20000*unit)increment=0x20000*unit;
    // P31D/P31E are 56-bit accumulator operations before the word transfer.
    // Keep extension wrap, including an envelope source's extreme raw inputs.
    const auto raw=std::int64_t(s.phase)*unit+increment*(std::int64_t{1}<<shift);
    const auto accumulator=dsp_lab::sign_extend(std::uint64_t(raw)&0x00ffffffffffffffULL,56);
    s.phase=envelope?transfer(accumulator):wrap(shared::detail::floorShiftI64<24>(accumulator));
    const auto phase=wrap(std::int64_t(s.phase)+d.offset);
    const bool extension=!envelope&&(accumulator< -0x800000*unit||accumulator>=0x800000*unit);
    auto result=dispatchWith(s,d,phase,extension?0x20u:0u,0,resources,context);
    if(!result)return {};
    if(envelope){
        result->bipolar=result->unipolar;
        if(result->bipolarAccumulator){
            if(d.waveform==0x4f51a||(d.waveform==0x4f4eb&&d.contour<0x400000))*result->bipolarAccumulator=std::int64_t(result->unipolar)*unit;
            else if(d.waveform!=0x4f549&&d.waveform!=0x4f55c)*result->bipolarAccumulator+=0x400000*unit;
        }
    }
    state=s;return result;
}
// Preserve the decoded-resource entry and its arithmetic/call boundary.
inline std::optional<Result> service(State& state,const Descriptor& d,unsigned shift,
    const Resources* resources=nullptr,const SourceContext* context=nullptr) noexcept {
    return serviceWith(state,d,shift,resources,context);
}
// Raw part and voice sources read by P4F5A0..617. The source owner supplies
// X3 note/pitch, Xpart[-8] keyfollow input, Xpart[118] mode, X4923A jitter,
// and Yvoice[2E/30]. This API does not infer them from MIDI/UI labels.
struct Initialization {
    std::int32_t trigger=0,voiceControl=0,noteSource=0,keyfollowSource=0;
    std::int32_t partMode=0; // actual Xpart118 RAW word, not a host integer enum
    std::int32_t jitter=0;
    std::int32_t priorPhase=0,initialPhase=0,initialPhaseHistory=0;
    std::int32_t initialWaveHistory=0,initialRandomHistory=0,keyfollowDepth=0;
};
// Original waveform initialization for the unshared
// owner path (Yvoice30<=0). Positive shared-owner copying and clocked graphs
// are intentionally rejected. Returns false without changing state.
inline bool initializeUnshared(State& state,const Descriptor& d,const Initialization& c,
                               const Resources& resources,const SourceContext* context=nullptr) noexcept {
    if(c.trigger<0)return true; // P5A3 early return, including unknown waveform
    if(c.voiceControl>0 || d.clock!=0 || d.flags>0xffffffu)return false;
    for(auto word:{c.trigger,c.voiceControl,c.noteSource,c.keyfollowSource,c.partMode,c.jitter,
                   c.priorPhase,c.initialPhase,c.initialPhaseHistory,c.initialWaveHistory,
                   c.initialRandomHistory,c.keyfollowDepth})
        if(word< -8388608 || word>8388607)return false;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    State candidate=state;
    if(c.voiceControl>=0) {
        candidate.phase=c.partMode<=0x10000 || (d.flags&0x40000u)?c.initialPhase:c.priorPhase;
        candidate.phaseHistory=c.initialPhaseHistory;
        candidate.waveHistory=c.initialWaveHistory;
        candidate.randomHistory=c.initialRandomHistory;
    }
    if(d.flags&0x20000u)candidate.rateBasis=0x7fffff;
    else if(d.flags&0x40000u)candidate.rateBasis=0x80000;
    else {
        // P5CD..5D6: preserve the four original MACs and arithmetic ASR18
        // before the P1A8 table interpolation. No rounded UI-rate conversion.
        const auto product=2*std::int64_t(c.keyfollowDepth)*
            (std::int64_t(c.keyfollowSource)+2*std::int64_t(c.noteSource)-2*0x3c0000);
        const auto coordinate=0x469b0*unit+shared::detail::floorShiftI64<18>(product);
        const auto index=shared::detail::floorShiftI64<24>(coordinate)-0x4696d;
        if(index<0 || index>=109)return false;
        const auto fraction=std::int32_t((std::uint64_t(coordinate)&0xffffffu)>>1);
        auto value=shared::interpolateSigned24Accumulator(resources.exponential[std::size_t(index)],
            resources.exponential[std::size_t(index)+1],fraction);
        if(!(d.flags&0x10000u))value+=32768*std::int64_t(c.jitter);
        candidate.rateBasis=transfer(value);
    }
    if(d.flags&0x30000u)candidate.phase=-0x800000;
    if(!dispatch(candidate,d,candidate.phase,
       (std::uint32_t(c.noteSource)&0xffffffu)|((d.flags&0x30000u)?0x20u:0u),
       wrap(d.flags),&resources,context))return false;
    state=candidate;return true;
}
} // namespace virion::ti2::lfo_words

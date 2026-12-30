#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <array>
#include <cstdint>
#include <optional>
#include <istream>
#include <string>

namespace virion::ti2::voice_gain {
namespace shared=dsp_lab::runtime;
// These are ORIGINAL words, not normalized native Engine values. The caller
// supplies the private X/Y:$B43..$B45 data; no guessed equal-power pan law.
struct PanCoefficients {
    std::array<std::int32_t,3> x{},y{};
};
// Strict private-resource format emitted by extract_voice_gain_tables.py.
inline bool loadPanCoefficients(std::istream& input,PanCoefficients& output) {
    std::string magic;unsigned version=0;
    if(!(input>>magic>>version)||magic!="VIRION_TI2_VOICE_GAIN"||version!=1)return false;
    PanCoefficients value;
    for(unsigned i=0;i<3;++i)for(auto* lane:{&value.x[i],&value.y[i]}) {
        std::int64_t word=0;if(!(input>>word)||word<-8388608||word>8388607)return false;
        *lane=std::int32_t(word);
    }
    input>>std::ws;if(!input.eof())return false;
    output=value;return true;
}
struct Controls {
    std::int32_t voiceControl=0;       // Y:(r0+$30)
    std::int32_t amplitudeSource=0;    // Y:$7
    std::int32_t amplitudeVelocity=0;  // X:(r2+$23)
    std::int32_t amplitudeBase=0;      // Y:(r4+$111)
    std::int32_t fade=0;               // X:$1F86 (also new gain history)
    std::int32_t panBase=0;            // Y:(r4+$2B)
    std::int32_t panModDepth=0;        // X:(r1+$2D)
    std::int32_t panModSource=0;       // Y:$C
    std::int32_t velocity=0;           // X:(r0+$2F)
    std::int32_t panVelocityDepth=0;   // Y:(r4+$2C)
    std::int32_t panControlDepth=0;    // Y:(r4+$2D)
    std::uint32_t effectiveDirty=0;    // Y:$3A AFTER P50463
};
struct History {
    std::int32_t gain=0,left=0,right=0; // X:(r2+$24), +$25, +$26
};
struct Targets { std::int32_t left=0,right=0; }; // X:$46D01,$46D03
struct Trace {
    Targets targets;
    std::int32_t publishedAmplitudeSource=0; // X:$5413A
    std::uint32_t effectiveDirty=0;          // retained Y:$3A
    std::int32_t amplitude=0,panBeforeControl=0,pan=0,leftPan=0,rightPan=0;
};
inline bool word(std::int32_t v) noexcept {return v>=-8388608 && v<=8388607;}
inline std::int32_t transfer(std::int64_t v) noexcept {
    return shared::floorShiftClampI64x2<24,24>({v,0})[0];
}
// Runs precisely P:$B97..$BD6 after the dirty/source callbacks, once per
// original voice vector. Targets are emitted from OLD history before history
// is advanced. The ordinary (non-scaling) SR arithmetic mode is required.
// Allocation-free. Invalid input leaves history untouched.
// B99 MPYI uses its immediate-integer scaling: ABS transfer is |control|/4.
// P:$B8A..$B95 is deliberately not fabricated here: P50444 can run two passes
// with altered controls/source vectors; P50463 can alter source words and $3A.
inline std::optional<Trace> advance(const Controls& c,const PanCoefficients& p,
                                    History& history) noexcept {
    for(auto v:{c.voiceControl,c.amplitudeSource,c.amplitudeVelocity,c.amplitudeBase,
                c.fade,c.panBase,c.panModDepth,c.panModSource,c.velocity,
                c.panVelocityDepth,c.panControlDepth,history.gain,history.left,history.right})
        if(!word(v))return std::nullopt;
    for(auto v:p.x)if(!word(v))return std::nullopt;
    for(auto v:p.y)if(!word(v))return std::nullopt;
    if(c.effectiveDirty>0xffffff)return std::nullopt;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    const auto round=[](std::int64_t v){return shared::roundShiftEvenClampI64x2<23,24,
        shared::IntegerTransferBackend::portable>({v,0})[0];};
    const auto absoluteControl=c.voiceControl<0?-std::int64_t(c.voiceControl):c.voiceControl;
    const auto y0=std::int32_t(absoluteControl/4);
    auto a=std::int64_t(c.amplitudeBase)*unit+2*std::int64_t(c.amplitudeSource)*c.amplitudeVelocity;
    a-=2*std::int64_t(transfer(a))*y0;
    Trace out;
    out.publishedAmplitudeSource=c.amplitudeSource;
    out.effectiveDirty=c.effectiveDirty;
    out.amplitude=transfer(a);
    out.targets={round(std::int64_t(history.gain)*history.left),
                 round(std::int64_t(history.gain)*history.right)};
    if(c.effectiveDirty&1)out.targets={-8388608,-8388608};
    a=std::int64_t(c.panBase)*unit+4*std::int64_t(c.panModSource)*c.panModDepth+
        4*std::int64_t(c.velocity)*c.panVelocityDepth;
    const auto panBefore=transfer(a);
    // B:$BC2 is B->B, an explicit limiting transfer before the ADD/ABS.
    auto b=std::int64_t(transfer(4*std::int64_t(c.voiceControl)*c.panControlDepth))*unit;
    a+=b;
    if(b<0)b=-b;
    a+=2*std::int64_t(transfer(b))*panBefore;
    out.panBeforeControl=panBefore;
    out.pan=transfer(a);
    const bool negative=a<0;
    a=std::int64_t(p.x[0])*unit+2*std::int64_t(negative?p.x[1]:p.x[2])*out.pan;
    b=std::int64_t(p.y[0])*unit+2*std::int64_t(negative?p.y[1]:p.y[2])*out.pan;
    out.leftPan=transfer(a);out.rightPan=transfer(b);
    history={c.fade,transfer(2*std::int64_t(out.amplitude)*out.leftPan),
                          transfer(2*std::int64_t(out.amplitude)*out.rightPan)};
    return out;
}
} // namespace virion::ti2::voice_gain

namespace virion::ti2::voice_gain {
enum class SourceStatus { unchanged,ramped,invalidInput };
// P50463..50479, called only for nonzero dirty. source[] is original X:(r6)
// with exactly Y:$4856D+1 words (2..512; DO count zero is excluded). voiceLevel is X:(r0), rampControl X:(r1-$40).
// $3A becomes zero below $7F0000; otherwise source is replaced in place.
inline SourceStatus dirtySource(std::int32_t* source,unsigned frames,
                                 std::int32_t voiceLevel,std::int32_t rampControl,
                                 std::uint32_t& effectiveDirty) noexcept {
    if(!source||frames<2||frames>512||!word(voiceLevel)||!word(rampControl)||effectiveDirty>0xffffff)
        return SourceStatus::invalidInput;
    for(unsigned i=0;i<frames;++i)if(!word(source[i]))return SourceStatus::invalidInput;
    if(!effectiveDirty)return SourceStatus::unchanged;
    if(voiceLevel<0x7f0000){effectiveDirty=0;return SourceStatus::unchanged;}
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    auto a=std::int64_t(rampControl)*(unit/2);
    const auto step=transfer(a);
    auto coefficient=step;
    for(unsigned i=0;i<frames;++i) {
        const auto product=2*std::int64_t(source[i])*coefficient;
        source[i]=transfer(product);
        if(i+1<frames){a+=std::int64_t(step)*unit;coefficient=transfer(a);a=std::int64_t(coefficient)*unit;}
    }
    return SourceStatus::ramped;
}
// B8A..B95 first snapshots X:(r2+$2A) into Y:$3A and clears that voice
// dirty word. The special X:(r1+$20)==$50201 dispatch MUST be implemented by
// its source/vector owner: P50444 renders two passes with N2=$24 then $27.
inline bool requiresTwoPassSource(std::uint32_t graphPointer) noexcept {return graphPointer==0x50201;}
} // namespace virion::ti2::voice_gain

namespace virion::ti2::voice_gain {
enum class VectorStatus { applied,twoPassRequired,invalidInput };
struct VectorResult { VectorStatus status=VectorStatus::invalidInput;Trace trace{}; };
// Connected ordinary B8A..BD6: snapshot/clear voice dirty, callback source
// edit, then old-target emission/new-history update. The source/filter owner
// must pass ORIGINAL X source words before a floating multiply or voice sum.
// graphPointer is X:(r1+$20). The distinct P50444 graph is returned explicitly
// before mutation; its owner must dispatch two separately accumulated passes.
inline VectorResult processVector(Controls controls,const PanCoefficients& pan,
                                  History& history,std::int32_t* source,unsigned frames,
                                  std::int32_t voiceLevel,std::int32_t rampControl,
                                  std::uint32_t graphPointer,std::uint32_t& voiceDirty) noexcept {
    if(graphPointer>0xffffff)return {};
    if(requiresTwoPassSource(graphPointer))return {VectorStatus::twoPassRequired,{}};
    if(!source||frames<2||frames>512||!word(voiceLevel)||!word(rampControl)||voiceDirty>0xffffff)return {};
    for(unsigned i=0;i<frames;++i)if(!word(source[i]))return {};
    controls.effectiveDirty=voiceDirty;
    auto checkedHistory=history;
    if(!advance(controls,pan,checkedHistory))return {};
    voiceDirty=0;
    dirtySource(source,frames,voiceLevel,rampControl,controls.effectiveDirty);
    return {VectorStatus::applied,*advance(controls,pan,history)};
}
} // namespace virion::ti2::voice_gain

#pragma once
#include "ti2_voice_gain.hpp"
#include "ti2_insert_bus.hpp"

namespace virion::ti2::voice_gain {
// Original P50444, entered through B8A for raw53=3 (Split). The source/filter
// owner supplies original X/Y vectors, already positioned at this partition.
// History groups are Xvoice24..26 and Xvoice27..29, respectively.
struct TwoPassHistory { std::array<History,2> pass{}; };
struct TwoPassResult {
    VectorStatus status=VectorStatus::invalidInput;
    std::array<Trace,2> pass{};
    // X46D01/03 after each B93 mixer; distinct from the pre-mixer Trace targets.
    std::array<Targets,2> mixedTargets{};
};
// No native gains, pan guesses, scheduling or allocation. Both passes write the
// same rings in original order. The Y vector is unchanged; X ends as dirty-
// processed Y. Dirty Y3A persists between passes, while voiceDirty clears once.
// controls is preserved (including Yvoice30), just as P50460 restores it.
// Source arrays, histories and the two rings must occupy distinct storage.
inline TwoPassResult processTwoPass(const Controls& controls,const PanCoefficients& pan,
        TwoPassHistory& history,std::int32_t* sourceX,const std::int32_t* sourceY,
        unsigned frames,std::int32_t voiceLevel,std::int32_t rampControl,
        std::uint32_t& voiceDirty,insert_bus::Ring& left,insert_bus::Ring& right,
        std::size_t ringOffset,unsigned gainShift) noexcept {
    TwoPassResult result;
    if(!sourceX||!sourceY||sourceX==sourceY||&left==&right||frames<2||frames>512||
       ringOffset>=insert_bus::ringFrames||gainShift>9||voiceDirty>0xffffff||
       !word(voiceLevel)||!word(rampControl)||!word(controls.voiceControl))return result;
    for(unsigned i=0;i<frames;++i)if(!word(sourceX[i])||!word(sourceY[i])||
        !word(left[(ringOffset+i)%insert_bus::ringFrames])||
        !word(right[(ringOffset+i)%insert_bus::ringFrames]))return result;
    auto c=controls;c.effectiveDirty=voiceDirty;
    // Validate every input before publishing any mutation, including pass two.
    for(unsigned pass=0;pass<2;++pass) {
        auto checked=history.pass[pass];c.voiceControl=pass?-8388608:8388607;
        if(!advance(c,pan,checked))return result;
    }
    voiceDirty=0;
    for(unsigned pass=0;pass<2;++pass) {
        c.voiceControl=pass?-8388608:8388607;
        if(pass)for(unsigned i=0;i<frames;++i)sourceX[i]=sourceY[i];
        dirtySource(sourceX,frames,voiceLevel,rampControl,c.effectiveDirty);
        result.pass[pass]=*advance(c,pan,history.pass[pass]);
        // P10E1 reads NEW X:(R2) left/right, whereas P10E5 reads the OLD
        // gain*pan target emitted to X46D01/03 by BAE/BB0. There is no separate
        // persistent mixer history on this path: BAE/BB0 overwrite it each call.
        insert_bus::VoiceHistory l{result.pass[pass].targets.left};
        insert_bus::VoiceHistory r{result.pass[pass].targets.right};
        insert_bus::accumulateVoice(left,ringOffset,sourceX,frames,
            history.pass[pass].left,c.fade,gainShift,l);
        insert_bus::accumulateVoice(right,ringOffset,sourceX,frames,
            history.pass[pass].right,c.fade,gainShift,r);
        result.mixedTargets[pass]={l.previousTarget,r.previousTarget};
    }
    result.status=VectorStatus::applied;return result;
}
} // namespace virion::ti2::voice_gain

namespace virion::ti2::voice_gain {
struct BusVectorResult {
    VectorStatus status=VectorStatus::invalidInput;
    Trace trace{};
    Targets mixedTargets{};
};
// Connected ordinary B8A..BFA, superseding the earlier report's bus seam.
// The producer History is the only persistent gain state. Old gain*pan seeds
// the bus interpolation; NEW amplitude*pan is the target before the fade read.
inline BusVectorResult processAndAccumulate(const Controls& controls,const PanCoefficients& pan,
        History& history,std::int32_t* source,unsigned frames,
        std::int32_t voiceLevel,std::int32_t rampControl,std::uint32_t graphPointer,
        std::uint32_t& voiceDirty,insert_bus::Ring& left,insert_bus::Ring& right,
        std::size_t ringOffset,unsigned gainShift) noexcept {
    BusVectorResult result;
    if(graphPointer>0xffffff)return result;
    if(requiresTwoPassSource(graphPointer)){result.status=VectorStatus::twoPassRequired;return result;}
    if(!source||&left==&right||frames<2||frames>512||ringOffset>=insert_bus::ringFrames||gainShift>9||
       !word(voiceLevel)||!word(rampControl)||voiceDirty>0xffffff)return result;
    for(unsigned i=0;i<frames;++i)if(!word(source[i])||
        !word(left[(ringOffset+i)%insert_bus::ringFrames])||
        !word(right[(ringOffset+i)%insert_bus::ringFrames]))return result;
    auto checked=history;auto c=controls;c.effectiveDirty=voiceDirty;
    if(!advance(c,pan,checked))return result;
    const auto produced=processVector(controls,pan,history,source,frames,voiceLevel,rampControl,graphPointer,voiceDirty);
    result.status=produced.status;result.trace=produced.trace;
    insert_bus::VoiceHistory l{produced.trace.targets.left},r{produced.trace.targets.right};
    insert_bus::accumulateVoice(left,ringOffset,source,frames,history.left,controls.fade,gainShift,l);
    insert_bus::accumulateVoice(right,ringOffset,source,frames,history.right,controls.fade,gainShift,r);
    result.mixedTargets={l.previousTarget,r.previousTarget};return result;
}
} // namespace virion::ti2::voice_gain

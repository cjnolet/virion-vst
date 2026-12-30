#pragma once
#include "ti2_voice_work_owner.hpp"
#include <algorithm>

namespace virion::ti2::voice_admission {
using voice_work::Word;
using voice_work::word24;
// These are original words, not host CPU percentages, frame offsets or native
// voice counts. Resource-specific cost must come from the executing program.
struct Budget {
    Word programState=0;       // X1F3B, Q16
    Word load=0;               // X55248, Q16
    Word timestamp=0;          // X54145 <- X55868, Q16 service time
    Word epoch=0;              // X55865
    Word span=64;              // Y2A, integer samples
    Word pending=0;            // X54141, integer
    Word busy=0;               // X548D8, Q16
    Word cost=0;               // X1F5B, Q16
    Word governor=0;           // X548D4, Q16
    Word rebuilding=0;         // X54144
    Word retired=0;            // X54142, integer
    Word background=0;         // X545FC, Q16
    Word target=0;             // X548CF, Q16
    Word extra=0;              // X548DB, Q16
    Word baseRing=0;           // X1F52, integer
};
enum class Placement { immediate, delayed, pending };
struct Decision {
    Placement placement=Placement::pending;
    Word ring=0;                // X1F89: pending carries TIME, not ring index
    Word previous=0x70000;      // X1F7F
    Word elapsed=0;             // Y34, only written after early gates
    bool writesElapsed=false;
};
inline bool valid(const Budget& b) noexcept {
    for(auto v:{b.programState,b.load,b.timestamp,b.epoch,b.pending,b.busy,
                b.cost,b.governor,b.rebuilding,b.retired,b.background,b.target,b.extra})
        if(v< -0x800000 || v>0x7fffff)return false;
    // Keep the original single-subtraction ring reduction's actual domain.
    return (b.span==64||b.span==128||b.span==256||b.span==512) &&
        b.baseRing>=0 && b.baseRing<1536 && b.cost>=0 && b.cost<=0x7fffff &&
        b.retired>=0 && b.retired<=127;
}
inline std::int64_t asr(std::int64_t n,unsigned shift) noexcept {
    const auto scale=std::int64_t{1}<<shift;
    return n>=0?n/scale:-((-n+scale-1)/scale);
}
// P546A7..546F5, P5476A..5478E, P54796..547AA. No fitted deadline,
// PRNG, host-frame clock, heuristic steal or capacity limit is introduced.
inline std::optional<Decision> decide(const Budget& b) noexcept {
    if(!valid(b))return std::nullopt;
    Decision result;result.ring=b.timestamp;
    if(b.programState>=0x80000 || b.load>0x7f0000)return result;
    result.elapsed=Word(asr(word24(std::int64_t(b.timestamp)-b.epoch),10));
    result.writesElapsed=true;
    if(result.elapsed>=b.span) {
        result.elapsed=std::min<Word>(result.elapsed,1023);
        result.placement=Placement::delayed;result.previous=0x60000;
        result.ring=b.baseRing+result.elapsed;
    } else {
        if(b.pending>0)return result;
        const auto combined=std::int64_t(b.busy)*8+std::min<Word>(b.cost,0x2a0000);
        const auto integerHalf=asr(combined,1);
        // B retains .5 through ASR; B->X1 truncates only the added copies.
        auto burdenQuarter=combined*2+integerHalf*4;
        if(std::int64_t(b.rebuilding)+(b.governor<0x300000?0x300000:0))burdenQuarter+=integerHalf*4;
        // P546D6..6D9 retains the product fraction through the additions.
        // A stores frac(2*cost*retired)<<21, then B adds A. Divide only
        // when comparing the final accumulator against the Q16 threshold.
        auto available=std::max<std::int64_t>(std::int64_t(b.load)-b.background,b.target)-0x400000;
        if(available>0)available*=2;
        available+=0x400000;
        if((available+b.extra)*4+burdenQuarter+std::int64_t(b.cost)*b.retired>=std::int64_t(0x7f0000)*4)return result;
        result.placement=Placement::immediate;result.previous=0x50000;
        result.ring=b.baseRing+std::max<Word>(result.elapsed,0);
    }
    if(result.ring>=1536)result.ring-=1536;
    return result;
}
// Original service epoch advances by 1 Q16 tick, not by host frames or Y2A.
inline void advanceEpoch(Word& epoch) noexcept {epoch=word24(std::int64_t(epoch)+0x10000);}
// P55895..558AD: transport must have a complete timestamped group before
// asking. Positive remaining distance defers the entire MIDI group. Busy
// receiver/overflow flags also defer it; they never discard or reorder it.
inline bool eventGroupReady(Word timestamp,Word epoch,Word lookahead,
                            Word blocked,Word receiverBusy) noexcept {
    // ASR retains the accumulator fraction through SUB/CMP. A timestamp
    // even one sub-frame unit beyond the lookahead boundary must defer.
    return word24(std::int64_t(timestamp)-epoch)<=std::int64_t(lookahead)*1024 &&
        blocked<=0 && receiverBusy==0;
}
// P558CF..558DA maintains request ordering after each service. An old/equal
// request timestamp becomes epoch-1tick; a future timestamp is preserved.
inline Word finishRequestTime(Word timestamp,Word epoch) noexcept {
    return word24(std::int64_t(timestamp)-epoch)>0?timestamp:
        word24(std::int64_t(epoch)-0x10000);
}
// P54453..456 tests signed activity before its magnitude comparison.
inline bool retiresInVisit(Word activity,Word threshold) noexcept {
    return activity>=0 && threshold>activity;
}
// P544EE..5451C selection only. Work order is the actual global next chain
// (saved +6), not native allocation order. First low positive activity switches
// the rest of this scan permanently to activity comparisons at P5450E.
struct Candidate { Word identity=0,state=0,activity=0,partPriority=0; };
inline std::optional<Word> selectSteal(const Candidate* chain,std::size_t count,
                                     Word originalY17) noexcept {
    Word priority=originalY17,activity=originalY17;
    std::optional<Word> selected;
    bool activityOnly=false;
    for(std::size_t i=0;i<count;++i) {
        const auto& c=chain[i];if(c.state==0x10000)continue;
        if(!activityOnly && !(c.activity>0 && c.activity<0x100000)) {
            const auto rank=std::int64_t(c.state)+c.partPriority;
            if(rank<=priority){priority=Word(rank);selected=c.identity;}
        } else {
            activityOnly=true;
            if(c.activity>=0 && c.activity<=activity){activity=c.activity;selected=c.identity;}
        }
    }
    return selected;
}
// P54464..46D: signed activity is the faded graph peak, negative if its
// magnitude grew. Compare full product before truncating the stored word.
inline Word nextActivity(Word fade,Word graphPeak,Word previous) noexcept {
    const auto product=std::int64_t(fade)*graphPeak;
    const auto magnitude=product>=0?product:-product;
    const auto old=previous>=0?std::int64_t(previous):-std::int64_t(previous);
    return word24(asr(magnitude>old*0x800000?-magnitude:magnitude,23));
}
// P546F5..546FE / P54770..54779: graph cost accounting with original
// X548D5 coefficient. The first add retains its fraction through the MAC.
inline Word addGraphCost(Word accumulator,Word cost,Word originalX548D5) noexcept {
    const auto eighth=asr(cost,3);
    return word24(asr(std::int64_t(accumulator)*0x1000000+std::int64_t(cost)*0x200000+
        2*eighth*originalX548D5,24));
}
// P5CCDB activation resource, and P52F8A singleton Yphysical2E resource.
// Both actual routines cycle 16 PRIVATE words; neither invents a PRNG.
// Cursor is the original pointer's offset from its corresponding first word.
inline std::optional<Word> activationWord(const std::array<Word,16>& resource,
                                         unsigned& cursor) noexcept {
    if(cursor>16)return std::nullopt;
    if(cursor==16)cursor=0;
    return resource[cursor++];
}
inline std::optional<Word> singletonNoteWord(Word originalPartX0F,
        const std::array<Word,16>& resource,unsigned& cursor) noexcept {
    if(originalPartX0F)return originalPartX0F;
    return activationWord(resource,cursor);
}
// P53419..429 high-water metadata. Boot values belong to the original boot
// owner; the first admission at $50 deliberately does not increment count.
struct PhysicalScan {
    Word lastAddress=0,count=0;
    void admitted(std::size_t physical) noexcept {
        const auto address=voice_work::PhysicalPool::address(physical);
        if(address<lastAddress || address==0x50)return;
        if(count+1>55)return;
        lastAddress=address;++count;
    }
};
} // namespace virion::ti2::voice_admission

#pragma once
#include "ti2_musical_clock.hpp"
#include <dsp_lab/runtime_integer.hpp>

namespace virion::ti2_control_smooth {
// P54AB3/4/5, X54143/4, Y2A/B, X5413B, X54A2C/D. Storage
// initialization is not an asserted device boot or host transport reset.
struct GraphClockState {
    std::int32_t achieved=0,requested=0,previousOwners=0;
    std::int32_t changed=0,cooldown=0;
    std::int32_t span=64,exponent=6,target=1536;
    std::int32_t load=-1,previousLoad=-1;
};
inline bool validGraphClock(const GraphClockState& s) noexcept {
    return s.exponent>=6 && s.exponent<=9 && s.span==(1<<s.exponent) &&
        s.achieved>=0 && s.achieved<=3 && s.requested>=0 && s.requested<=3 &&
        s.cooldown>=-65536 && s.cooldown<=0x7fffff;
}
// P54AB6, specialized to the five actual P54A7B table ordinates. The
// coordinate is Q16 graph load, not percent CPU measured by the native host.
inline bool graphClockLoad(GraphClockState& s,std::int32_t coordinate,
                           std::int32_t owners,std::int32_t rebuilding) noexcept {
    if(!validGraphClock(s) || coordinate<0 || coordinate>0x400000 ||
       owners<0 || owners>0x7fffff || rebuilding<0 || rebuilding>0x7fffff)return false;
    if(coordinate==s.previousLoad)return true;
    s.load=coordinate;
    // P54A59's first entry is a no-op at zero.
    if(coordinate){
        const auto increment=coordinate<=0x120000?0:coordinate<=0x1d0000?1:
                             coordinate<=0x280000?2:3;
        const auto oldOwners=s.previousOwners;s.previousOwners=owners;
        if(!oldOwners || rebuilding){s.achieved=increment;s.exponent=6+increment;s.span=1<<s.exponent;}
        else {
            s.requested=increment;
            if(6+increment<s.exponent){s.exponent=6+increment;s.span=1<<s.exponent;
                s.achieved=increment;s.changed=0;s.cooldown=0;}
            else if(6+increment>s.exponent && !s.cooldown)s.cooldown=-65536;
        }
    }
    // P54B1E runs after the first load-table event, even if that event was
    // a no-op. Fractional MAC/MACR round only after the combined products.
    const auto ordinate=std::min<std::int64_t>(std::max<std::int64_t>(coordinate-0x100000,0)*4,0x7fffff);
    const auto accumulator=std::int64_t(192)*0x1000000+ordinate*2688;
    auto target=dsp_lab::runtime::roundShiftEvenClampI64x2<24,24>({accumulator,0})[0];
    target=std::max(target,s.span*2);
    s.target=s.cooldown?1536:target;
    s.previousLoad=coordinate;return true;
}
// P54149 -> P54AE2: once at the END of the 64-frame global service.
// The graph-busy word is X548D8. It blocks span growth, not cooldown aging.
inline bool finishGraphClockService(GraphClockState& s,std::int32_t busy) noexcept {
    if(!validGraphClock(s) || busy< -0x800000 || busy>0x7fffff)return false;
    if(!s.cooldown)return true;
    if(s.cooldown>0){
        if(--s.cooldown)return true;
        if(s.achieved>=s.requested){s.changed=0;return true;}
    }
    if(busy)return true;
    if(s.exponent==9)return false;
    s.changed=1;++s.achieved;++s.exponent;
    const auto oldSpan=s.span;s.span*=2;s.cooldown=oldSpan/64;
    return true;
}
struct GraphMusicalClock {
    GraphClockState graph;
    MusicalPhaseState phase;
    MusicalProducerState producer;
    std::int32_t scale=0;
};
// The caller supplies a genuine global-service boundary (Y28/29=64/6),
// independent of callback partitioning and absolute host frame zero. The
// callback performs intervening original services, including load changes.
// Clock -> scale -> other services -> graph aging is P53842/46/55 order.
// Primary reset clearing belongs to the actual musical consumer, not here.
template<class Intervening>
std::optional<MusicalClockWords> serviceGraphMusicalClock(
    GraphMusicalClock& state,std::int32_t unit,std::int32_t transport,
    std::int32_t busy,Intervening&& intervening) noexcept {
    auto next=state;
    if(!validGraphClock(next.graph))return std::nullopt;
    const auto words=advanceAndProduceMusicalClock(next.phase,next.producer,next.scale,unit,transport);
    const auto scale=nextMusicalScale(next.scale,next.graph.target,next.graph.span);
    if(!words || !scale)return std::nullopt;
    next.scale=*scale;
    if(!intervening(next,*words) || !finishGraphClockService(next.graph,busy))return std::nullopt;
    state=next;return words;
}
} // namespace virion::ti2_control_smooth

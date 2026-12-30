#pragma once
#include "ti2_voice_admission.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <optional>

namespace virion::ti2::graph_budget {
using Word=std::int32_t;
constexpr std::int64_t one=0x1000000;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
inline Word transfer(std::int64_t accumulator)noexcept {
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({accumulator,0})[0];
}
// Retain the combined MAC accumulator until its ORIGINAL store/operand move.
inline std::int64_t slew(Word prior,Word target,Word coefficient)noexcept {
    return std::int64_t(prior)*one+std::int64_t(target-prior)*coefficient*2;
}
// Actual original X548CE..DD and scheduler scalar fields. Value initialization
// is C++ storage initialization, not an asserted original boot snapshot.
struct State {
    Word net=0,target=0,base=0,rise=0,filtered=0,total=0,governor=0,limit=0;
    Word busy=0,reconstruct=0,retired=0,extra=0,previousCost=0,cost=0;
    Word workLimit=0,cursor=0,mode=0;
    Word fastCoefficient=0,slowCoefficient=0;
    bool valid()const noexcept {
        for(auto v:{net,target,base,rise,filtered,total,governor,limit,busy,reconstruct,
                    retired,extra,previousCost,cost,workLimit,cursor,mode,
                    fastCoefficient,slowCoefficient})if(!word(v))return false;
        return fastCoefficient>=0&&slowCoefficient>=0;
    }
};
// P55267 is an audio-ring observation, not elapsed native CPU time. The
// returned accumulator may exceed signed24 even though its saved peak cannot.
struct RingMeter {
    Word peak55249=0;
    std::optional<std::int64_t> observe(unsigned originalR7,Word read55247,Word bank5524A)noexcept {
        if(!word(peak55249)||originalR7>0xfffff||read55247<0x4a000||read55247>=0x4c000||bank5524A<0||bank5524A>0x7fff)return std::nullopt;
        auto distance=std::int64_t(originalR7)-std::int64_t(bank5524A)*32-read55247-0x800;
        if(distance<0)distance+=0x2000;
        if(distance<0||distance>=0x2000)return std::nullopt;
        const auto raw=std::max<std::int64_t>((distance/8)*0x4000,peak55249);
        peak55249=transfer(raw*one);return raw;
    }
    // P55284 advances the original reader by one2048-word epoch and resets
    // the peak. This is separate from host callback length and voice span.
    bool advance(Word& originalRead)noexcept {
        if(originalRead<0x4a000||originalRead>=0x4c000)return false;
        originalRead+=0x800;if(originalRead>=0x4c000)originalRead-=0x2000;
        peak55249=0;return true;
    }
};
struct Inputs {Word measuredLoad=0,background=0;std::int64_t meterAtService=0;Word programHead=0;};
// P548FA..54913. P55267's actual ring observation supplies meterAtService;
// the first load is the independently retained X55248 snapshot.
inline bool begin(State& state,const Inputs& in)noexcept {
    if(!state.valid())return false;
    for(auto v:{in.measuredLoad,in.background,in.programHead})if(!word(v))return false;
    if(in.meterAtService< -8388608||in.meterAtService>0xffc000)return false;
    auto next=state;
    const auto net=std::int64_t(in.measuredLoad)-in.background;
    next.net=transfer(net*one);
    const auto excess=std::max<std::int64_t>(std::int64_t(next.net)-0x400000,0);
    const auto target=transfer((std::int64_t(in.meterAtService)-excess)*one);
    next.filtered=next.total=transfer(slew(next.filtered,target,next.slowCoefficient));
    state=next;return true;
}
// P5491A..5495A. The result selects the actual original continuation. A load
// callback MUST execute between this step and tail/high as indicated; it may
// alter X54144, graph spans and quality controls outside this scalar owner.
struct LowResult {bool applied=false,loadChanged=false,continueHigh=false;Word load=0,targetBeforeLoad=0;};
inline LowResult low(State& state,Word programHead)noexcept {
    if(!state.valid()||!word(programHead)||state.governor>=0x300000)return {};
    auto next=state;next.workLimit=0x100; // long literal256, not shortQ16#1
    if(next.cursor<0)next.cursor=programHead;
    const auto target=std::min(next.net,Word(0x400000));
    next.target=transfer(slew(next.target,target,next.fastCoefficient)+
        (std::int64_t(next.busy)+next.extra)*one);
    const auto beforeLoad=next.target;
    const auto candidate=std::int64_t(next.base)+next.busy+next.extra;
    if(candidate<0x300000) {
        const auto rawTarget=transfer(candidate*one);
        next.governor=transfer(std::max(candidate*one,slew(next.governor,rawTarget,next.slowCoefficient)));
        state=next;return {true,true,false,next.governor,beforeLoad};
    }
    next.governor=0x400000;
    next.target=transfer((std::int64_t(next.base)+0x80000)*one);
    state=next;return {true,true,true,0x400000,beforeLoad};
}
// P5495C..54990. The returned wide pressure must not be reconstructed from
// stored X548CF: the first steal test still observes smoothing fractions.
inline std::optional<std::int64_t> high(State& state)noexcept {
    if(!state.valid())return std::nullopt;
    auto next=state;next.workLimit=0x10000;next.cursor=-0x10000;
    const auto delta=transfer((std::int64_t(next.target)-next.base)*one);
    next.rise=transfer(std::max<std::int64_t>(0,slew(next.rise,delta,next.slowCoefficient)));
    const auto difference=std::int64_t(next.net)-0x400000;
    const auto positive=transfer(std::max<std::int64_t>(difference,0)*one);
    auto modified=std::min<std::int64_t>(difference,0)*one+0x400000LL*one;
    modified+=std::int64_t(positive)*positive/2; // MPY fractional, ASR2
    auto accumulator=slew(next.target,transfer(modified),next.fastCoefficient);
    if(next.base>0x410000)accumulator=std::int64_t(next.base)*one;
    next.target=transfer(accumulator);
    accumulator+=(std::int64_t(next.busy)+next.extra-next.reconstruct-next.retired)*one;
    state=next;return accumulator;
}
// P54988..549A4. On actual successful P544EE retirement, use its UPDATED
// accounting fields and stored target for the next pressure test. No native
// voice-count heuristic or fake successful retirement is introduced here.
inline std::optional<std::int64_t> pressureAfterSteal(const State& state)noexcept {
    if(!state.valid())return std::nullopt;
    return (std::int64_t(state.target)+state.busy+state.extra-state.reconstruct-state.retired)*one;
}
inline bool finishHigh(State& state,std::int64_t originalPressure)noexcept {
    if(!state.valid()||originalPressure<-(std::int64_t{1}<<55)||originalPressure>=(std::int64_t{1}<<55))return false;
    const auto target=transfer(originalPressure);
    state.target=target;
    state.governor=transfer(std::max(originalPressure,slew(state.governor,target,state.slowCoefficient)));
    return true;
}
// P549E7: one reset per actual graph accounting pass, not a host reset.
inline bool resetAccounting(State& state)noexcept {
    if(!state.valid())return false;
    state.busy=state.reconstruct=state.extra=0;state.base=state.total;
    state.previousCost=state.cost;state.cost=0;return true;
}
// Original P54A02..54A17 before its separate divider/output routine. The
// caller supplies current saved graph fields, not native active voice count.
inline bool accountProgram(State& state,Word currentCost,Word fallbackCost,
        Word multiplicity,Word firstCost,Word secondCost)noexcept {
    if(!state.valid())return false;
    for(auto v:{currentCost,fallbackCost,multiplicity,firstCost,secondCost})if(!word(v))return false;
    if(state.governor>=0x300000)currentCost=fallbackCost;
    // Fractional MPY followed by ASL20: valid original integer multiplicity
    // makes its factor 2^21 before the final accumulator transfer.
    const auto product=std::int64_t(multiplicity)*currentCost;
    if(product> (std::int64_t{1}<<34)-1 || product<-(std::int64_t{1}<<34))return false;
    const auto scaled=product*0x200000;
    const auto fixed=(std::int64_t(firstCost)+secondCost)*one;
    const auto combined=std::int64_t(state.total)*one+scaled+fixed;
    state.total=transfer(dsp_lab::sign_extend(std::uint64_t(combined)&((std::uint64_t{1}<<56)-1),56));
    state.cost=transfer(std::int64_t(state.cost)*one+fixed);return true;
}
// P549A6..549E4. The nine Y548E1..E9 words are private original resources.
// Return whether original P56268 must be called with A=0 at the marked site;
// its consumer (and other graph-load dispatches) remains separately owned.
struct TailResult {bool applied=false,qualityRequest=false;};
inline TailResult beginTail(State& state,const std::array<Word,9>& table)noexcept {
    if(!state.valid()||state.net<0)return {};
    for(auto v:table)if(!word(v))return {};
    const auto coordinate=std::uint64_t(state.net)*16;
    const auto index=unsigned(coordinate>>24);if(index>=8)return {};
    const auto fraction=Word((coordinate&0xffffffu)>>1);
    auto next=state;
    next.limit=transfer(dsp_lab::runtime::interpolateSigned24Accumulator(table[index],table[index+1],fraction));
    if(next.busy>0)next.limit=transfer(std::max<std::int64_t>(next.limit,
        std::int64_t(next.base)+std::int64_t(next.busy)*8+next.extra)*one);
    const auto quality=next.target>=0x3c0000;
    state=next;return {true,quality};
}
inline bool finishTail(State& state,Word cooldown)noexcept {
    if(!state.valid()||!word(cooldown))return false;
    auto next=state;
    auto mode=std::int64_t(next.mode)*one;
    while(mode>0x10000LL*one||mode< -0x10000LL*one)
        mode=voice_admission::asr(mode,1);
    next.mode=transfer(mode);
    if(next.net>0x700000||cooldown)next.mode=-0x800000;
    if(next.mode==-0x800000)next.limit=0x400000;
    next.retired=0;state=next;return true;
}
inline TailResult tail(State& state,Word cooldown,const std::array<Word,9>& table)noexcept {
    auto next=state;const auto result=beginTail(next,table);
    if(!result.applied||!finishTail(next,cooldown))return {};
    state=next;return result;
}
// Domain-specific composition. Hooks are REAL original owners, not optional
// success stubs: load executes P54A35, steal executes P544EE's effects and
// returns its original nonzero result, quality executes P56268(A=0). Failure
// is explicit. This template supplies no fake graph, retirement or clock.
template<class OriginalOwners> bool service(State& state,const Inputs& in,
        const std::array<Word,9>& table,OriginalOwners& owners)noexcept {
    if(!begin(state,in))return false;
    bool goHigh=state.governor>=0x300000;
    if(!goHigh) {
        const auto result=low(state,in.programHead);if(!result.applied)return false;
        // P54953 load dispatch precedes P54955's target=base+8 store.
        if(result.continueHigh)state.target=result.targetBeforeLoad;
        if(!owners.load(result.load))return false;
        if(result.continueHigh)state.target=transfer((std::int64_t(state.base)+0x80000)*one);
        goHigh=result.continueHigh;
    }
    if(goHigh) {
        auto pressure=high(state);if(!pressure)return false;
        while(*pressure>=0x400000LL*one) {
            const auto changed=owners.steal(state);if(!changed)return false;
            if(!*changed){pressure=std::int64_t(state.target)*one;break;}
            pressure=pressureAfterSteal(state);if(!pressure)return false;
        }
        if(!finishHigh(state,*pressure))return false;
        if(!owners.load(state.governor))return false;
    }
    const auto done=beginTail(state,table);if(!done.applied)return false;
    if(done.qualityRequest&&!owners.qualityZero())return false;
    return finishTail(state,owners.cooldown());
}
// Executable original owner: observes genuine ring coordinates, retains the
// measured-load snapshot, runs the governor and exports its actual admission
// words. Instantiating this requires the real graph/retirement owners above;
// no default backend supplies success, empty graphs or invented retirement.
struct Startup {
    State state;
    RingMeter meter;
    Word originalRead55247=0,originalBank5524A=0,measuredLoad55248=0;
    std::array<Word,9> thresholdTable{};
};
template<class OriginalOwners> class SingleOwner final {
public:
    SingleOwner(Startup original,OriginalOwners& owners):original_(original),owners_(owners) {}
    bool serviceAtGlobalBoundary(unsigned originalR7,Word background545FC,Word programHead54131)noexcept {
        auto meter=original_.meter;
        const auto reading=meter.observe(originalR7,original_.originalRead55247,original_.originalBank5524A);
        if(!reading)return false;
        original_.meter=meter;
        return service(original_.state,Inputs{original_.measuredLoad55248,background545FC,*reading,programHead54131},original_.thresholdTable,owners_);
    }
    // Original P53865/67, before background accounting reset P5386D. Other
    // P53869/6B services remain between these operations at their real phase.
    bool recordBackgroundLoad(unsigned originalR7)noexcept {
        const auto reading=original_.meter.observe(originalR7,original_.originalRead55247,original_.originalBank5524A);
        if(!reading)return false;
        original_.measuredLoad55248=transfer(*reading*one);return true;
    }
    bool beginAccountingPass()noexcept{return resetAccounting(original_.state);}
    bool advanceReaderEpoch()noexcept{return original_.meter.advance(original_.originalRead55247);}
    // Original event time, per-program cost/base ring and source clocks are
    // already owned by the caller. Only the genuine scalar dynamic inputs
    // are refreshed here; retiredCount is X54142, NOT cost word X548DA.
    bool refreshAdmission(voice_admission::Budget& budget,Word background545FC,
            Word retiredCount54142,Word actualSpan,Word actualCooldown)const noexcept {
        auto next=budget;next.load=original_.measuredLoad55248;next.background=background545FC;
        next.busy=original_.state.busy;next.governor=original_.state.governor;
        next.target=original_.state.target;next.extra=original_.state.extra;
        next.retired=retiredCount54142;next.span=actualSpan;next.rebuilding=actualCooldown;
        if(!voice_admission::valid(next))return false;
        budget=next;return true;
    }
    const Startup& snapshot()const noexcept{return original_;}
    State& accounting()noexcept{return original_.state;}
private:
    Startup original_;OriginalOwners& owners_;
};
} // namespace virion::ti2::graph_budget

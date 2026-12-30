#pragma once
#include "ti2_control_smooth.hpp"

namespace virion::ti2_control_smooth {

// Original P530C4/P530F5 graph layout. These integer words describe a TI2
// processing graph, not a host callback size or a guessed millisecond clock.
// Y4856B..Y48570 and M6 are retained explicitly for differential inspection.
struct BlockLayout {
    unsigned controlShift=0, spanFrames=0, spanMask=0, halfSpan=0;
    unsigned spanExponent=0, extraSpans=0, totalMask=0;
};

// TI2's supported ordinary-consumer shift domain is0..8. The original graph
// limits its span exponent to at least2. Invalid layouts return no value;
// callers must not replace them with an arbitrary smoothing duration.
inline std::optional<BlockLayout> partBlockLayout(unsigned totalFrames,
                                                 unsigned totalExponent,
                                                 unsigned maximumSpanExponent) noexcept {
    if(totalExponent<2 || totalExponent>10 || maximumSpanExponent<2 ||
       maximumSpanExponent>10 || totalFrames!=(1u<<totalExponent))return std::nullopt;
    const auto exponent=std::min(totalExponent,maximumSpanExponent);
    const auto span=1u<<exponent;
    return BlockLayout{exponent-2,span,span-1,span/2,exponent,
                       totalFrames/span-1,totalFrames-1};
}

// P530F5 takes the unpartitioned Y28/Y29 graph pair. The qualified TI2 loader
// initializes that pair to64frames/exponent6; setup P56328 writes shift4
// before the global primary service. This function still checks explicit
// graph coordinates and does not derive a graph from the host block size.
inline std::optional<BlockLayout> globalBlockLayout(unsigned frames,
                                                   unsigned exponent) noexcept {
    return partBlockLayout(frames,exponent,exponent);
}

// P51A80 clears the primary-work marker; each actual ordinary callback sets
// it again (even when that callback retires its record). Return that boolean,
// not an after-the-service scan for active records. A missing result indicates
// an invalid graph. Quantised musical and note services are distinct calls.
template<class Apply>
std::optional<bool> primaryService(Controller& primary,BlockLayout graph,
                                  Apply&& apply) noexcept {
    const auto checked=globalBlockLayout(graph.spanFrames,graph.spanExponent);
    if(!checked || graph.extraSpans || graph.totalMask!=graph.spanMask ||
       graph.controlShift!=checked->controlShift || graph.spanMask!=checked->spanMask ||
       graph.halfSpan!=checked->halfSpan)return std::nullopt;
    bool worked=false;
    primary.ordinaryTick(graph.controlShift,[&](unsigned receiver,std::int32_t value){
        worked=true;apply(receiver,value);
    });
    return worked;
}

struct MusicalClockWords {
    std::int32_t pulse=0,primaryReset=0,secondaryReset=0;
};

// P51A93..P51AA7 admits a service when the signed pulse+primary-reset sum
// is nonzero, then applies either reset. Preserve cancellation rather than
// treating arbitrary raw words as a boolean OR. This consumes original clock
// words; generating them from tempo/transport remains the clock producer's job.
template<class Apply>
bool musicalService(Controller& primary,MusicalClockWords clock,
                    Apply&& apply) noexcept {
    for(auto word:{clock.pulse,clock.primaryReset,clock.secondaryReset})
        if(word< -0x800000 || word>0x7fffff)return false;
    const bool service=std::int64_t(clock.pulse)+clock.primaryReset!=0;
    primary.musicalTick(service,service&&clock.primaryReset!=0,
                       service&&clock.secondaryReset!=0,apply);
    return true;
}

enum class ReplayStep { unavailable, suppressed, serviced };

// P0BFB copies all112 primary record words into the secondary bank. The
// P5645C..P56481 loop consumes this copy before subsequent part subspans.
// Single-mode ownership is explicit. The primary Controller is never held by
// pointer or modified, and different voice-bank replays cannot advance it.
// Original program/note/musical services remain primary-owner operations.
class ReplayBank final {
public:
    bool begin(const Controller& primary,unsigned owner,BlockLayout layout,
               bool primaryWorkSeen,bool retainedOwners=false) noexcept {
        const auto checked=partBlockLayout(layout.totalMask+1,
            totalExponent(layout.totalMask+1),layout.spanExponent);
        if(!checked || !equal(*checked,layout) || !owner || owner>0x7fffff)return false;
        if(!retainedOwners)for(const auto& record:primary.records())
            if(record.owner && record.owner!=std::int32_t(owner))return false;
        // P0BFB returns without touching the old working bank when the
        // primary-work marker is zero. Keep that retained history as well.
        if(primaryWorkSeen)working_=primary;
        owner_=owner;layout_=layout;remaining_=layout.extraSpans;
        primaryWorkSeen_=primaryWorkSeen;return true;
    }
    void clear() noexcept {working_.reset();remaining_=0;primaryWorkSeen_=false;}
    unsigned remaining()const noexcept {return remaining_;}
    const Controller* working()const noexcept {return working_?&*working_:nullptr;}

    // The original gate is signed Y48295<=126 plus nonzero Y481A4. The caller
    // advances its audio span regardless of whether this secondary consumer
    // is suppressed. A missing begin/exhausted bank does not mutate anything.
    template<class Apply>
    ReplayStep next(std::int32_t serviceGateWord,Apply&& apply) noexcept {
        if(!remaining_ || serviceGateWord< -0x800000 ||
           serviceGateWord>0x7fffff)return ReplayStep::unavailable;
        if(serviceGateWord>126 || !primaryWorkSeen_){--remaining_;return ReplayStep::suppressed;}
        if(!working_)return ReplayStep::unavailable;
        --remaining_;
        working_->ordinaryTick(layout_.controlShift,apply);
        return ReplayStep::serviced;
    }
    template<class ReadMode,class Apply>
    ReplayStep nextOwned(std::int32_t serviceGateWord,const ReadMode& readMode,Apply&& apply)noexcept {
        if(!remaining_||serviceGateWord< -0x800000||serviceGateWord>0x7fffff)return ReplayStep::unavailable;
        if(serviceGateWord>126||!primaryWorkSeen_){--remaining_;return ReplayStep::suppressed;}
        if(!working_||!working_->ordinaryTickOwned(layout_.controlShift,owner_,readMode,apply))return ReplayStep::unavailable;
        --remaining_;return ReplayStep::serviced;
    }
private:
    static unsigned totalExponent(unsigned frames) noexcept {
        unsigned exponent=0;while(frames>1){frames>>=1;++exponent;}return exponent;
    }
    static bool equal(BlockLayout a,BlockLayout b) noexcept {
        return a.controlShift==b.controlShift && a.spanFrames==b.spanFrames &&
            a.spanMask==b.spanMask && a.halfSpan==b.halfSpan &&
            a.spanExponent==b.spanExponent && a.extraSpans==b.extraSpans &&
            a.totalMask==b.totalMask;
    }
    std::optional<Controller> working_;
    BlockLayout layout_{};
    unsigned remaining_=0;
    bool primaryWorkSeen_=false;
    unsigned owner_=0;
};
} // namespace virion::ti2_control_smooth

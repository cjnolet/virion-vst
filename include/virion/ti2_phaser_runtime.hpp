#pragma once
#include "ti2_phaser.hpp"
#include "ti2_phaser_parameters.hpp"
#include "effects_common.hpp"
#include <optional>

namespace virion::ti2_phaser {
// Native owner of the recovered stereo64 processor. It runs on the actual
// post-sum bus, including silence: voice activity and sample amplitude never
// stand in for effect allocation. A fresh positive wet word allocates; Mix0
// thereafter retains the clock and histories. Explicit native reset starts a
// fresh phase0 instance. These native lifecycle/float/control boundaries are
// declared policies, not a claim of complete original firmware scheduling or
// fractional matrix-automation equivalence.
class Runtime final {
public:
    void setTables(const words::Tables* tables) noexcept {
        if(tables)tables_=*tables;else tables_.reset();
        reset();
    }
    void prepare(double rate) noexcept {rate_=rate;reset();}
    void reset() noexcept {state_.reset();index_=0;allocated_=lastWet_=false;}
    void setBase(EffectsSettings settings,bool expanded,bool research) noexcept {
        settings=sanitized(settings);
        base_=settings;expanded_=expanded;research_=research;
        raw_={parameter(settings,0),parameter(settings,1),parameter(settings,2),
              parameter(settings,3),parameter(settings,4),parameter(settings,5),parameter(settings,6)};
        arpFrequencyWordQ16_.reset();
        effective_=raw_;enabled_=settings.ti2PhaserRawValid || settings.phaserEnabled;positiveMix_=effective_.mix>0;
    }
    bool configured()const noexcept {return bool(tables_);}
    const words::Tables* tables()const noexcept {return tables_?&*tables_:nullptr;}
    bool eligible()const noexcept {
        return tables_ && rate_==48000. && (!expanded_ || base_.ti2PhaserRawValid) && !research_;
    }
    bool allocated()const noexcept {return allocated_;}
    bool requiresOriginalProcessing()const noexcept {return allocated_ || effective_.mix>0;}
    bool wetWork()const noexcept {return lastWet_;}
    std::int32_t phase()const noexcept {return state_.phase;}
    unsigned index()const noexcept {return index_;}
    words::RawControls controls()const noexcept {return effective_;}
    // Read-only internal control audit; not a Patch/UI/automation parameter.
    std::optional<std::int32_t> fractionalFrequencyWordQ16()const noexcept {return arpFrequencyWordQ16_;}
    // Existing native effect-destination units, applied before lookup-axis
    // saturation. Inverting the capped18kHz effective carrier would lose the
    // high source coordinates and fail to reach both matrix endpoints. Keep
    // the six normalized offsets explicit and round their raw axes once.
    // The qualified Arp105 Q16 sidecar below bypasses frequency rounding only
    // during processing. Original notification/history equivalence remains open.
    void setMatrix(const std::array<double,128>& offsets,bool active,
                   std::optional<std::int32_t> arpFrequencyDeltaQ16={}) noexcept {
        arpFrequencyWordQ16_.reset();
        effective_=raw_;
        const auto axis=[&](unsigned raw,unsigned destination,double scale=127.) {
            return unsigned(std::clamp(std::llround(raw+scale*bounded(offsets[destination],-1.,1.,0.)),0LL,127LL));
        };
        if(active) {
            effective_.mix=axis(raw_.mix,102);effective_.rate=axis(raw_.rate,103);
            effective_.depth=axis(raw_.depth,104);effective_.frequency=axis(raw_.frequency,105);
            effective_.feedback=axis(raw_.feedback,106,128.);effective_.spread=axis(raw_.spread,107);
        }
        // Add to CURRENT UI base without a normalized floating round trip.
        // Preserve the established seven-bit controls() readback policy;
        // qualified processing below consumes the retained full word.
        if(active && arpFrequencyDeltaQ16 && base_.ti2PhaserRawValid && eligible()) {
            const auto q=std::clamp(std::int64_t(raw_.frequency)*65536+*arpFrequencyDeltaQ16,
                                    std::int64_t(0),std::int64_t(0x7fffff));
            arpFrequencyWordQ16_=std::int32_t(q);
            effective_.frequency=unsigned(std::min<std::int64_t>(127,(q+32768)>>16));
        }
        positiveMix_=effective_.mix>0;
    }
    std::optional<Stereo> process(Stereo input) noexcept {
        lastWet_=false;
        if(!eligible())return std::nullopt;
        if(!allocated_) {
            if(!enabled_)return input;
            const auto c=tables_->controls(effective_);
            if(!c)return std::nullopt;
            if(c->wet<=0)return input;
            allocated_=true;
        }
        if(index_==0) {
            bool ready=false;
            if(arpFrequencyWordQ16_) {
                const auto c=tables_->controls(effective_);
                if(!c)return std::nullopt;
                // P50B79/P50B7E: F is the full supplied Q16 receiver word;
                // changing F also recomputes D from the retained depth source.
                const auto depth=words::shared::floorShiftClampI64x2<24,24>({
                    2*std::int64_t(c->depthSource)*(0x7fffff-*arpFrequencyWordQ16_),0})[0];
                ready=beginVector(&*tables_,true,effective_,
                    {*arpFrequencyWordQ16_,depth,c->feedback},state_,plan_);
            } else ready=beginVector(&*tables_,true,effective_,state_,plan_);
            if(!ready)return std::nullopt;
        }
        const auto output=step({busWord(input.left),busWord(input.right)},index_,plan_,state_);
        index_=(index_+1)%64;
        if(!enabled_ || plan_.controls.wet<=0 || !positiveMix_)return input;
        lastWet_=true;
        return Stereo{output[0]/8388608.,output[1]/8388608.};
    }
    static std::int32_t busWord(double value) noexcept {
        value=bounded(value,-1.,8388607./8388608.,0.);
        return std::int32_t(std::clamp(std::llround(value*8388608.),-8388608LL,8388607LL));
    }
private:
    std::optional<words::Tables> tables_;
    words::RawControls raw_{};
    words::RawControls effective_{};
    std::optional<std::int32_t> arpFrequencyWordQ16_{};
    EffectsSettings base_{};
    State state_{};
    VectorPlan plan_{};
    double rate_=48000.;
    unsigned index_=0;
    bool expanded_=false,research_=false,allocated_=false,lastWet_=false,enabled_=true,positiveMix_=false;
};
} // namespace virion::ti2_phaser

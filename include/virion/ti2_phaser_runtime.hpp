#pragma once
#include "ti2_phaser.hpp"
#include "patch.hpp"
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
        const auto axis=[](double v){return unsigned(std::clamp(std::llround(v),0LL,127LL));};
        raw_={axis(12.7*std::log2(settings.phaserFrequencyHz/20.)),
              axis(settings.phaserDepth*127.),axis(settings.phaserSpread*127.),
              axis(std::log(settings.phaserRateHz/.01)/std::log(2000.)*127.),
              axis(settings.phaserMix*127.),axis(settings.phaserFeedback/.95*64.+64.),
              unsigned(settings.phaserStages)-1};
        // Frequency is the one non-injective historical UI carrier: raw
        // 125/126/127 all show18kHz. Keep the original source coordinate until
        // an explicit frequency edit replaces it. Other axes round-trip their
        // original byte coordinates through the existing UI carriers.
        if(settings.ti2PhaserRawValid && !settings.ti2PhaserFrequencyEdited) {
            const auto original=std::min(18000.,20.*std::exp2(10.*settings.ti2PhaserFrequencyRaw/127.));
            if(std::abs(settings.phaserFrequencyHz-original)<=2e-6*std::max(1.,original))
                raw_.frequency=settings.ti2PhaserFrequencyRaw;
        }
        effective_=raw_;enabled_=settings.phaserEnabled;positiveMix_=effective_.mix>0;
    }
    bool configured()const noexcept {return bool(tables_);}
    bool eligible()const noexcept {return tables_ && rate_==48000. && !expanded_ && !research_;}
    bool allocated()const noexcept {return allocated_;}
    bool wetWork()const noexcept {return lastWet_;}
    std::int32_t phase()const noexcept {return state_.phase;}
    unsigned index()const noexcept {return index_;}
    words::RawControls controls()const noexcept {return effective_;}
    // Existing native effect-destination units, applied before lookup-axis
    // saturation. Inverting the capped18kHz effective carrier would lose the
    // high source coordinates and fail to reach both matrix endpoints. Keep
    // the six normalized offsets explicit and round their raw axes once.
    // Fractional original receiver/automation laws remain unqualified.
    void setMatrix(const std::array<double,128>& offsets,bool active) noexcept {
        effective_=raw_;
        const auto axis=[&](unsigned raw,unsigned destination,double scale=127.) {
            return unsigned(std::clamp(std::llround(raw+scale*bounded(offsets[destination],-1.,1.,0.)),0LL,127LL));
        };
        if(active) {
            effective_.mix=axis(raw_.mix,102);effective_.rate=axis(raw_.rate,103);
            effective_.depth=axis(raw_.depth,104);effective_.frequency=axis(raw_.frequency,105);
            effective_.feedback=axis(raw_.feedback,106,128.);effective_.spread=axis(raw_.spread,107);
        }
        positiveMix_=effective_.mix>0;
    }
    std::optional<Stereo> process(Stereo input) noexcept {
        lastWet_=false;
        if(!eligible())return std::nullopt;
        if(!allocated_) {
            if(!enabled_)return input;
            const auto c=tables_->controls(effective_);
            if(!c || c->wet<=0)return input;
            allocated_=true;
        }
        if(index_==0 && !beginVector(&*tables_,true,effective_,state_,plan_))
            return input;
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
    EffectsSettings base_{};
    State state_{};
    VectorPlan plan_{};
    double rate_=48000.;
    unsigned index_=0;
    bool expanded_=false,research_=false,allocated_=false,lastWet_=false,enabled_=true,positiveMix_=false;
};
} // namespace virion::ti2_phaser

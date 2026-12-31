#pragma once
#include "ti2_equalizer_resource.hpp"
#include "ti2_equalizer_parameters.hpp"
#include "effects_common.hpp"

namespace virion::ti2::equalizer {
// Original word DSP in the native floating bus. The host/native adapter owns
// the float->word boundary and a continuous64-frame plan clock, independent of
// note activity and host blocks. These declared adapter policies do not claim
// the complete original MAIN/event scheduler or graph-lifetime integration.
class Runtime final {
public:
    bool setTables(const Tables* tables)noexcept {
        if(tables&&!tables->valid())return false;
        if(tables)tables_=*tables;else tables_.reset();
        reset();return true;
    }
    void prepare(double rate)noexcept {rate_=rate;reset();}
    void reset()noexcept {
        state_={};state_.X(0x37)=state_.Y(0x37)=state_.Y(0x3d)=0x400000;
        scratch_={};plan_={};index_=0;started_=wetWork_=replan_=false;
    }
    void setBase(const EffectsSettings& settings,bool research)noexcept {
        native_=settings.ti2EqualizerRawValid;research_=research;
        const unsigned bands=enabledBands(settings);
        if(bands!=enabledBands_) {
            if(!bands)reset();
            else if(native_) {
                // A band bypass clears only its own history and takes effect
                // on the next sample without restarting the vector clock.
                const unsigned disabled=enabledBands_&~bands;
                if(disabled&lowBand)clearHistory(0x39,2);
                if(disabled&midBand)clearHistory(0x3f,4);
                if(disabled&highBand)clearHistory(0x3b,2);
                replan_=true;
            }
            enabledBands_=bands;
        }
        for(unsigned i=0;i<7;++i)raw_[i]=Word(processingParameter(settings,i)*65536u);
        effective_=raw_;
    }
    void setMatrix(const std::array<double,128>& offsets,bool active)noexcept {
        effective_=raw_;
        if(active && (enabledBands_&midBand))for(unsigned i=0;i<3;++i) {
            const auto offset=bounded(offsets[117+i],-1.,1.,0.);
            effective_[2+i]=Word(std::clamp(std::llround(raw_[2+i]+8388608.*offset),0LL,0x7fffffLL));
        }
    }
    bool configured()const noexcept{return bool(tables_);}
    const Tables* tables()const noexcept{return tables_?&*tables_:nullptr;}
    bool eligible()const noexcept{return rate_==48000.&&!research_;}
    bool started()const noexcept{return started_;}
    bool hasWetControls()const noexcept {
        return effective_[0]!=0x400000 || effective_[2]!=0x400000 || effective_[5]!=0x400000;
    }
    bool requiresOriginalProcessing()const noexcept {
        return started_ || hasWetControls();
    }
    bool wetWork()const noexcept{return wetWork_;}
    unsigned index()const noexcept{return index_;}
    const State& state()const noexcept{return state_;}
    const Scratch& scratch()const noexcept{return scratch_;}
    const std::array<Word,7>& controls()const noexcept{return effective_;}
    bool supports(const EffectsSettings& settings)const noexcept {
        if(!enabledBands(settings))return true;
        if(!tables_)return !wet(settings);
        State candidate=state_;
        original::WriteJournal writes;
        for(unsigned i=0;i<7;++i)
            if(original::receive(candidate,tables_->original,parameterOrdinals[i],Word(processingParameter(settings,i)*65536u),writes)!=original::Status::applied)return false;
        return bool(equalizer::prepare(candidate,tables_->original,tables_->rateOffset,true));
    }
    std::optional<virion::Stereo> process(virion::Stereo input)noexcept {
        wetWork_=false;
        if(!native_)return {};
        if(!enabledBands_)return input;
        if(!eligible()) {
            if(!requiresOriginalProcessing())return input;
            return {};
        }
        if(!tables_) {
            // An unprovisioned, fresh neutral module has no processing work.
            // Wet or previously started owners require their original tables.
            if(requiresOriginalProcessing())return {};
            return input;
        }
        if(!index_ || replan_) {
            auto candidate=state_;
            original::WriteJournal writes;
            for(unsigned i=0;i<7;++i)
                if(original::receive(candidate,tables_->original,parameterOrdinals[i],effective_[i],writes)!=original::Status::applied)return {};
            const auto plan=equalizer::prepare(candidate,tables_->original,tables_->rateOffset,true,scratch_);
            if(!plan)return {};
            state_=candidate;plan_=*plan;started_=true;replan_=false;
        }
        const auto output=step(state_,plan_,{busWord(input.left),busWord(input.right)});
        index_=(index_+1)%64;
        if(!index_)scratch_=finish(state_,plan_);
        wetWork_=plan_.middle||plan_.shelves[0]||plan_.shelves[1]||plan_.scratch.gainXF>0x4000;
        return virion::Stereo{output[0]/8388608.,output[1]/8388608.};
    }
    static Word busWord(double sample)noexcept {
        sample=bounded(sample,-1.,8388607./8388608.,0.);
        return Word(std::clamp(std::llround(sample*8388608.),-8388608LL,8388607LL));
    }
private:
    void clearHistory(unsigned first,unsigned count)noexcept {
        for(unsigned offset=0;offset<count;++offset)state_.X(first+offset)=state_.Y(first+offset)=0;
    }
    std::optional<Tables> tables_{};
    State state_{};Scratch scratch_{};Plan plan_{};
    std::array<Word,7> raw_{{0x400000,0,0x400000,0,0,0x400000,0}},effective_=raw_;
    double rate_=48000.;unsigned index_=0,enabledBands_=lowBand|midBand|highBand;
    bool native_=false,research_=false,started_=false,wetWork_=false,replan_=false;
};
} // namespace virion::ti2::equalizer

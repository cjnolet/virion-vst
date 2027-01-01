#pragma once
#include "ti2_distortion_classic_graph.hpp"

namespace virion::ti2::distortion_classic_word {
// Sample scheduling of56B80's Light/Soft/Medium visits. Actual PART controls
// and histories are supplied at every vector, independently of graph lifetime.
// No inferred panel law, buffering, fitted gain or allocation belongs here.
class PrimaryStream final {
public:
    using Stereo=character::WordStereo;
    static constexpr bool supports(unsigned selected)noexcept{return selected>=1&&selected<=3;}
    bool construct(unsigned selected)noexcept {
        if(!supports(selected))return false;
        *this=PrimaryStream{};selected_=selected;return true;
    }
    bool active()const noexcept{return index_<64;}
    unsigned index()const noexcept{return index_;}
    unsigned selected()const noexcept{return selected_;}
    bool beginOriginal(const Resources& primary,const ControlResources& controls,GraphVisit visit)noexcept {
        visit.trebleCoefficients=trebleCoefficients(controls,visit.treble,visit.rate);
        visit.highcutCoefficients=highcutCoefficients(controls,visit.highcut,visit.unity,visit.rate);
        if(!visit.trebleCoefficients||!visit.highcutCoefficients)return false;
        return begin(primary,visit);
    }
    bool begin(const Resources& primary,const GraphVisit& visit)noexcept {
        if(!supports(selected_)||active()||!primary.valid()||
           (visit.legacySelector&&!supports(visit.legacySelector)))return false;
        for(auto word:{visit.mix,visit.treble,visit.highcut,visit.unity,visit.reload,
                      visit.commonDrive,visit.controlOffset,visit.controlCoordinate,visit.rectifierRateOffset})
            if(!character::sampleWord(word))return false;
        if(visit.legacyHistory)for(auto row:visit.legacyHistory->history)
            for(auto word:row)if(!character::sampleWord(word))return false;
        auto next=*this;next.legacy_=visit.legacySelector;
        if(visit.legacyHistory)next.legacyHistory_=*visit.legacyHistory;
        if(next.legacy_) {
            const auto control=controls(primary,next.legacy_,visit.legacy);
            if(!control)return false;next.controls_=*control;
        }
        const auto gate=[&](Word current,Word& prior) {
            prior=current?visit.reload:std::max<Word>(0,prior-64);
            return std::int64_t(current)+prior!=0;
        };
        next.trebleActive_=gate(visit.treble,next.trebleCountdown_);
        if(next.trebleActive_) {
            if(!visit.trebleCoefficients)return false;next.trebleCoefficients_=*visit.trebleCoefficients;
            const auto c=next.trebleCoefficients_;
            for(auto word:{c.b0,c.b1,c.feedback})if(!character::sampleWord(word))return false;
        }
        next.highcutActive_=gate(visit.highcut,next.highcutCountdown_);
        if(next.highcutActive_) {
            if(!visit.highcutCoefficients)return false;next.highcutCoefficients_=*visit.highcutCoefficients;
            const auto c=next.highcutCoefficients_;
            for(auto word:{c.b0,c.b1,c.b2,c.f1,c.f2})if(!character::sampleWord(word))return false;
        }
        next.mixed_=visit.mix<0x7ffff0;
        if(next.mixed_) {
            const auto dry=transfer(2*std::int64_t(visit.unity)*(8388608-std::int64_t(visit.mix)));
            const auto wet=transfer(2*std::int64_t(visit.unity)*visit.mix);
            for(unsigned channel=0;channel<2;++channel)
                if(!next.dryVector_[channel].begin(dry,next.dry_[channel],64,6,false)||
                   !next.wetVector_[channel].begin(wet,next.wet_[channel],64,6,true))return false;
        }
        next.index_=0;*this=next;return true;
    }
    std::optional<Stereo> step(const Resources& primary,Stereo input)noexcept {
        if(!active()||!character::sampleWord(input[0])||!character::sampleWord(input[1]))return {};
        auto next=*this;auto output=input;
        for(unsigned channel=0;channel<2;++channel) {
            Word dry=0;auto& sample=output[channel];
            if(next.mixed_) {
                const auto value=next.dryVector_[channel].step(sample);if(!value)return {};dry=*value;
            }
            if(next.trebleActive_) {
                character::BiquadState projected{};auto& state=next.treble_[channel];const auto c=next.trebleCoefficients_;
                projected.input1=state.previousInput;projected.output1=state.previousOutput;
                sample=rt::fixedSecondOrder24Q22ShiftedFeedforward<5,rt::FixedFilterRounding::nearestEven>(
                    sample,{c.b0,c.b1,0,c.feedback,0},projected);
                state={projected.input1,projected.output1};
            }
            if(next.legacy_) {
                const auto value=distortion_classic_word::process(primary,next.legacy_,next.controls_,sample);
                if(!value)return {};sample=*value;
            }
            if(next.highcutActive_)sample=character::biquad(sample,next.highcutCoefficients_,next.highcut_[channel]);
            if(next.mixed_) {
                const auto value=next.wetVector_[channel].stepAdd(sample,dry);if(!value)return {};sample=*value;
            }
        }
        ++next.index_;*this=next;return output;
    }
    const auto& legacyHistory()const noexcept{return legacyHistory_;}
    const auto& dryHistory()const noexcept{return dry_;}
    const auto& wetHistory()const noexcept{return wet_;}
    const auto& trebleHistory()const noexcept{return treble_;}
    const auto& highcutHistory()const noexcept{return highcut_;}
    Word trebleCountdown()const noexcept{return trebleCountdown_;}
    Word highcutCountdown()const noexcept{return highcutCountdown_;}
private:
    unsigned selected_=0,legacy_=0,index_=64;bool mixed_=false,trebleActive_=false,highcutActive_=false;
    Controls controls_{};
    Word trebleCountdown_=0,highcutCountdown_=0;
    CommonLegacyState legacyHistory_{};
    character::FirstOrderCoefficients trebleCoefficients_{};character::BiquadCoefficients highcutCoefficients_{};
    std::array<character::FirstOrderState,2> treble_{};
    std::array<character::BiquadState,2> highcut_{};
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<character::GainVector,2> dryVector_{},wetVector_{};
};
} // namespace virion::ti2::distortion_classic_word

#pragma once
#include "ti2_distortion_classic_graph.hpp"

namespace virion::ti2::distortion_classic_word {
// Sample scheduling of the recovered common56B80 graph, selectors12..17.
// The vector's controls are fixed at begin; only the actual native gain/filter
// histories evolve at step. No buffering, fitted bus gain or added latency.
// begin requires a shape-valid resource even when the transfer gate is off.
// Resources must remain valid for the vector. A failed begin preserves the
// preceding graph; a failed step preserves that sample's state and output.
class CommonStream final {
public:
    using Stereo=character::WordStereo;
    static constexpr bool supports(unsigned selector)noexcept{return selector>=12&&selector<=17;}
    bool construct(unsigned selector)noexcept {
        if(!supports(selector))return false;
        *this=CommonStream{};selector_=selector;return true;
    }
    bool active()const noexcept{return index_<64;}
    unsigned index()const noexcept{return index_;}
    unsigned selector()const noexcept{return selector_;}
    bool processingWet()const noexcept{return trebleActive_||innerActive_||highcutActive_;}
    bool beginOriginal(const CommonResources& resource,const ControlResources& controls,GraphVisit visit)noexcept {
        visit.commonCoefficients=commonControls(controls,resource,selector_,visit.commonDrive,visit.controlOffset,visit.controlCoordinate);
        visit.trebleCoefficients=trebleCoefficients(controls,visit.treble,visit.rate);
        visit.highcutCoefficients=highcutCoefficients(controls,visit.highcut,visit.unity,visit.rate);
        if(!visit.trebleCoefficients||!visit.highcutCoefficients)return false;
        return begin(resource,visit);
    }
    bool begin(const CommonResources& resource,const GraphVisit& visit)noexcept {
        if(!supports(selector_)||active()||!resource.valid())return false;
        for(auto value:{visit.mix,visit.treble,visit.highcut,visit.unity,visit.reload,
                        visit.commonDrive,visit.controlOffset,visit.controlCoordinate,visit.rectifierRateOffset})
            if(!character::sampleWord(value))return false;
        auto next=*this;
        const auto gate=[&](Word current,Word& prior) {
            const Word count=current?visit.reload:std::max<Word>(0,prior-64);
            prior=count;return std::int64_t(current)+count!=0;
        };
        next.mixed_=visit.mix<0x7ffff0;
        if(next.mixed_) {
            const auto dry=transfer(2*std::int64_t(visit.unity)*(8388608-std::int64_t(visit.mix)));
            const auto wet=transfer(2*std::int64_t(visit.unity)*visit.mix);
            for(unsigned ch=0;ch<2;++ch)
                if(!next.dryVector_[ch].begin(dry,next.dry_[ch],64,6,false)||
                   !next.wetVector_[ch].begin(wet,next.wet_[ch],64,6,true))return false;
        }
        next.trebleActive_=gate(visit.treble,next.trebleCountdown_);
        if(next.trebleActive_) {
            if(!visit.trebleCoefficients)return false;
            next.trebleCoefficients_=*visit.trebleCoefficients;
            const auto c=next.trebleCoefficients_;
            for(auto value:{c.b0,c.b1,c.feedback})if(!character::sampleWord(value))return false;
        }
        if(selector_==12) {
            next.innerActive_=std::int64_t(visit.commonDrive)+next.innerHistory_!=0;
            next.innerHistory_=visit.commonDrive;
        } else next.innerActive_=gate(visit.commonDrive,next.innerHistory_);
        if(next.innerActive_) {
            if(!visit.commonCoefficients)return false;
            next.common_=*visit.commonCoefficients;
            if(!character::sampleWord(next.common_.drive)||!character::sampleWord(next.common_.gain))return false;
        }
        next.highcutActive_=gate(visit.highcut,next.highcutCountdown_);
        if(next.highcutActive_) {
            if(!visit.highcutCoefficients)return false;
            next.highcutCoefficients_=*visit.highcutCoefficients;
            const auto c=next.highcutCoefficients_;
            for(auto value:{c.b0,c.b1,c.b2,c.f1,c.f2})if(!character::sampleWord(value))return false;
        }
        next.index_=0;*this=next;return true;
    }
    std::optional<Stereo> step(const CommonResources& resource,Stereo input)noexcept {
        if(!active()||!character::sampleWord(input[0])||!character::sampleWord(input[1]))return {};
        auto next=*this;auto output=input;Stereo dry{};
        for(unsigned ch=0;ch<2;++ch) {
            if(next.mixed_) {
                const auto value=next.dryVector_[ch].step(input[ch]);if(!value)return {};
                dry[ch]=*value;
            }
            if(next.trebleActive_) {
                const auto c=next.trebleCoefficients_;
                character::BiquadState projected{};
                projected.input1=next.treble_[ch].previousInput;
                projected.output1=next.treble_[ch].previousOutput;
                output[ch]=rt::fixedSecondOrder24Q22ShiftedFeedforward<5,rt::FixedFilterRounding::nearestEven>(
                    output[ch],{c.b0,c.b1,0,c.feedback,0},projected);
                next.treble_[ch].previousInput=projected.input1;
                next.treble_[ch].previousOutput=projected.output1;
            }
            if(next.innerActive_) {
                const auto value=commonTransfer(resource,selector_,next.common_,output[ch]);
                if(!value)return {};output[ch]=*value;
            }
            if(next.highcutActive_)output[ch]=character::biquad(output[ch],next.highcutCoefficients_,next.highcut_[ch]);
            if(next.mixed_) {
                const auto value=next.wetVector_[ch].stepAdd(output[ch],dry[ch]);
                if(!value)return {};output[ch]=*value;
            }
        }
        ++next.index_;*this=next;return output;
    }
    Word innerHistory()const noexcept{return innerHistory_;}
    Word trebleCountdown()const noexcept{return trebleCountdown_;}
    Word highcutCountdown()const noexcept{return highcutCountdown_;}
    const auto& dryHistory()const noexcept{return dry_;}
    const auto& wetHistory()const noexcept{return wet_;}
    const auto& trebleHistory()const noexcept{return treble_;}
    const auto& highcutHistory()const noexcept{return highcut_;}
private:
    unsigned selector_=0,index_=64;
    bool mixed_=false,trebleActive_=false,innerActive_=false,highcutActive_=false;
    Word trebleCountdown_=0,highcutCountdown_=0,innerHistory_=0;
    CommonControls common_{};
    character::FirstOrderCoefficients trebleCoefficients_{};
    character::BiquadCoefficients highcutCoefficients_{};
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<character::GainVector,2> dryVector_{},wetVector_{};
    std::array<character::FirstOrderState,2> treble_{};
    std::array<character::BiquadState,2> highcut_{};
};
} // namespace virion::ti2::distortion_classic_word

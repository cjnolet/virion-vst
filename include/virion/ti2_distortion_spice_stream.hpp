#pragma once
#include "ti2_distortion_spice_graph.hpp"

namespace virion::ti2::distortion_spice_word {
// Sample scheduling of56C09's six nested programs. begin fixes the original
// coefficients for64 frames; step commits one stereo sample. No buffering,
// fitted bus scale or inferred control clock belongs to this word-only API.
// Resources must remain valid for the vector. A rejected begin/sample preserves
// both channels' histories and the cursor; prior successful samples remain.
class Stream final {
public:
    using Stereo=character::WordStereo;
    bool construct(unsigned selected)noexcept {
        if(!selector(selected))return false;
        *this=Stream{};selector_=selected;return true;
    }
    bool active()const noexcept{return index_<64;}
    unsigned index()const noexcept{return index_;}
    unsigned selected()const noexcept{return selector_;}
    bool beginOriginal(const Resources& resource,const c::ControlResources& controls,const Visit& visit)noexcept {
        const auto p=produce(resource,controls,selector_,visit.source);
        const auto highcut=c::highcutCoefficients(controls,visit.highcut,visit.source.unity,visit.source.rate);
        return p&&highcut&&begin(resource,visit,*p,*highcut);
    }
    bool begin(const Resources& resource,const Visit& visit,const Coefficients& coefficients,
               const character::BiquadCoefficients& highcut)noexcept {
        if(!selector(selector_)||active()||!resource.valid())return false;
        for(auto word:{visit.mix,visit.highcut,visit.reload,visit.source.unity})
            if(!character::sampleWord(word))return false;
        for(auto f:coefficients.first)for(auto word:{f.b0,f.b1,f.feedback})
            if(!character::sampleWord(word))return false;
        const auto b=coefficients.band;
        for(auto word:{b.b0,b.b1,b.b2,b.f1,b.f2,coefficients.nonlinear.drive,coefficients.nonlinear.gain,
                      highcut.b0,highcut.b1,highcut.b2,highcut.f1,highcut.f2})
            if(!character::sampleWord(word))return false;
        auto next=*this;next.mixed_=visit.mix<0x7ffff0;
        if(next.mixed_) {
            const auto dry=c::transfer(2*std::int64_t(visit.source.unity)*(8388608-std::int64_t(visit.mix)));
            const auto wet=c::transfer(2*std::int64_t(visit.source.unity)*visit.mix);
            for(unsigned channel=0;channel<2;++channel)
                if(!next.dryVector_[channel].begin(dry,next.dry_[channel],64,6,false)||
                   !next.wetVector_[channel].begin(wet,next.wet_[channel],64,6,true))return false;
        }
        next.countdown_=visit.highcut?visit.reload:std::max<Word>(0,next.countdown_-64);
        next.highcutActive_=std::int64_t(visit.highcut)+next.countdown_!=0;
        next.coefficients_=coefficients;next.highcutCoefficients_=highcut;
        next.index_=0;*this=next;return true;
    }
    std::optional<Stereo> step(const Resources& resource,Stereo input)noexcept {
        if(!active()||!character::sampleWord(input[0])||!character::sampleWord(input[1]))return {};
        auto next=*this;auto output=input;
        for(unsigned channel=0;channel<2;++channel) {
            Word dry=0,value=input[channel];
            if(next.mixed_) {
                const auto sample=next.dryVector_[channel].step(value);if(!sample)return {};dry=*sample;
            }
            const auto first=[&](unsigned stage,bool scaled=false) {
                auto& history=next.history_[stage][channel];const auto f=next.coefficients_.first[stage];
                if(scaled) {
                    character::BiquadState projected{};
                    projected.input1=history.previousInput;projected.output1=history.previousOutput;
                    value=rt::fixedSecondOrder24Q22ShiftedFeedforward<5,rt::FixedFilterRounding::nearestEven>(
                        value,{f.b0,f.b1,0,f.feedback,0},projected);
                    history={projected.input1,projected.output1};
                } else value=character::firstOrder(value,f,history);
            };
            const auto shape=[&]() {
                const auto sample=nonlinear(resource,selector_,next.coefficients_.nonlinear,value);
                if(!sample)return false;value=*sample;return true;
            };
            //59587 adds the separately rounded wide filter result to the
            // current destination before limiting. Its own retained output
            // is limited independently; do not add that limited history.
            const auto addFirst=[&](unsigned stage,Word saved) {
                auto& history=next.history_[stage][channel];const auto f=next.coefficients_.first[stage];
                const auto sum=rt::dot5I32x2<rt::IntegerDotBackend::portable>(
                    {f.b0,f.b1,0,f.feedback,0},{{{saved,0},{history.previousInput,0},{0,0},{history.previousOutput,0},{0,0}}});
                const auto filtered=rt::roundShiftEvenClampI64x2<22,32,rt::IntegerTransferBackend::portable>(sum)[0];
                history={saved,c::transfer(std::int64_t(filtered)*c::unit)};
                value=c::transfer((std::int64_t(filtered)+value)*c::unit);
            };
            if(selector_==20){first(0,true);first(1);if(!shape())return {};first(2);first(3);}
            else if(selector_==21){first(0,true);first(1);first(2);if(!shape())return {};}
            else if(selector_==22){first(0,true);if(!shape())return {};const auto saved=value;first(1);addFirst(2,saved);first(3,true);}
            else if(selector_==23){first(0);first(1);if(!shape())return {};const auto saved=value;first(2);addFirst(3,saved);first(4,true);}
            else if(selector_==24){first(0,true);value=character::biquad(value,next.coefficients_.band,next.band_[channel]);if(!shape())return {};first(1);}
            else {if(!shape())return {};first(0);}
            if(next.highcutActive_)value=character::biquad(value,next.highcutCoefficients_,next.highcut_[channel]);
            if(next.mixed_) {
                const auto sample=next.wetVector_[channel].stepAdd(value,dry);if(!sample)return {};value=*sample;
            }
            output[channel]=value;
        }
        ++next.index_;*this=next;return output;
    }
    Word highcutCountdown()const noexcept{return countdown_;}
    const auto& history()const noexcept{return history_;}
    const auto& bandHistory()const noexcept{return band_;}
    const auto& dryHistory()const noexcept{return dry_;}
    const auto& wetHistory()const noexcept{return wet_;}
    const auto& highcutHistory()const noexcept{return highcut_;}
private:
    unsigned selector_=0,index_=64;Word countdown_=0;
    bool mixed_=false,highcutActive_=false;
    Coefficients coefficients_{};character::BiquadCoefficients highcutCoefficients_{};
    std::array<std::array<character::FirstOrderState,2>,6> history_{};
    std::array<character::BiquadState,2> band_{},highcut_{};
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<character::GainVector,2> dryVector_{},wetVector_{};
};
} // namespace virion::ti2::distortion_spice_word

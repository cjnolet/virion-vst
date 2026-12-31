#pragma once
#include "ti2_distortion_rate_graph.hpp"

namespace virion::ti2::distortion_rate_word {
// Sample scheduling of the modern56BD5 graphs. Controls are sampled at begin;
// RateState's phase is transferred only at the original64-sample boundary.
// In particular, limiting that wide phase on every sample changes the graph.
// Resources/controls must remain valid throughout the vector. Failures preserve
// both channels and the sample cursor. There is no buffering or added latency.
class ModernStream final {
public:
    using Stereo=character::WordStereo;
    static constexpr bool supports(unsigned selector)noexcept{return selector==18||selector==19;}
    bool construct(unsigned selector)noexcept {
        if(!supports(selector))return false;
        *this=ModernStream{};selector_=selector;return true;
    }
    bool active()const noexcept{return index_<64;}
    unsigned index()const noexcept{return index_;}
    unsigned selected()const noexcept{return selector_;}
    bool processingWet()const noexcept{return innerActive_;}
    bool beginOriginal(const Resources& resource,const c::ControlResources& controls,GraphVisit visit)noexcept {
        visit.produced=modernControls(resource,controls,selector_,visit.drive,visit.smoothing,
            visit.tableOffset,visit.rate,visit.cutoffHigh,visit.bitUnity);
        if(!visit.produced)return false;
        return begin(visit);
    }
    bool begin(const GraphVisit& visit)noexcept {
        if(!supports(selector_)||active())return false;
        for(auto word:{visit.mix,visit.unity,visit.drive,visit.smoothing,visit.tableOffset,
                      visit.rate,visit.cutoffHigh,visit.bitLimit,visit.bitUnity,visit.reload})
            if(!character::sampleWord(word))return false;
        auto next=*this;
        next.mixed_=visit.mix<0x7ffff0;
        if(next.mixed_) {
            const auto dry=transfer(2*std::int64_t(visit.unity)*(8388608-std::int64_t(visit.mix)));
            const auto wet=transfer(2*std::int64_t(visit.unity)*visit.mix);
            for(unsigned channel=0;channel<2;++channel)
                if(!next.dryVector_[channel].begin(dry,next.dry_[channel],64,6,false)||
                   !next.wetVector_[channel].begin(wet,next.wet_[channel],64,6,true))return false;
        }
        next.countdown_=visit.drive?visit.reload:std::max<Word>(0,next.countdown_-64);
        next.innerActive_=std::int64_t(visit.drive)+next.countdown_!=0;
        if(next.innerActive_) {
            if(!visit.produced)return false;
            const auto p=*visit.produced;
            if(!character::sampleWord(p.increment)||!character::sampleWord(p.gain))return false;
            next.controls_=p;
            for(unsigned channel=0;channel<2;++channel)next.phase_[channel]=next.rate_[channel].phase;
        }
        next.bitLimit_=visit.bitLimit;next.bitUnity_=visit.bitUnity;
        next.index_=0;*this=next;return true;
    }
    std::optional<Stereo> step(const c::ControlResources& resources,Stereo input)noexcept {
        if(!active()||!character::sampleWord(input[0])||!character::sampleWord(input[1]))return {};
        auto next=*this;auto output=input;
        for(unsigned channel=0;channel<2;++channel) {
            Word dry=0;
            if(next.mixed_) {
                const auto value=next.dryVector_[channel].step(input[channel]);
                if(!value)return {};dry=*value;
            }
            if(next.innerActive_) {
                if(selector_==18) {
                    auto& phase=next.phase_[channel];auto& state=next.rate_[channel];
                    phase+=next.controls_.increment;
                    const bool latch=(std::uint64_t(phase)&0x800000u)!=0;
                    phase=std::int64_t(std::uint64_t(phase)&~std::uint64_t(0x800000u));
                    if(next.controls_.gain>=0x7f0000) {
                        if(latch)state.current=input[channel];
                        output[channel]=state.current;
                    } else {
                        if(latch){state.previous=state.current;state.current=input[channel];}
                        const auto fraction=transfer(512*std::int64_t(next.controls_.gain)*transfer(phase*unit));
                        output[channel]=transfer(rt::interpolateSigned24Accumulator(state.previous,state.current,fraction));
                    }
                    if(next.index_==63)state.phase=transfer(phase*unit);
                } else {
                    const auto value=processBit(resources,next.controls_,next.bitLimit_,next.bitUnity_,input[channel]);
                    if(!value)return {};output[channel]=*value;
                }
            }
            if(next.mixed_) {
                const auto value=next.wetVector_[channel].stepAdd(output[channel],dry);
                if(!value)return {};output[channel]=*value;
            }
        }
        ++next.index_;*this=next;return output;
    }
    Word countdown()const noexcept{return countdown_;}
    const auto& dryHistory()const noexcept{return dry_;}
    const auto& wetHistory()const noexcept{return wet_;}
    const auto& rateHistory()const noexcept{return rate_;}
private:
    unsigned selector_=0,index_=64;
    bool mixed_=false,innerActive_=false;
    Word countdown_=0,bitLimit_=0,bitUnity_=0;
    ModernControls controls_{};
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<character::GainVector,2> dryVector_{},wetVector_{};
    std::array<RateState,2> rate_{};
    std::array<std::int64_t,2> phase_{};
};
} // namespace virion::ti2::distortion_rate_word

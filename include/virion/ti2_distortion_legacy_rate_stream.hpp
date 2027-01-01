#pragma once
#include "ti2_distortion_rate_graph.hpp"

namespace virion::ti2::distortion_rate_word {
// Sample scheduling of56BD5's legacy reducer/filter visits. The caller owns
// actual PART controls and X35/Y35/X36/Y36 history at EVERY begin. Nothing here
// infers panel mapping, sample-rate globals or PART lifetime from the selector.
// A successful complete vector returns its PART history for publication.
class LegacyStream final {
public:
    using Stereo=character::WordStereo;
    static constexpr bool supports(unsigned selected)noexcept{return selected>=8&&selected<=11;}
    bool construct(unsigned selected)noexcept {
        if(!supports(selected))return false;
        *this=LegacyStream{};selected_=selected;return true;
    }
    bool active()const noexcept{return index_<64;}
    unsigned index()const noexcept{return index_;}
    unsigned selected()const noexcept{return selected_;}
    bool begin(const Resources& resources,const GraphVisit& visit)noexcept {
        if(!supports(selected_)||active()||!resources.valid()||
           (visit.legacySelector&&!supports(visit.legacySelector)))return false;
        for(auto word:{visit.mix,visit.unity,visit.reload,visit.drive,visit.smoothing,
                      visit.tableOffset,visit.rate,visit.cutoffHigh,visit.bitLimit,
                      visit.bitUnity,visit.legacyRateScale,visit.legacyRateOffset})
            if(!character::sampleWord(word))return false;
        if(visit.actualLegacyHistory)for(auto row:visit.actualLegacyHistory->history)
            for(auto word:row)if(!character::sampleWord(word))return false;
        auto next=*this;next.legacy_=visit.legacySelector;
        next.history_=visit.actualLegacyHistory;
        if(next.legacy_) {
            if(next.legacy_>=9&&!next.history_)return false;
            const auto produced=legacyControls(resources,next.legacy_,visit.legacy,
                visit.legacyRateScale,visit.legacyRateOffset);
            if(!produced)return false;next.controls_=*produced;
            if(next.legacy_==9)for(unsigned channel=0;channel<2;++channel)
                next.phase_[channel]=next.history_->history[channel][0];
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
    std::optional<Stereo> step(Stereo input)noexcept {
        if(!active()||!character::sampleWord(input[0])||!character::sampleWord(input[1]))return {};
        auto next=*this;auto output=input;
        for(unsigned channel=0;channel<2;++channel) {
            Word dry=0;
            if(next.mixed_) {
                const auto value=next.dryVector_[channel].step(input[channel]);
                if(!value)return {};dry=*value;
            }
            auto& sample=output[channel];const auto controls=next.controls_;
            if(next.legacy_==8) {
                sample=transfer(4*std::int64_t(0x7fffff)*sample);
                const auto quantized=c::rounded(rt::detail::floorShiftI64<10>(
                    2*std::int64_t(sample)*controls.scale));
                sample=transfer(2*std::int64_t(quantized)*controls.gain*4194304);
            } else if(next.legacy_) {
                auto& history=next.history_->history[channel];
                if(next.legacy_==9) {
                    auto& phase=next.phase_[channel];phase+=controls.scale;
                    const bool latch=(std::uint64_t(phase)&0x800000u)!=0;
                    phase=std::int64_t(std::uint64_t(phase)&~std::uint64_t(0x800000u));
                    const auto previous=history[1];if(latch)history[1]=sample;
                    sample=previous;
                    // The original transfers only at the vector boundary.
                    if(next.index_==63)history[0]=transfer(phase*unit);
                } else {
                    const auto saved=sample;
                    const auto sum=next.legacy_==10?std::int64_t(sample)+history[0]:
                        std::int64_t(sample)-history[0];
                    sample=transfer(4*(sum*controls.scale+
                        std::int64_t(history[1])*controls.feedback));
                    history={saved,sample};
                }
            }
            if(next.mixed_) {
                const auto value=next.wetVector_[channel].stepAdd(sample,dry);
                if(!value)return {};sample=*value;
            }
        }
        ++next.index_;*this=next;return output;
    }
    const auto& legacyHistory()const noexcept{return history_;}
    const auto& dryHistory()const noexcept{return dry_;}
    const auto& wetHistory()const noexcept{return wet_;}
private:
    unsigned selected_=0,legacy_=0,index_=64;bool mixed_=false;
    LegacyControls controls_{};
    std::optional<c::CommonLegacyState> history_;
    std::array<std::int64_t,2> phase_{};
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<character::GainVector,2> dryVector_{},wetVector_{};
};
} // namespace virion::ti2::distortion_rate_word

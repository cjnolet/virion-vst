#pragma once
#include "ti2_distortion_classic_graph.hpp"

namespace virion::ti2::distortion_classic_word {
// Sample scheduling of56B80's separately admitted Digital/Rectifier or Wave visits.
// Wave reads only the129 cells of the explicitly supplied sine-atlas epoch.
// Actual PART controls
// and histories are supplied at every vector, independently of graph lifetime.
// No inferred panel law, buffering, fitted gain or allocation belongs here.
template<bool WaveOnly> class CommonLegacySampleStream final {
public:
    using Stereo=character::WordStereo;
    static constexpr bool supports(unsigned selected)noexcept{return WaveOnly?selected==6:(selected==5||selected==7);}
    bool construct(unsigned selected)noexcept {
        if(!supports(selected))return false;
        *this=CommonLegacySampleStream{};selected_=selected;return true;
    }
    bool active()const noexcept{return index_<64;}
    unsigned index()const noexcept{return index_;}
    unsigned selected()const noexcept{return selected_;}
    bool beginOriginal(const Resources& primary,const CommonResources& common,
                       const ControlResources& controls,GraphVisit visit)noexcept {
        visit.trebleCoefficients=trebleCoefficients(controls,visit.treble,visit.rate);
        visit.highcutCoefficients=highcutCoefficients(controls,visit.highcut,visit.unity,visit.rate);
        if(!visit.trebleCoefficients||!visit.highcutCoefficients)return false;
        return begin(primary,common,visit);
    }
    bool begin(const Resources& primary,const CommonResources& common,const GraphVisit& visit)noexcept {
        if(!supports(selected_)||active()||!primary.valid()||!common.valid()||
           (visit.legacySelector&&!supports(visit.legacySelector)))return false;
        for(auto word:{visit.mix,visit.treble,visit.highcut,visit.unity,visit.reload,
                      visit.commonDrive,visit.controlOffset,visit.controlCoordinate,visit.rectifierRateOffset})
            if(!character::sampleWord(word))return false;
        if(visit.legacyHistory)for(auto row:visit.legacyHistory->history)
            for(auto word:row)if(!character::sampleWord(word))return false;
        auto next=*this;next.legacy_=visit.legacySelector;
        if(visit.legacyHistory)next.legacyHistory_=*visit.legacyHistory;
        if(next.legacy_==7&&!visit.legacyHistory)return false;
        if(next.legacy_) {
            const auto control=commonLegacyControls(primary,common,next.legacy_,visit.legacy);
            if(!control)return false;next.gain_=control->gain;
            if(next.legacy_==5||next.legacy_==6) {
                const auto coordinate=std::max<std::int64_t>(0,2*(std::int64_t(visit.legacy.y34)-0x400000));
                const auto phase=16*coordinate;const auto at=unsigned(phase/unit);if(at>=8)return false;
                next.drive_=transfer(rt::interpolateSigned24Accumulator(primary.drive[at],primary.drive[at+1],
                    Word((std::uint64_t(phase)&0xffffffu)>>1)));
                if constexpr(WaveOnly)for(unsigned i=0;i<next.wave_.size();++i) {
                    if(common.waveKnown[64+i]!=1)return false;
                    next.wave_[i]=common.wave[64+i];
                }
            } else {
                const auto phase=rt::detail::floorShiftI64<8>(2*std::int64_t(std::max(0,visit.rectifierRateOffset))*0x1f00);
                const auto at=unsigned(phase/unit)*2;const auto fraction=Word((std::uint64_t(phase)&0xffffffu)>>1);
                if(at+3>=common.rectifier.size())return false;
                const auto a=rt::interpolateSigned24Accumulator(common.rectifier[at],common.rectifier[at+2],fraction);
                const auto b=rt::interpolateSigned24Accumulator(common.rectifier[at+1],common.rectifier[at+3],fraction);
                next.rectifierHP_=transfer(a);next.rectifierFeedback_=transfer(a-b);
                auto drive=std::int64_t(visit.legacy.y34)-0x7e0000;
                if(drive>=0)drive*=2;drive+=0x7e0000;
                const auto amount=std::max<std::int64_t>(0,drive-0x400000);
                next.rectifierLevel_=transfer((amount+0x400000)*unit);
                next.rectification_=transfer((0x800000-4*amount)*unit);
            }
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
    std::optional<Stereo> step(Stereo input)noexcept {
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
            if(next.legacy_==5) {
                auto value=transfer(4*std::int64_t(sample)*next.drive_);
                value=transfer(128*std::int64_t(value)*next.drive_);
                value=transfer(16*std::int64_t(value)*unit);
                sample=transfer(8*std::int64_t(value)*next.gain_);
            } else if(next.legacy_==6) {
                if constexpr(WaveOnly) {
                    const auto pre=transfer(4*std::int64_t(sample)*next.drive_);
                    const auto shifted=rawWord(std::int64_t(pre)*64);
                    const auto phase=std::int64_t(0x400c2)*unit+128*std::int64_t(shifted);
                    const auto index=rt::detail::floorShiftI64<24>(phase)-0x40082;
                    if(index<0||index+1>=std::int64_t(next.wave_.size()))return {};
                    const auto fraction=Word((std::uint64_t(phase)&0xffffffu)>>1);
                    const auto shaped=transfer(rt::interpolateSigned24Accumulator(next.wave_[unsigned(index)],next.wave_[unsigned(index)+1],fraction));
                    sample=transfer(2*std::int64_t(shaped)*next.gain_);
                }
            } else if(next.legacy_==7) {
                auto accumulator=4*std::int64_t(sample)*next.rectifierLevel_;
                const auto limited=transfer(accumulator);
                if(accumulator>0)accumulator=2*std::int64_t(next.rectification_)*limited;
                const auto shaped=transfer(accumulator);auto& state=next.legacyHistory_.history[channel];
                sample=transfer(4*(std::int64_t(next.rectifierHP_)*(std::int64_t(shaped)-state[0])+
                    std::int64_t(next.rectifierFeedback_)*state[1]));
                state={shaped,sample};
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
    Word drive_=0,gain_=0,rectifierHP_=0,rectifierFeedback_=0,rectifierLevel_=0,rectification_=0;
    Word trebleCountdown_=0,highcutCountdown_=0;
    CommonLegacyState legacyHistory_{};
    std::array<Word,WaveOnly?129:0> wave_{};
    character::FirstOrderCoefficients trebleCoefficients_{};character::BiquadCoefficients highcutCoefficients_{};
    std::array<character::FirstOrderState,2> treble_{};
    std::array<character::BiquadState,2> highcut_{};
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<character::GainVector,2> dryVector_{},wetVector_{};
};
using LegacyCommonStream=CommonLegacySampleStream<false>;
using WaveShaperStream=CommonLegacySampleStream<true>;
} // namespace virion::ti2::distortion_classic_word

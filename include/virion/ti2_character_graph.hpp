#pragma once
#include "ti2_character_kernels.hpp"
#include "ti2_character_profiles.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace virion::ti2::character {
using CoefficientRows=std::array<std::array<std::int32_t,5>,3>;
using WordStereo=std::array<std::int32_t,2>;

constexpr bool sampleWord(std::int32_t value) noexcept {
    return value>=-8388608 && value<=8388607;
}

// P5AF4F initializes the original gain node's preceding target to this
// sentinel. It is not an audio sample, mute coefficient or guessed startup.
struct GainHistory {
    std::int32_t previousTarget=-8388608;
};

// Original Character gain-node scheduling (P5AF5F). Arithmetic is composed
// from DSP Lab's exact integer transfers. The original first increment retains
// its accumulator fraction; subsequent increments use its transferred Y0 word.
// This is a caller-owned vector, not a host-clock or milliseconds smoother.
class GainVector final {
public:
    bool begin(std::int32_t target,GainHistory& history,std::size_t frames,
               unsigned shift,bool inPlace=true) noexcept {
        if(active()||!sampleWord(target)||!sampleWord(history.previousTarget)||
           frames<2||frames>512||(frames&1u)||shift>9)return false;
        constexpr std::int64_t unit=std::int64_t{1}<<24;
        const auto previous=history.previousTarget;
        history.previousTarget=target;
        bypass_=target>=0x7ffff0 && previous>=0x7ffff0 && inPlace;
        // NEG of the minimum signed24 word sets the original extension flag;
        // TES then replaces that sentinel with the current negative target.
        const auto initial=previous==-8388608?target:previous;
        current_=-std::int64_t(initial)*unit;
        firstIncrement_=(std::int64_t(initial)-target)*(std::int64_t{1}<<(24-shift));
        wordIncrement_=std::int64_t(shared::floorShiftClampI64x2<24,24>({firstIncrement_,0})[0])*unit;
        size_=frames;index_=0;
        return true;
    }
    std::optional<std::int32_t> step(std::int32_t input) noexcept {
        return stepWithAdd(input,0,false);
    }
    // P5AFF2's MACR adds its dry word before rounding the wet product.
    // A separately rounded multiply followed by ADD changes half-way ties.
    std::optional<std::int32_t> stepAdd(std::int32_t input,std::int32_t addend) noexcept {
        return stepWithAdd(input,addend,true);
    }
    // P5AF90's scaled dry node: first MPYR precedes ASL, subsequent MPYs
    // retain their fraction through ASL and use the ordinary limiting move.
    std::optional<std::int32_t> stepShifted(std::int32_t input,unsigned shift) noexcept {
        if(index_>=size_||!sampleWord(input)||shift>7)return {};
        const auto coefficient=shared::floorShiftClampI64x2<24,24>({current_,0})[0];
        const auto product=-std::int64_t(input)*coefficient;
        std::int32_t output;
        if(index_==0) {
            const auto rounded=shared::roundShiftEvenClampI64x2<23,32,
                shared::IntegerTransferBackend::portable>({product,0})[0];
            output=shared::floorShiftClampI64x2<1,24>({std::int64_t(rounded)*(std::int64_t{1}<<(shift+1)),0})[0];
        } else output=shared::floorShiftClampI64x2<23,24>({product*(std::int64_t{1}<<shift),0})[0];
        advance();
        ++index_;return output;
    }
    std::size_t index()const noexcept{return index_;}
    bool active()const noexcept{return index_<size_;}
private:
    void advance() noexcept {
        // P5AF5F/P5AFF2 ADD retains the DSP's signed56 accumulator wrap.
        // Long vectors can cross that boundary even though each target is24bit.
        current_=dsp_lab::sign_extend(std::uint64_t(current_+(index_==0?firstIncrement_:wordIncrement_))&0xffffffffffffffu,56);
    }
    std::optional<std::int32_t> stepWithAdd(std::int32_t input,std::int32_t addend,bool add) noexcept {
        if(index_>=size_ || !sampleWord(input)||!sampleWord(addend))return std::nullopt;
        const auto coefficient=shared::floorShiftClampI64x2<24,24>({current_,0})[0];
        const auto output=bypass_&&!add?input:
            shared::roundShiftEvenClampI64x2<23,24,shared::IntegerTransferBackend::portable>({
                std::int64_t(addend)*8388608-std::int64_t(input)*coefficient,0})[0];
        advance();
        ++index_;return output;
    }
    std::int64_t current_=0,firstIncrement_=0,wordIncrement_=0;
    std::size_t size_=0,index_=0;
    bool bypass_=false;
};

// Typed original-word graph for the five fixed Character profiles. Coefficient
// rows are original Y38..Y3C words; first-order rows use Y38/Y39/Y3A. The caller
// supplies private generated coefficients and the original vector size/shift.
// No firmware tables, float conversion, allocation, latency or inferred clock.
class FixedGraph final {
public:
    // Explicit original node construction: copies control coefficients and
    // initializes only this graph's histories. This does not assert that every
    // original selector/program/bypass event invokes construction.
    bool construct(unsigned selector,const CoefficientRows& coefficients,
                   std::int32_t gain=0) noexcept {
        const auto topology=fixedTopology(selector);
        if(active_||!topology||!valid(coefficients,gain))return false;
        topology_=*topology;coefficients_=coefficients;gain_=gain;
        for(auto& stage:state_)for(auto& channel:stage)channel.reset();
        gainHistory_={};gainVector_={};prepared_=true;size_=index_=0;
        return true;
    }
    // Original coefficient nodes do not own the audio histories. They may
    // replace coefficients between vectors without reconstructing the graph.
    bool coefficients(const CoefficientRows& next,std::int32_t gain) noexcept {
        if(!prepared_||active_||!valid(next,gain))return false;
        coefficients_=next;gain_=gain;return true;
    }
    bool beginVector(std::size_t frames,unsigned gainShift) noexcept {
        if(!prepared_||active_||frames<2||frames>128||(frames&1u)||gainShift>8)return false;
        if(topology_.postGain)for(unsigned channel=0;channel<2;++channel)
            if(!gainVector_[channel].begin(gain_,gainHistory_[channel],frames,gainShift,true))return false;
        size_=frames;index_=0;active_=true;return true;
    }
    std::optional<WordStereo> step(WordStereo input) noexcept {
        if(!active_||!sampleWord(input[0])||!sampleWord(input[1]))return std::nullopt;
        auto output=input;
        for(unsigned stage=0;stage<topology_.sections;++stage) {
            const auto& row=coefficients_[stage];
            const BiquadCoefficients c{row[0],row[1],row[2],row[3],row[4]};
            for(unsigned channel=0;channel<2;++channel) {
                auto& state=state_[stage][channel];
                switch(topology_.chain[stage]) {
                case Section::scaledBiquad:
                    output[channel]=scaledBiquad(output[channel],c,state,index_,size_);break;
                case Section::biquad:
                    output[channel]=biquad(output[channel],c,state.history);break;
                case Section::firstOrder: {
                    FirstOrderState first{state.history.input1,state.history.output1};
                    output[channel]=firstOrder(output[channel],{row[0],row[1],row[2]},first);
                    state.history.input1=first.previousInput;state.history.output1=first.previousOutput;
                    break;
                }
                }
            }
        }
        if(topology_.postGain)for(unsigned channel=0;channel<2;++channel)
            output[channel]=*gainVector_[channel].step(output[channel]);
        if(++index_==size_)active_=false;
        return output;
    }
    bool prepared()const noexcept{return prepared_;}
    bool active()const noexcept{return active_;}
    unsigned selector()const noexcept{return topology_.selector;}
    std::size_t vectorIndex()const noexcept{return index_;}
    const std::array<std::array<ScaledBiquadState,2>,3>& histories()const noexcept{return state_;}
    const std::array<GainHistory,2>& gainHistories()const noexcept{return gainHistory_;}
private:
    static bool valid(const CoefficientRows& rows,std::int32_t gain) noexcept {
        if(!sampleWord(gain))return false;
        for(const auto& row:rows)for(auto word:row)if(!sampleWord(word))return false;
        return true;
    }
    FixedTopology topology_{};
    CoefficientRows coefficients_{};
    std::array<std::array<ScaledBiquadState,2>,3> state_{};
    std::array<GainHistory,2> gainHistory_{};
    std::array<GainVector,2> gainVector_{};
    std::int32_t gain_=0;
    std::size_t size_=0,index_=0;
    bool prepared_=false,active_=false;
};
} // namespace virion::ti2::character

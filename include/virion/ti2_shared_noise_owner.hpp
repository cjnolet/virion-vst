#pragma once
#include "ti2_phase_history.hpp"
#include "ti2_lfo_word_source.hpp"
#include "ti2_noise_color.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <algorithm>
#include <array>
#include <cstdint>

namespace virion::ti2::shared_noise {
using Word=std::int32_t;
using Buffer=std::array<Word,512>;
inline Word wrap(std::uint32_t value)noexcept {
    return Word(dsp_lab::sign_extend(value&0xffffffu,24));
}
// Actual P922 endpoint and ordered four-cell stores. Store receives the
// relative cell index at each original write point; a caller staging into an
// outer transaction owns rollback of any already accepted prefix on failure.
struct FilterSeedReturn {std::int64_t accumulator=0;Word b=0;unsigned next=0;};
template<class Store>inline std::optional<Word> randomizeFilterSeedWith(std::array<Word,4>& original,const Store& store,FilterSeedReturn* returned=nullptr)noexcept {
    for(auto x:original)if(x < -8388608||x>8388607)return std::nullopt;
    auto next=original;std::uint32_t a=std::uint32_t(next[0]);Word b=next[1];unsigned cursor=1;
    for(unsigned i=0;i<4;++i) {
        const auto pending=next[cursor];cursor=(cursor+1)&3u;const auto sum=std::uint64_t(a)+std::uint32_t(b);a=std::uint32_t(sum);
        next[cursor]=wrap(a);if(!store(cursor,next[cursor]))return std::nullopt;
        a=(a&0xff000000u)|(((a<<1)|std::uint32_t(sum>>32))&0xffffffu);b=pending;
    }
    const auto value=wrap((a^0xffffffu)^0x200u);next[cursor]=value;if(!store(cursor,value))return std::nullopt;
    FilterSeedReturn result;const auto accumulator=(a&0xff000000u)|(std::uint32_t(value)&0xffffffu);
    result.accumulator=(accumulator<=0x7fffffffu?std::int64_t(accumulator):std::int64_t(accumulator)-0x100000000LL)*0x1000000;
    result.b=b;result.next=(cursor+1)&3u;original=next;if(returned)*returned=result;return value;
}
// Preserved typed API. Both consumers share the same actual seed algorithm.
inline std::optional<Word> randomizeFilterSeed(std::array<Word,4>& original,std::int64_t* actualAccumulator=nullptr) noexcept {
    FilterSeedReturn returned;const auto value=randomizeFilterSeedWith(original,[](unsigned,Word)noexcept{return true;},&returned);
    if(value&&actualAccumulator)*actualAccumulator=returned.accumulator;return value;
}
// Actual X4C000..4C1FF and Y46AC3. Initialization requires a complete supplied
// owner snapshot. No independent seed, host clock or native RNG is introduced.
class Owner final {
public:
    using rt_history=dsp_lab::runtime::FixedFirstOrder24Q22State;
    bool initialize(const Buffer& actual,Word output46AC3)noexcept {
        if(!phase_history::word(output46AC3))return false;
        for(auto v:actual)if(!phase_history::word(v))return false;
        cells_=actual;output_=output46AC3;initialized_=true;return true;
    }
    bool initialized()const noexcept{return initialized_;}
    const Buffer& cells()const noexcept{return cells_;}
    Word output46AC3()const noexcept{return output_;}
    std::optional<lfo_words::SourceContext> lfoContext()const noexcept {
        if(!initialized_)return {};return lfo_words::SourceContext{cells_[0]};
    }
    // The existing phase-cache transaction now advances these same cells.
    // Cache hits retain the shared noise state; misses consume three original
    // P4FE7E visits. Cache timestamps and caller part identities stay explicit.
    bool admitPhase(phase_history::Cache& cache,Word part,
                    phase_history::PhaseWords& phase)noexcept {
        if(!initialized_)return false;
        auto next=cache;auto result=phase;
        phase_history::RandomState state(cells_[0],cells_[1],output_);
        if(!next.admit(part,result,state).applied)return false;
        cache=next;phase=result;cells_[0]=state.current4C000;output_=state.output46AC3;
        return true;
    }
    // Publish P922's four-cell update and its actual Y46AC3 result together.
    std::optional<Word> randomizeFilterSeed()noexcept {
        if(!initialized_)return {};
        std::array<Word,4> cells;std::copy_n(cells_.begin(),4,cells.begin());
        const auto result=shared_noise::randomizeFilterSeed(cells);if(!result)return {};
        std::copy(cells.begin(),cells.end(),cells_.begin());output_=*result;return result;
    }
    // P4FE94 clears exactly64 cells, retaining the rest of the shared buffer.
    bool clearFirst64()noexcept {
        if(!initialized_)return false;
        std::fill_n(cells_.begin(),64,0);return true;
    }
    // P4FE7E is the same owner used by the phase cache. MOVE A1 wraps rather
    // than using a saturating accumulator transfer.
    bool advancePhase()noexcept {
        if(!initialized_)return false;
        phase_history::RandomState state(cells_[0],cells_[1],output_);
        if(!state.advance())return false;
        cells_[0]=state.current4C000;output_=state.output46AC3;return true;
    }
    // P4FE49..57 feedback core, stopping BEFORE the distinct colored filters.
    // inPlace identifies actual R6=$4C000; otherwise R6 names a distinct X
    // source vector. The final store to noise cell1 remains part of the core.
    // This is not admission of the complete P4FE48 colored-noise callback.
    bool feedbackVector(unsigned frames,bool inPlace,Buffer& output)noexcept {
        if(!initialized_||!span(frames))return false;
        auto cells=cells_;auto result=output;
        std::uint32_t a=std::uint32_t(cells[0]);Word x=cells[1];unsigned cursor=1;
        for(unsigned i=0;i<frames;++i) {
            const auto sum=std::uint64_t(a)+std::uint32_t(x);a=std::uint32_t(sum);
            const auto next=cells[cursor];cursor=(cursor+1)&(frames-1);
            result[i]=wrap(a);if(inPlace)cells[i]=result[i];
            a=rotate(a,unsigned(sum>>32));x=next;
        }
        cells[cursor]=wrap((a^0xffffffu)^0x200u);
        if(inPlace)std::copy_n(cells.begin(),frames,result.begin());
        cells_=cells;output=result;return true;
    }
    // P4FDF2's actual white-color branch (Ypart13=$400000), including the
    // zero-amount early return. Input/output is original Y:C00; X noise cells
    // update in their original read/store/ROL order. Other colors stay outside
    // this entrypoint and require their original filter/graph context.
    bool mixWhite(unsigned frames,Word amount,Buffer& sourceY)noexcept {
        if(!initialized_||!span(frames)||!phase_history::word(amount))return false;
        for(unsigned i=0;i<frames;++i)if(!phase_history::word(sourceY[i]))return false;
        if(!amount)return true;
        auto cells=cells_;auto result=sourceY;
        std::uint32_t a=std::uint32_t(cells[0]);Word x=cells[1];unsigned cursor=1;
        for(unsigned i=0;i<frames;++i) {
            const auto sum=std::uint64_t(a)+std::uint32_t(x);a=std::uint32_t(sum);
            const auto mixed=std::int64_t(result[i])*16777216+2*std::int64_t(amount)*x;
            const auto next=cells[cursor];cursor=(cursor+1)&(frames-1);
            cells[cursor]=wrap(a);a=rotate(a,unsigned(sum>>32));x=next;
            result[i]=dsp_lab::runtime::floorShiftClampI64x2<24,24>({mixed,0})[0];
        }
        cells[cursor]=wrap((a^0xffffffu)^0x200u);
        cells_=cells;sourceY=result;return true;
    }
    // Complete P4FE48 generation/filter callback. The caller supplies the
    // actual expanded history, color and executing-DSP rate coordinate.
    bool coloredVector(const noise_color::Resources& resources,unsigned frames,
            Word color,Word rate,rt_history& history,bool inPlace,Buffer& output,
            noise_color::Scratch& scratch)noexcept {
        if(!scratch.valid())return false;
        const auto coefficients=noise_color::produce(resources,color,rate);
        if(!coefficients)return false;
        auto next=*this;auto result=output;auto h=history;
        if(!next.feedbackVector(frames,inPlace,result)||
           !noise_color::filter(result.data(),frames,*coefficients,h))return false;
        if(inPlace)std::copy_n(result.begin(),frames,next.cells_.begin());
        scratch.halfFrames4856E=Word(frames/2);
        if(!coefficients->highpass) {
            scratch.interpolationY4847A=Word(dsp_lab::sign_extend(scratch.partTargetR4,24));
            scratch.sourceSelectorWrite=coefficients->shape; // P4FE65 parallel MOVE A,Y:E
        } else scratch.sourceSelectorWrite.reset();
        *this=next;output=result;history=h;return true;
    }
    // P4FE33: the colored vector is generated in the canonical shared X bank.
    bool generateShared(const noise_color::Resources& resources,unsigned frames,
            Word color,Word rate,rt_history& history,noise_color::Scratch& scratch)noexcept {
        if(!scratch.valid())return false;
        const Word originalHalf=scratch.halfFrames4856E;
        Buffer output=cells_;
        if(!coloredVector(resources,frames,color,rate,history,true,output,scratch))return false;
        scratch.halfFrames4856E=originalHalf;
        return true;
    }
    // Full P4FDF2. The Split graph redirects generation to the shared bank;
    // internal-noise FM callback6BC reuses that bank without generating again.
    // The original X/Y source arrays are distinct and retain their untouched tail.
    bool mix(const noise_color::Resources& resources,unsigned frames,Word amount,
            Word color,Word rate,std::uint32_t sourceGraph,std::uint32_t sourceCallback,
            rt_history& history,Buffer& sourceX,Buffer& sourceY,
            noise_color::Scratch& scratch)noexcept {
        if(!initialized_||!span(frames)||!phase_history::word(amount)||&sourceX==&sourceY||
           !scratch.valid())return false;
        if(!amount){scratch.sourceSelectorWrite.reset();return true;}
        if(color==0x400000) {
            if(!mixWhite(frames,amount,sourceY))return false;
            scratch.sourceSelectorWrite.reset();return true;
        }
        if(sourceGraph>0xffffff||sourceCallback>0xffffff)return false;
        for(unsigned i=0;i<frames;++i)if(!phase_history::word(sourceY[i]))return false;
        auto next=*this;auto x=sourceX;auto y=sourceY;auto h=history;
        auto context=scratch;context.sourceSelectorWrite.reset();
        Buffer noise=sourceCallback==0x6bc?cells_:sourceX;
        if(sourceCallback!=0x6bc) {
            const bool inPlace=sourceGraph==0x50201;
            if(!next.coloredVector(resources,frames,color,rate,h,inPlace,noise,context))return false;
            if(!inPlace)x=noise;
        }
        for(unsigned i=0;i<frames;++i) {
            const auto accumulator=std::int64_t(y[i])*16777216+2*std::int64_t(amount)*noise[i];
            y[i]=dsp_lab::runtime::floorShiftClampI64x2<24,24>({accumulator,0})[0];
            next.cells_[i]=noise[i];
        }
        context.halfFrames4856E=scratch.halfFrames4856E;scratch=context;
        *this=next;sourceX=x;sourceY=y;history=h;return true;
    }
private:
    static bool span(unsigned frames)noexcept{return frames>=64&&frames<=512&&!(frames&(frames-1));}
    static std::uint32_t rotate(std::uint32_t a,unsigned carry)noexcept {
        return (a&0xff000000u)|(((a<<1)|carry)&0xffffffu);
    }
    Buffer cells_{};Word output_=0;bool initialized_=false;
};
} // namespace virion::ti2::shared_noise

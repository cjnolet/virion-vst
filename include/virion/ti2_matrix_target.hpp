#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <algorithm>
#include <array>
#include <optional>
#include <cstdint>

namespace virion::ti2 {
// P:$1B4/$1BD. Input is the stored seven-bit amount minus64. The
// positive endpoint expands from127 to128 before centering and doubling.
inline std::int32_t matrixDepthWord(int signedAmount) noexcept {
    const auto raw=std::clamp(signedAmount+64,0,127);
    return raw==127?0x7fffff:std::int32_t((raw-64)*131072);
}

// Original X:(target+$D6/$D7) retained signed48 accumulator. Its scale is
// one eighth of the full 56-bit MAC accumulator, not a normalized offset.
// Receiver publication clamps negative coordinates, independently of retained
// state: an opposing later edit must recover from below zero without drift.
class MatrixTarget {
public:
    explicit MatrixTarget(std::int32_t baseQ16=0) noexcept { seed(baseQ16); }
    void seed(std::int32_t baseQ16) noexcept { retained_=std::int64_t(baseQ16)*2097152; }
    void restore(std::int32_t high,std::uint32_t low) noexcept {
        retained_=std::int64_t(high)*16777216+(low&0xffffffu);
    }
    std::int64_t retained() const noexcept { return retained_; }
    std::int32_t high() const noexcept {
        return dsp_lab::runtime::floorShiftClampI64x2<24,24>({retained_,0})[0];
    }
    std::uint32_t low() const noexcept { return std::uint32_t(retained_)&0xffffffu; }
    // P:$20E-$21A and P:$51CA4-$51CB5. Products remain full precision;
    // ASR3 changes persistence only, while A (before ASR) is published.
    std::int32_t replaceSource(std::int32_t oldSource,std::int32_t newSource,
                               std::int32_t amount) noexcept {
        return transfer(retained_*8+2*(std::int64_t(newSource)-oldSource)*amount);
    }
    std::int32_t replaceAmount(std::int32_t source,std::int32_t oldAmount,
                               std::int32_t newAmount) noexcept {
        return transfer(retained_*8+2*std::int64_t(source)*(std::int64_t(newAmount)-oldAmount));
    }
    // P:$51DA7-$51DB5: attaching a destination intentionally reads only
    // the previous high word, rounds B, and writes only its high word.
    std::int32_t attach(std::int32_t source,std::int32_t amount) noexcept {
        const auto previousLow=low();
        const auto full=std::int64_t(high())*134217728+2*std::int64_t(source)*amount;
        const auto result=transfer(full);
        const auto truncated=full-std::int64_t(std::uint64_t(full)&7u);
        const auto rounded=dsp_lab::runtime::roundShiftEvenClampI64x2<27,24>({truncated,0})[0];
        restore(rounded,previousLow);
        return result;
    }
    // P:$CFA-$D08: changing an owned target base uses the expanded receiver
    // word and MACR in the retained domain before restoring ASL3 publication.
    struct BasePublication {std::int32_t coordinate,accumulatorWord;};
    BasePublication replaceBaseWords(std::int32_t oldBase,std::int32_t newBase) noexcept {
        const auto value=retained_+(std::int64_t(newBase)-oldBase)*2097152;
        // MACR retains A's extension. Only the X(high) store saturates; CB4
        // then ASL3s that same A before entering the callback (without TFR).
        const auto rounded=dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({value,0})[0];
        restore(std::clamp(rounded,-8388608,8388607),0);
        return {publication(std::int64_t(rounded)*134217728),
                std::int32_t(std::max<std::int64_t>(0,std::int64_t(rounded)*8))};
    }
    std::int32_t replaceBase(std::int32_t oldBase,std::int32_t newBase) noexcept {
        return replaceBaseWords(oldBase,newBase).coordinate;
    }
    std::int32_t coordinate() const noexcept { return publication(retained_*8); }
private:
    static std::int32_t publication(std::int64_t accumulator) noexcept {
        return accumulator<0?0:dsp_lab::runtime::floorShiftClampI64x2<24,24>({accumulator,0})[0];
    }
    std::int32_t transfer(std::int64_t accumulator) noexcept {
        // B->X(high) is a saturated transfer; B0 remains its low24 bits.
        const auto high=dsp_lab::runtime::floorShiftClampI64x2<27,24>({accumulator,0})[0];
        const auto low=std::uint32_t(std::uint64_t(accumulator)>>3)&0xffffffu;
        restore(high,low);
        return publication(accumulator);
    }
    std::int64_t retained_=0;
};
// Part-owned destination1 controller subset. Explicit route snapshots model
// incremental native host edits; source notifications preserve every leg's
// previous source and amount, rather than rebuilding a floating sum.
struct PatchVolumeMatrixRoute {
    bool active=false;
    std::int32_t source=0,amount=0;
};
class PatchVolumeMatrixTarget {
public:
    void reset() noexcept { *this=PatchVolumeMatrixTarget{}; }
    std::optional<std::int32_t> coordinate() const noexcept {
        return initialized_ && available_?std::optional<std::int32_t>{published_}:std::nullopt;
    }
    std::int64_t retained() const noexcept {return target_.retained();}
    void update(unsigned raw,const std::array<PatchVolumeMatrixRoute,18>& next,bool supported,
                unsigned sourceNotifications=0) noexcept {
        const auto base=std::int32_t(std::min(raw,127u)*65536);
        if(!initialized_) {
            target_.seed(base);base_=base;raw_=raw;published_=base;initialized_=true;
        }
        const bool any=std::any_of(next.begin(),next.end(),[](const auto& route){return route.active;});
        if(!supported || (!available_ && any)) {available_=false;return;}
        if(!available_) {routes_={};owners_=0;target_.seed(base);base_=base;published_=base;available_=true;}
        if(raw!=raw_) {
            const auto expanded=base<0x7e0000?base:std::min(2*base-0x7e0000,0x7fffff);
            published_=owners_?target_.replaceBase(base_,expanded):base;
            base_=owners_?expanded:base;raw_=raw;
            if(!owners_)target_.seed(base_);
        }
        for(unsigned i=0;i<routes_.size();++i)if(routes_[i].active && !next[i].active) {
            if(--owners_)published_=target_.replaceSource(routes_[i].source,0,routes_[i].amount);
            else {target_.seed(base_);published_=base_;}
        }
        for(unsigned i=0;i<routes_.size();++i) {
            const auto& before=routes_[i];const auto& after=next[i];
            if(!after.active)continue;
            if(!before.active) {++owners_;published_=target_.attach(after.source,after.amount);}
            else {
                if(before.source!=after.source || (sourceNotifications&(1u<<(i/3))))published_=target_.replaceSource(before.source,after.source,before.amount);
                if(before.amount!=after.amount)published_=target_.replaceAmount(after.source,before.amount,after.amount);
            }
        }
        routes_=next;
    }
private:
    MatrixTarget target_{};
    std::array<PatchVolumeMatrixRoute,18> routes_{};
    std::int32_t base_=0,published_=0;
    unsigned raw_=0,owners_=0;
    bool initialized_=false,available_=true;
};
} // namespace virion::ti2

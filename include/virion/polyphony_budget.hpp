#pragma once
#include "patch.hpp"
#include <algorithm>
#include <array>
#include <cstddef>

namespace virion {

// Access TI Quickstart pp42–43 documents individual polyphony reductions.
// Applying them together once per patch is Virion's explicit approximation,
// not a recovered TI2 allocation formula or a measured CPU guarantee.
struct PolyphonyBudget {
    unsigned unisonVoicesPerNote=1;
    bool analogFilter=false,thirdOscillator=false,complexGenerator=false;
    unsigned numerator=1,denominator=1;

    double relativeComplexity() const noexcept { return double(denominator)/numerator; }
    double remainingFraction() const noexcept { return double(numerator)/denominator; }

    // Floor the complete rational expression once. At least one note remains
    // available for a nonzero pool, even when the estimate falls below one;
    // runtime measurements must identify patches that exceed that budget.
    std::size_t noteLimit(std::size_t referenceNotes) const noexcept {
        if(!referenceNotes)return 0;
        const auto notes=(referenceNotes/denominator)*numerator+
            ((referenceNotes%denominator)*numerator)/denominator;
        return std::clamp<std::size_t>(notes,1,referenceNotes);
    }
};

inline PolyphonyBudget estimatePolyphonyBudget(const Patch& patch) noexcept {
    PolyphonyBudget result;
    result.unisonVoicesPerNote=unsigned(std::clamp(int(patch.unison),1,int(UnisonCount::eight)));
    result.denominator=result.unisonVoicesPerNote;
    result.analogFilter=analogFilterMode(patch.filter1Mode)||analogFilterMode(patch.filter2Mode);
    // Slave mixes the existing OSC2 sample, so it adds no source oscillator.
    result.thirdOscillator=independentOscillator3(patch) && patch.oscillator3Level>0;
    const std::array<Waveform,3> waves{{patch.oscillator1,patch.oscillator2,patch.oscillator3}};
    for(unsigned osc=0;osc<waves.size();++osc) {
        if(osc==2 && !result.thirdOscillator)continue;
        if(waves[osc]==Waveform::wavetable &&
           (patch.ti2WavePWM[osc]||patch.ti2GrainMode[osc]==5||patch.ti2GrainMode[osc]==7))
            result.complexGenerator=true;
    }
    if(result.analogFilter)result.denominator*=2;
    if(result.thirdOscillator){result.numerator*=3;result.denominator*=4;}
    if(result.complexGenerator)result.denominator*=2;
    return result;
}

} // namespace virion

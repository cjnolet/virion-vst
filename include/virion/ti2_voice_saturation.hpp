#pragma once
#include "ti2_filter.hpp"

namespace virion::ti2 {

struct VoiceSaturationState {
    int32_t input=0,output=0;
};

struct BitReducerVoiceSaturationDrive {
    int32_t quantizer=0,reconstruction=0;
};

// The Bit Reducer uses a rounded signed level and an independently truncated
// reciprocal. Drive is the original unsigned control in Q16.
inline BitReducerVoiceSaturationDrive bitReducerVoiceSaturationDrive(
    const std::array<int32_t,9>& gain,int32_t drive,int32_t postGain=0x7fffff) noexcept {
    const auto boundedDrive=std::clamp(drive,0,0x7fffff);
    const int64_t coordinate=16*std::max(2*int64_t(boundedDrive)-0x800000,int64_t{0});
    const auto quantizer=filterWord(filterControlInterpolation(gain,coordinate));
    const int64_t reciprocal=(int64_t{0x800}<<23)/quantizer;
    return {quantizer,filterWord(2*reciprocal*postGain)};
}

inline int32_t bitReducerVoiceSaturation(int32_t sample,
    const BitReducerVoiceSaturationDrive& drive) noexcept {
    constexpr int64_t unit=int64_t{1}<<24;
    const auto quantizerInput=filterFloor(2*int64_t(sample)*drive.quantizer,1024);
    const auto lower=filterFloor(quantizerInput,unit);
    const auto fraction=quantizerInput-lower*unit;
    const auto rounded=lower+(fraction>unit/2 || (fraction==unit/2 && lower%2!=0));
    return filterWord((int64_t{1}<<23)*rounded*drive.reconstruction);
}

inline int32_t voiceSaturationFollowPitch(unsigned note,int32_t transposeWord) noexcept {
    return int32_t(std::clamp((int64_t(note)-60)*65536+filterFloor(transposeWord,2),
                             int64_t{-0x800000},int64_t{0x7fffff}));
}

inline int32_t rateReducerVoiceSaturationIncrement(const std::array<int32_t,23>& nodes,
    int32_t drive,int32_t followPitch,int32_t rateMultiplier) noexcept {
    constexpr int64_t unit=int64_t{1}<<24;
    const auto inverted=2*(0x800000-int64_t(drive));
    const auto truncated=std::clamp(inverted,int64_t{-0x800000},int64_t{0x7fffff});
    const auto follow=filterWord(8*int64_t(followPitch)*0x3e0000);
    const auto expanded=(inverted+follow)*unit+2*truncated*(0x10000+0x200);
    const auto coordinate=44*int64_t(std::max(filterWord(expanded),0));
    const auto interpolated=filterControlInterpolation(nodes,coordinate);
    const auto step=filterWord(interpolated);
    return step>=0x400000 ? filterWord(2*interpolated) :
                           filterWord(4*int64_t(step)*rateMultiplier);
}

// input holds the low 23 bits of phase and output holds the previous capture.
// The word captured on a wrap becomes audible on the following sample.
inline int32_t rateReducerVoiceSaturation(VoiceSaturationState& state,
    int32_t increment,int32_t sample) noexcept {
    const auto output=state.output;
    state.input+=increment;
    if(state.input>=0x800000) {
        state.input-=0x800000;
        state.output=sample;
    }
    return output;
}

inline int32_t voiceSaturationCutoff(int32_t drive,int32_t followPitch,
    int32_t rateOffset,bool highpass) noexcept {
    const auto base=highpass ? 2*int64_t(drive)-0x800000 : 2*(0x800000-int64_t(drive));
    const auto follow=filterWord(4*int64_t(followPitch)*0x225000);
    return int32_t(std::clamp(std::max(base+follow,int64_t{0})+rateOffset,
                             int64_t{0},int64_t{0x7fffff}));
}

struct VoiceSaturationFilterCoefficients {
    int32_t feedforward=0,feedback=0;
};

// The cutoff coordinate is a signed Q23 word after key and rate offsets.
// Preserve both interpolation fractions until after computing feedback.
inline VoiceSaturationFilterCoefficients voiceSaturationFilterCoefficients(
    const std::array<int32_t,64>& cutoffPairs,int32_t cutoffInput,bool highpass) noexcept {
    constexpr int64_t unit=int64_t{1}<<23;
    const int64_t coordinate=31*int64_t(std::clamp(cutoffInput,0,0x7fffff));
    const auto index=size_t(coordinate/unit)*2;
    const auto fraction=coordinate%unit;
    const auto interpolate=[&](size_t i) {
        return unit*cutoffPairs[i]+fraction*(cutoffPairs[i+2]-cutoffPairs[i]);
    };
    const auto high=interpolate(index);
    const auto low=interpolate(index+1);
    return {int32_t(filterFloor(highpass?high:low,unit)),
            int32_t(filterFloor(high-low,unit))};
}

template<bool Highpass>
inline int32_t voiceSaturationFilter(VoiceSaturationState& state,
    const VoiceSaturationFilterCoefficients& coefficients,int32_t sample) noexcept {
    const int64_t source=int64_t(sample)+(Highpass?-state.input:state.input);
    const int64_t sum=source*coefficients.feedforward+int64_t(state.output)*coefficients.feedback;
    const int32_t output=filterWord(4*sum);
    state.input=sample;
    state.output=output;
    return output;
}

struct RectifierVoiceSaturationDrive {
    int32_t pre=0,positive=0;
};

inline RectifierVoiceSaturationDrive rectifierVoiceSaturationDrive(unsigned raw) noexcept {
    const int boundedRaw=int(std::min(raw,127u));
    const int adapted=boundedRaw+std::max(boundedRaw-126,0);
    const int depth=std::max(adapted-64,0);
    constexpr int32_t unit=65536;
    return {std::min((64+depth)*unit,0x7fffff),
            std::min((128-4*depth)*unit,0x7fffff)};
}

inline int32_t rectifierVoiceSaturation(VoiceSaturationState& state,
    const RectifierVoiceSaturationDrive& drive,const VoiceSaturationFilterCoefficients& coefficients,
    int32_t sample) noexcept {
    const int32_t shaped=filterWord(4*int64_t(sample)*drive.pre);
    const int32_t rectified=sample>0?filterWord(2*int64_t(shaped)*drive.positive):shaped;
    return voiceSaturationFilter<true>(state,coefficients,rectified);
}

} // namespace virion::ti2

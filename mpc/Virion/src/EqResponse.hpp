#pragma once

#include "../../../include/virion/effects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace virion_visual {

inline constexpr std::size_t eqResponsePoints=49;
inline constexpr double eqMinimumFrequency=20.;
inline constexpr double eqMaximumFrequency=20000.;
inline constexpr double eqResponseRangeDb=36.;

using EqualizerBands=std::array<virion::ExtendedEffects::EqualizerSection,3>;

inline double equalizerFrequencyAt(double fraction) {
    return eqMinimumFrequency*std::pow(eqMaximumFrequency/eqMinimumFrequency,fraction);
}

inline double equalizerFrequency(std::size_t point) {
    return equalizerFrequencyAt(double(point)/double(eqResponsePoints-1));
}

// Evaluate the edited EQ settings with the audio path's coefficient design.
// Live modulation is outside the editor curve. Hold the Nyquist value when
// the host sample rate puts part of the fixed display axis above Nyquist.
inline std::complex<double> equalizerDelay(double frequency,double rate) {
    return std::polar(1.,-2.*virion::pi*std::min(frequency,rate*.5)/rate);
}

inline float equalizerLevel(const EqualizerBands& bands,std::complex<double> delay) {
    const auto squared=delay*delay;
    double magnitude=1.;
    for(const auto& band:bands) {
        const auto numerator=band.b0+band.b1*delay+band.b2*squared;
        const auto denominator=1.+band.a1*delay+band.a2*squared;
        magnitude*=std::abs(numerator)/std::max(std::abs(denominator),1e-15);
    }
    const auto db=20.*std::log10(std::max(magnitude,1e-15));
    return float(std::clamp(.5+db/(2.*eqResponseRangeDb),0.,1.));
}

inline std::array<float,eqResponsePoints> equalizerResponse(const EqualizerBands& bands,double rate) {
    std::array<float,eqResponsePoints> values{};
    for(std::size_t i=0;i<values.size();++i)
        values[i]=equalizerLevel(bands,equalizerDelay(equalizerFrequency(i),rate));
    return values;
}

inline std::array<float,eqResponsePoints> equalizerResponse(const virion::Patch& patch,double sampleRate,
    const virion::ti2::equalizer::Tables* tables=nullptr) {
    const auto rate=virion::bounded(sampleRate,8000.,192000.,48000.);
    return equalizerResponse(virion::Effects::baseEqualizerCoefficients(patch,rate,tables),rate);
}

} // namespace virion_visual

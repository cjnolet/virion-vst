#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace virion::ti2 {
// A277 shares the same signed carrier in Ring and Frequency Shifter. The
// first eight steps interpolate from zero; later odd steps interpolate anchors.
inline double filterBankCarrierHz(unsigned raw) {
    const int signedDistance=int(std::min(raw,127u))-64;
    const unsigned distance=unsigned(std::abs(signedDistance));
    const auto anchor=[](unsigned index) { return 12000.*std::exp2((int(index)-64)*(3./16.)); };
    double carrier;
    if(distance<8) carrier=anchor(8)*(distance/8.);
    else {
        const unsigned base=distance & ~1u;
        carrier=anchor(base);
        if(distance!=base) carrier=.5*(carrier+anchor(base+2));
    }
    return signedDistance<0?-carrier:carrier;
}

// Recover A277 from the existing ten-octave Ring frequency control carrier.
// Use fractional coordinates for host and matrix edits between MIDI values.
inline double ringCarrierHz(double frequency) {
    const double raw=std::clamp(127./10.*std::log2(frequency/20.),0.,127.);
    if(std::abs(raw-64.)<1.e-5)return 0.; // Round trip through an MPC float.
    const auto lower=unsigned(raw);
    const auto first=filterBankCarrierHz(lower);
    const auto next=filterBankCarrierHz(std::min(lower+1,127u));
    return first+(raw-lower)*(next-first);
}

inline std::array<double,2> filterBankCarrierMix(double mix, bool shifter) {
    const double raw=127.*std::clamp(mix,0.,1.);
    if(shifter) {
        if(raw>=127.)return {0.,1.};
        constexpr double midpoint=.7071067811865475244;
        if(raw<=64.) {
            const double wet=midpoint*raw/64.;
            return {std::sqrt(1.-wet*wet),wet};
        }
        const double dry=midpoint*(128.-raw)/64.;
        return {dry,std::sqrt(1.-dry*dry)};
    }
    // Steady original amplitude ratios at raw 0, 32, 64, 96 and 127.
    // Interpolation is a native approximation between observed controls.
    constexpr std::array<std::array<double,2>,5> levels{{
        {1.,0.}, {.9596,.2565}, {.7803,.5519}, {.4360,.8155}, {0.,1.}
    }};
    const auto first=std::min(3u,unsigned(raw/32.));
    const double t=(raw-32.*first)/(first==3?31.:32.);
    return {levels[first][0]+t*(levels[first+1][0]-levels[first][0]),
            levels[first][1]+t*(levels[first+1][1]-levels[first][1])};
}
}

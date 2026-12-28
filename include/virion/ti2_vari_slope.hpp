#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace virion::ti2 {

inline constexpr unsigned bpVariSlopeType=11;

struct VariSlopeBandpass {
    double frequencyHz;
    double bandwidthQ;
    double order;
    double resonanceGainDb;
    double resonanceQ;
};

// Measured TI2 BP VariSlope control response. The supplied frequency is the
// legacy 20 Hz * 2^(10 * raw/127) carrier, while Poles is signed around raw64.
// The returned order blends adjacent normalized band-pass cascade taps.
// Resonance gain describes the narrow peak above raw32. This is an
// approximation of the observed response, with coefficients shared by presets.
inline VariSlopeBandpass variSlopeBandpass(double frequency, double poles,
                                          double slope, double resonanceQ) {
    constexpr std::array poleKnots{0., 1., 15., 22., 31., 32., 39., 40.,
                                   42., 63., 64., 65., 95., 96., 126., 127.};
    constexpr std::array poleQ{.30528904, .30756082, .32027324, .28732497,
                               .34030028, .34848677, .40108599, .40739797,
                               .42422132, .55271772, .56125733, .5615742,
                               .50393582, .50987656, .66780443, .67821539};
    constexpr std::array poleOrder{1.0404027, 1.0351001, 1.0547351, 1.4498561,
                                   1.7887892, 1.8105561, 1.8866971, 1.8919548,
                                   1.9044039, 1.9422441, 1.9433099, 1.9442088,
                                   2.7753714, 2.7989205, 3., 3.};
    constexpr std::array slopeKnots{0., 1., 32., 63., 64., 96., 126., 127.};
    constexpr std::array slopeQ{1.4370785, 1.4294724, 1.2008706, 1.0054028, 1.,
                                .83306488, .71462567, .70819728};
    constexpr std::array resonanceKnots{0., 1., 6., 32., 64., 96., 127.};
    constexpr std::array resonanceBandwidth{.87357182, .89567618, 1., 1.839127,
                                             2.0653445, 2.4499031, 2.9468874};
    constexpr std::array peakKnots{32., 64., 96., 127.};
    constexpr std::array peakGain{0., 9.0687013, 18.048415, 26.222099};
    constexpr std::array peakWidth{1., 1.597613, 2.5427209, 4.0152133};
    const auto interpolate = [](const auto& knots, const auto& values, double raw) {
        const auto high = std::upper_bound(knots.begin(), knots.end(), raw);
        if (high == knots.end()) return values.back();
        if (high == knots.begin()) return values.front();
        const auto index = std::size_t(high - knots.begin() - 1);
        const double fraction = (raw - knots[index]) / (knots[index+1] - knots[index]);
        return values[index] + fraction * (values[index+1] - values[index]);
    };
    const double rawCutoff = std::clamp(std::log2(frequency / 20.) * 12.7, 0., 127.);
    const double rawPoles = std::clamp(64. + 64. * poles, 0., 127.);
    const double rawSlope = slope * 127.;
    const double rawResonance = (resonanceQ - .5) * (127. / 19.5);
    return {
        440. * std::exp2((rawCutoff + 16. - 69.) / 12.),
        interpolate(poleKnots, poleQ, rawPoles) * interpolate(slopeKnots, slopeQ, rawSlope) *
            interpolate(resonanceKnots, resonanceBandwidth, rawResonance),
        interpolate(poleKnots, poleOrder, rawPoles),
        interpolate(peakKnots, peakGain, rawResonance),
        interpolate(peakKnots, peakWidth, rawResonance)
    };
}

} // namespace virion::ti2

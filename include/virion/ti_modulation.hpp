#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace virion {

// The source and destination fields use the original TI ordinal tables.
struct TIMatrixSlot {
    std::uint8_t source = 0;
    std::array<std::uint8_t, 3> destinations{};
    std::array<std::int8_t, 3> amounts{};
};

struct TILfoControls {
    bool envelope = false, mono = false;
    std::int8_t contour = 0;
    std::uint8_t keyFollow = 0, trigger = 0, fade = 0, destination = 0, extraWave = 0;
    std::int8_t amount = 0;
};

// LFO 1 and 2 use signed amounts, while the fixed-target LFO 3 is unipolar.
struct TIModulationSettings {
    bool enabled = false;
    // Classic 256-byte imports retain these fixed targets independently of the matrix.
    bool portableFixedLfo = false;
    std::array<TIMatrixSlot, 6> slots{};
    std::array<TILfoControls, 3> lfos{};
    std::array<std::uint8_t, 3> softDestinations{}, softNames{};
    std::array<std::int8_t, 5> lfo1Depths{};
    std::array<std::int8_t, 5> lfo2Depths{};
    std::uint8_t portamento = 0, noiseColor = 64, bendUp = 66, bendDown = 62;
    // TI page B 28: 0 Linear, 1 Exponential. Older native patches were linear.
    std::uint8_t benderScale = 0;
    std::uint8_t classicFmSource = 0, classicFmAmount = 0, punch = 0;
    std::int8_t filterFmDepth = 0, velocityFmDepth = 0;
    std::int8_t filterOsc2PitchDepth = 0, pulseWidthVelocity = 0;
    // Original A175/A176/A189 use the expanded bipolar setter, neutral64.
    std::array<std::uint8_t,2> shapeVelocity{{64,64}};
    std::uint8_t panoramaVelocity=64;
    std::uint8_t unisonLfoPhase=64;
    double lfo3Rate = .01;
    unsigned lfo3Wave = 0;
    bool lfo3Sync = false;
    double lfo3Beats = 1.0;
};

// Assignable LFO setters expand saved raw127 to Q23 maximum. Keep the
// separately qualified LFO1 Noise receiver endpoint at exactly one.
inline constexpr double tiAssignableLfoStaticDepth(unsigned lfo,unsigned destination,std::int8_t amount) noexcept {
    return lfo==0 && destination==23 && amount==63 ? 1. :
        amount==63 ? 8388607./8388608. : amount/64.;
}

namespace ti_modulation_detail {
inline constexpr int pitchDepthNumerator(unsigned value,unsigned step) noexcept {
    constexpr std::array<int,9> knots{{0,3,10,26,64,128,256,512,1024}};
    const auto segment=value/step;
    const auto fraction=int(value%step);
    return knots[segment]*int(step)+(knots[segment+1]-knots[segment])*fraction;
}
}
// Fixed Filter Envelope → OSC2 Pitch. Knots are in sixteenths of
// a semitone at each eight-value distance from MIDI neutral. The positive
// terminal MIDI value expands to the full +64 semitone endpoint.
inline constexpr double tiFilterOsc2PitchSemitones(std::int8_t depth) noexcept {
    if (depth >= 63) return 64.;
    if (depth <= -64) return -64.;
    const auto magnitude=unsigned(depth<0?-depth:depth);
    const double value=ti_modulation_detail::pitchDepthNumerator(magnitude,8)/128.;
    return depth < 0 ? -value : value;
}

// LFO1 applies twice the Matrix contribution to the saved depth
// coordinate, then reads the signed pitch curve used by both fixed receivers.
inline constexpr double tiLfo1PitchSemitones(std::int8_t savedDepth, double matrixOffset=0.) noexcept {
    if (matrixOffset==0.) return .5*tiFilterOsc2PitchSemitones(savedDepth);
    const double coordinate=std::clamp(64.+savedDepth+128.*matrixOffset,0.,127.);
    const auto lower=static_cast<unsigned>(coordinate);
    const auto a=.5*tiFilterOsc2PitchSemitones(static_cast<std::int8_t>(int(lower)-64));
    if (lower==127) return a;
    const auto b=.5*tiFilterOsc2PitchSemitones(static_cast<std::int8_t>(int(lower)-63));
    return a+(coordinate-lower)*(b-a);
}

// The fixed LFO 3 pitch destinations use the same curve with separate
// scaling. The original triangle is half scale and pitch uses 4096 words
// per semitone, so this is the depth for a normalized ±1 triangle.
inline constexpr double tiLfo3TrianglePitchSemitones(unsigned amount) noexcept {
    const auto coefficient=amount>=126?65535:4*ti_modulation_detail::pitchDepthNumerator(amount,16);
    return coefficient/8192.;
}
// Original P:$363/$305 triangle for a signed 24-bit phase accumulator.
inline constexpr int32_t tiLfo3TriangleWord(int32_t phase) noexcept {
    return phase<0?0x3fffff+phase-(phase+0x800000+254)/256:0x3fffff-phase;
}

inline constexpr std::array<unsigned, 16> tiMatrixControllers{{1,2,3,4,6,8,9,11,12,13,14,15,16,64,65,66}};

// The original destination table maps88 to the A163 initial-phase handler.
inline constexpr bool hasTIMatrixDestination(unsigned id) noexcept {
    return id < 128;
}

inline constexpr bool tiMatrixCoreDestination(unsigned id) {
    if (id <= 61) return id > 0;
    switch (id) {
    case 73: case 74: case 89: case 90: case 91: case 97: case 98: case 99: case 100: case 101:
    case 114: case 115: case 116: case 123: case 124: case 125: case 126:
        return true;
    default:
        return false;
    }
}

inline constexpr int tiMatrixDepthLeg(unsigned destination) {
    switch (destination) {
    case 82: return 0; case 93: return 1; case 94: return 2;
    case 83: return 3; case 84: return 4; case 80: return 5;
    case 85: return 6; case 86: return 7; case 87: return 8;
    case 120: return 9; case 76: return 10; case 77: return 11;
    case 121: return 12; case 30: return 13; case 31: return 14;
    case 122: return 15; case 75: return 16; case 10: return 17;
    default: return -1;
    }
}
} // namespace virion

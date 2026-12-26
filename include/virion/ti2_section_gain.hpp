#pragma once
#include "ti2_envelope_tables.hpp"
#include <cmath>
namespace virion::ti2 {
// Controller36: signed-word expansion, shared sustain interpolation, then
// accumulator shifts in the source coefficient setter. No firmware data here.
inline std::int32_t oscillatorSectionCoefficient(const EnvelopeTables& tables,unsigned raw) {
    const auto expanded=std::min(std::min(raw,127u)*132104u,0x7fffffu);
    return std::int32_t((interpolateEnvelopeWord(tables.sustain,expanded)+expanded)/8);
}
// The sub and ring setters share the $238 curve. Expand the smoothed 0..1
// control to the original 128 coordinates, retaining fractional modulation.
inline double oscillatorAuxiliaryGain(const EnvelopeTables& tables, double amount) {
    const auto rawQ16 = std::llround(amount * (127.0 * 65536.0));
    const auto coordinate = std::uint32_t((rawQ16 * 66052 + 32768) / 65536);
    const auto shaped = interpolateEnvelopeWord(tables.sustain, coordinate);
    return (coordinate + 3.0 * shaped) / (4.0 * 8388608.0);
}
// The resource is immutable within one render call. Voices at the same
// effective control value can share the result without retaining DSP state.
class OscillatorAuxiliaryGainMemo {
public:
    double gain(const EnvelopeTables& tables, double amount) {
        if (amount != amount_) {
            gain_ = oscillatorAuxiliaryGain(tables, amount);
            amount_ = amount;
        }
        return gain_;
    }
private:
    double amount_ = -1.0;
    double gain_ = 0.0;
};
// Relative to the existing native source adapter's neutral raw64 setting.
// This is not a complete original ingress or output-headroom model.
inline double oscillatorSectionGain(const EnvelopeTables& tables,unsigned raw) {
    return double(oscillatorSectionCoefficient(tables,raw))/oscillatorSectionCoefficient(tables,64);
}
} // namespace virion::ti2

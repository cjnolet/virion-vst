#pragma once
#include "ti2_phaser_words.hpp"
#include <dsp_lab/words.hpp>
#include <optional>

namespace virion::ti2_phaser_words {
// Private-data adapter only. No firmware/table contents, phase clock or engine.
// Parse on the control thread, then keep the value const for its reader lifetime.
// Publication/lifetime synchronization belongs to the caller (e.g. DSP Lab's
// SpscResource<const Tables>); never replace storage while a reader uses it.
struct RawControls {
    unsigned frequency, depth, spread, rate, mix, feedback, stage;
};
struct ControlWords {
    std::int32_t frequency, depthSource, depth, spread;
    std::int32_t rateIncrement, dry, wet, feedback;
    unsigned sections;
};
struct CoefficientResult {
    Coefficients coefficients{};
    std::int32_t frequencyWord = 0, coordinate = 0, cosineWord = 0;
    unsigned index = 0, row = 0, u = 0, v = 0;
    std::int64_t p56 = 0;
};

class Tables final {
public:
    // Eight LE unsigned32 header words, followed by 654 LE signed24 words.
    // Header: magic, version, rate, payload count, spread count, cosine count,
    // axis count, flags (3 = HP + waveform profile). No padding/trailing bytes.
    inline static constexpr std::array<std::uint32_t, 8> header{
        0x52504856u, 2, 48000, 654, 224, 32, 128, 3};
    static constexpr std::size_t byteSize = 32 + 654 * 3;

    // Returns no value on any invalid input. No partial object escapes. This
    // does not authenticate data: the caller owns file/provenance hash checks.
    // No allocation, file access, mutable global storage or fallback tables.
    static std::optional<Tables> parse(const std::uint8_t* data,
                                       std::size_t bytes) {
        if (!data || bytes != byteSize) return std::nullopt;
        constexpr dsp_lab::WordFormat u32{4, 32, dsp_lab::ByteOrder::little};
        constexpr dsp_lab::WordFormat s24{3, 24, dsp_lab::ByteOrder::little};
        for (std::size_t i = 0; i < header.size(); ++i)
            if (dsp_lab::read_unsigned_word(data, 32, i, u32) != header[i])
                return std::nullopt;
        Tables candidate;
        const auto* payload = data + 32;
        for (std::size_t i = 0; i < candidate.words_.size(); ++i)
            candidate.words_[i] = static_cast<std::int32_t>(
                dsp_lab::read_signed_word(payload, bytes - 32, i, s24));
        for (unsigned i = 0; i < 128; ++i)
            if (candidate.words_[rateBase + i] <= 0 ||
                candidate.words_[dryBase + i] < 0 ||
                candidate.words_[wetBase + i] < 0) return std::nullopt;
        return candidate;
    }

    // Immutable callback334 table access only: phase behavior belongs elsewhere.
    std::optional<std::int32_t> waveformWord(unsigned index) const noexcept {
        if (index >= 10) return std::nullopt;
        return words_[644 + index];
    }
    std::int32_t clockOffset() const noexcept { return words_[256]; }
    HighpassCoefficients highpassCoefficients() const noexcept {
        return {words_[641], words_[642], words_[643]};
    }

    // Raw bytes, never float UI carriers. Original free-rate route only;
    // increment is an upstream control word, with no Hz/sync interpretation.
    // Mix words retain their original asymmetric stored scales (425 join).
    // X/Y static feedback words agree; dynamic callers may supply live words.
    std::optional<ControlWords> controls(const RawControls& r) const noexcept {
        if (r.frequency > 127 || r.depth > 127 || r.spread > 127 ||
            r.rate > 127 || r.mix > 127 || r.feedback > 127 || r.stage > 5)
            return std::nullopt;
        const auto f = static_cast<std::int32_t>(r.frequency * 65536);
        const auto d = static_cast<std::int32_t>(r.depth * 65536);
        return ControlWords{f, d, transfer(2 * std::int64_t(d) * (0x7fffff - f)),
            static_cast<std::int32_t>(0x500000 - r.spread * 40960),
            words_[rateBase + r.rate], words_[dryBase + r.mix],
            words_[wetBase + r.mix], 122880 * (static_cast<int>(r.feedback) - 64),
            r.stage + 1};
    }

    // Original LFO accumulator supplied by caller; does not advance/initialize
    // phase. Preserve the left fractional tail. Right explicitly drops it
    // before adding 0x020000. Inputs are signed56 and signed24, respectively.
    static std::optional<std::array<std::int64_t, 2>> effectiveCoordinates(
        std::int64_t lfo56, std::int32_t frequency, std::int32_t depth) noexcept {
        if (!signed56(lfo56) || !signed24(frequency) || !signed24(depth))
            return std::nullopt;
        const auto lfo = transfer(lfo56 + std::int64_t{0x400000} * unit);
        const auto left = std::int64_t(frequency) * unit + 2 * std::int64_t(lfo) * depth;
        return std::array<std::int64_t, 2>{left,
            (std::int64_t(transfer(left)) + 0x020000) * unit};
    }

    // 48k profile only. E is signed56, spread is an actual word in the qualified
    // [0,0x500000] domain (static raw controls use [40960,0x500000]). Invalid
    // arguments leave output untouched. Every product/interpolation retains
    // accumulator precision until the original floor/clamp transfer. No round,
    // tangent/sine, per-product truncation, smoothing, allocation or phase law.
    bool coefficients(std::int64_t effective56, std::int32_t spread,
                      CoefficientResult& output) const noexcept {
        if (!signed56(effective56) || spread < 0 || spread > 0x500000) return false;
        CoefficientResult r;
        const auto adjusted = effective56 + std::int64_t(clockOffset()) * unit;
        r.frequencyWord = transfer(adjusted < 0 ? 0 : adjusted);
        r.coordinate = 512 + shared::floorShiftClampI64x2<23, 32>(
            {std::int64_t(r.frequencyWord) * 7424, 0})[0];
        r.index = static_cast<unsigned>(r.coordinate) / 256;
        r.u = (static_cast<unsigned>(r.coordinate) % 256) * 32768;
        const auto s = static_cast<unsigned>(shared::floorShiftClampI64x2<23, 32>(
            {std::int64_t(spread) * 2048, 0})[0]);
        r.row = s / 256; r.v = (s % 256) * 32768;
        const auto at = r.row * 32 + r.index;
        const auto a = interpolate(words_[at], words_[at + 1], r.u);
        const auto b = interpolate(words_[at + 32], words_[at + 33], r.u);
        r.p56 = a + 2 * std::int64_t(transfer(b - a)) * r.v;
        r.cosineWord = transfer(interpolate(words_[224 + r.index],
                                            words_[225 + r.index], r.u));
        const auto h = 2 * std::int64_t(r.cosineWord) * transfer((std::int64_t{1} << 46) + r.p56);
        r.coefficients = {transfer(r.p56), transfer(-h), 0x400000,
                          transfer(h), transfer(-r.p56)};
        output = r;
        return true;
    }
private:
    Tables() = default;
    static constexpr std::int64_t unit = std::int64_t{1} << 24;
    static constexpr std::size_t rateBase = 257, dryBase = 385, wetBase = 513;
    std::array<std::int32_t, 654> words_{};
    static bool signed24(std::int32_t n) noexcept { return n >= -8388608 && n <= 8388607; }
    static bool signed56(std::int64_t n) noexcept {
        return n >= -(std::int64_t{1} << 55) && n < (std::int64_t{1} << 55);
    }
    static std::int32_t transfer(std::int64_t n) noexcept {
        return shared::floorShiftClampI64x2<24, 24>({n, 0})[0];
    }
    static std::int64_t interpolate(std::int32_t a, std::int32_t b,
                                     unsigned fraction) noexcept {
        return std::int64_t(a) * unit + 2 * (std::int64_t(b) - a) * fraction;
    }
};
} // namespace virion::ti2_phaser_words

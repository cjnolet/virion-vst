#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>

namespace virion::ti2::voice_vector {
// P530C4's inputs are original Y55FD9/Y55FDA/Y56267. The first two
// belong to the active source graph; they are not host callback geometry.
// Y16 is the original integer one. This bounded composition admits the
// existing 2..512-word gain kernel and nonnegative envelope shift only.
struct Context {
    unsigned gainShift=0;       // Y4856F
    unsigned frames=0;          // Y4856C
    unsigned modulo=0;          // Y4856D
    unsigned envelopeShift=0;   // Y4856B
    unsigned halfFrames=0;      // Y4856E
    unsigned additionalPasses=0;// Y48570
    unsigned sourceModulo=0;    // M6 at P530E0, before P530E1
};
inline std::optional<Context> prepare(unsigned graphSpan,unsigned graphExponent,
                                      unsigned voiceExponentLimit) noexcept {
    if(graphExponent<6 || graphExponent>9 || graphSpan!=(1u<<graphExponent) ||
       voiceExponentLimit<2 || voiceExponentLimit>9)return std::nullopt;
    const auto exponent=std::min(graphExponent,voiceExponentLimit);
    if(exponent>9)return std::nullopt;
    const auto frames=1u<<exponent;
    // Parallel stores use PRE-subtraction B/A, respectively. In particular
    // gainShift is exponent, not exponent-1, and envelopeShift is exponent-2.
    return Context{exponent,frames,frames-1,exponent-2,frames/2,
                   (graphSpan>>exponent)-1,graphSpan-1};
}
// P530F5 reads genuine global Y28/Y29, not adaptive Y2A/Y2B. It writes
// only the five shared control words; it neither clears the source offset
// nor reconstructs a voice partition count. Global Single service is 64/6.
struct GlobalContext {
    unsigned gainShift=6,frames=64,modulo=63,envelopeShift=4,halfFrames=32;
};
inline GlobalContext global64() noexcept {return {};}

// Literal Y48571 state only. P530E1 clears it; P530E7 advances it by
// Y4856C. This is not an event clock, note allocator, R6 modulo emulator,
// graph scheduler or ownership/retirement policy. The caller must perform
// the actual graph dispatch and retain the original source-vector storage.
struct Partition { unsigned sourceOffset=0; };
inline unsigned begin(Partition& state,const Context& context) noexcept {
    state.sourceOffset=0;return context.modulo;
}
inline bool advance(Partition& state,const Context& context) noexcept {
    if(!context.frames || context.frames>512 ||
       state.sourceOffset>context.sourceModulo ||
       state.sourceOffset%context.frames ||
       context.frames>context.sourceModulo-state.sourceOffset)return false;
    state.sourceOffset+=context.frames;return true;
}
inline std::optional<unsigned> ringOffset(unsigned originalX54139,
        const Partition& partition) noexcept {
    // P10D2 performs one subtraction, so values requiring another wrap
    // are unavailable rather than silently normalized with an arbitrary %.
    if(originalX54139>=1536 || partition.sourceOffset>=1536)return std::nullopt;
    auto sum=originalX54139+partition.sourceOffset;
    if(sum>=1536)sum-=1536;
    return sum;
}
} // namespace virion::ti2::voice_vector

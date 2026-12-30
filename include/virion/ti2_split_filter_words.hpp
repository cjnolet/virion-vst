#pragma once
#include "ti2_voice_gain.hpp"
#include <dsp_lab/runtime_fixed_filters.hpp>
#include <utility>

namespace virion::ti2::voice_gain {
// P50201 consumes X source and writes ONLY X source. Its four histories are
// Y:(R0)..Y:(R0+3), not the Y source vector. The original coefficient generator
// supplies XB30..B34 in {b0,b1,b2,+feedback1,+feedback2} order, Q22.
using SplitSourceCoefficients=shared::FixedSecondOrder24Q22Coefficients;
struct SplitSourceState { std::array<std::int32_t,4> y{}; };
inline bool processSplitSource(std::int32_t* source,unsigned frames,
        const SplitSourceCoefficients& c,SplitSourceState& state) noexcept {
    if(!source||frames<1||frames>512)return false;
    for(auto v:{c.b0,c.b1,c.b2,c.f1,c.f2})if(!word(v))return false;
    for(auto v:state.y)if(!word(v))return false;
    for(unsigned i=0;i<frames;++i)if(!word(source[i]))return false;
    shared::FixedSecondOrder24Q22State history{state.y[0],state.y[1],state.y[2],state.y[3]};
    for(unsigned i=0;i<frames;++i)source[i]=shared::fixedSecondOrder24Q22(source[i],c,history);
    // The two original modulo-2 Y pointers rotate after each word. Preserve raw
    // physical memory order even for an odd count, rather than inventing reset.
    state.y=frames&1?std::array<std::int32_t,4>{{history.input2,history.input1,history.output2,history.output1}}:
                     std::array<std::int32_t,4>{{history.input1,history.input2,history.output1,history.output2}};
    return true;
}
// P50184 and the identical vector loop at P50179 exchange X/Y source words.
// A DSP long-memory move loads X1 from X and X0 from Y, then stores them crossed.
// This explicit preceding routing operation is separate from P50201's X-only
// filter. Coefficient generation and other voice/saturation kernels stay upstream.
inline bool exchangeSplitVectors(std::int32_t* x,std::int32_t* y,unsigned frames) noexcept {
    if(!x||!y||x==y||!frames||frames>512)return false;
    for(unsigned i=0;i<frames;++i)if(!word(x[i])||!word(y[i]))return false;
    for(unsigned i=0;i<frames;++i)std::swap(x[i],y[i]);
    return true;
}
} // namespace virion::ti2::voice_gain

#pragma once
#include "ti2_filter.hpp"
#include <dsp_lab/runtime_fixed_filters.hpp>

namespace virion::ti2::filter_routing {
namespace fixed = dsp_lab::runtime;
using Coefficients = fixed::FixedSecondOrder24Q22Coefficients;
// Physical X history cells at the F2 callback R0. Names denote physical
// cells, not canonical history age: AFC uses reversed pairs; the other F2
// callbacks use newest first. Preserve these cells across callback changes.
using State = fixed::FixedSecondOrder24Q22State;
enum class Route { serial4, serial6, parallel4, split };
struct Profile { std::array<std::int32_t,3> x{},y{}; };
struct MixControls { std::int32_t source=0,coefficient=0; };
inline bool word(std::int32_t v) noexcept { return v>=-8388608&&v<=8388607; }
inline std::int32_t floor23(std::int64_t v) noexcept {
    return fixed::floorShiftClampI64x2<23,24>({v,0})[0];
}
inline std::int32_t floor22(std::int64_t v) noexcept {
    return fixed::floorShiftClampI64x2<22,24>({v,0})[0];
}
// P9C3..9CD: caller supplies the ORIGINAL X/Y three-row descriptor profile.
// source is Y46ACE; coefficient feeds the F2 coefficient generator at9D3.
inline MixControls mixControls(const Profile& p,std::int32_t balance) noexcept {
    const unsigned slope=balance<0?1:2;
    return {floor23(std::int64_t(p.x[0])*8388608+std::int64_t(balance)*p.x[slope]),
            floor23(std::int64_t(p.y[0])*8388608+std::int64_t(balance)*p.y[slope])};
}
inline bool valid(const Coefficients& c,const State& s) noexcept {
    return word(c.b0)&&word(c.b1)&&word(c.b2)&&word(c.f1)&&word(c.f2)&&
        word(s.input1)&&word(s.input2)&&word(s.output1)&&word(s.output2);
}
// Raw Balance uses the original endpoint expansion/interpolation, never a
// normalized float weight. Preconditions: raw in[0,0x7f0000], private valid tables.
inline MixControls rawMixControls(const FilterTables& t,const Profile& p,std::int32_t raw) noexcept {
    return mixControls(p,filterBalanceCoordinate(t,raw));
}
// Original second-order accumulator after MACR, before its word-limited moves.
// Wider result is required by501AA and5021D; their post-MACR operations happen
// before final source-word saturation. DSP Lab owns widening/rounding transfers.
template<unsigned Shift=22>
inline std::int32_t recurrence(std::int32_t input,const Coefficients& c,State& s) noexcept {
    const auto sums=fixed::dot5I32x2<fixed::IntegerDotBackend::portable>(
        {c.b0,c.b1,c.b2,c.f1,c.f2},{{{input,0},{s.input1,0},{s.input2,0},{s.output1,0},{s.output2,0}}});
    const auto rounded=fixed::roundShiftEvenClampI64x2<Shift,32,
        fixed::IntegerTransferBackend::portable>(sums)[0];
    s.input2=s.input1;s.input1=input;s.output2=s.output1;
    s.output1=floor22(std::int64_t(rounded)*4194304);
    return rounded;
}
// Physical Y history cells at the first callback R0. Serial6 shares the
// first section output pair with the second section input pair (six cells).
struct FirstState { std::array<std::int32_t,6> y{}; };
inline bool processFirst(Route route,const Coefficients& c,std::int32_t firstStageGain,
        FirstState& state,std::int32_t* x,std::int32_t* y,unsigned frames) noexcept {
    if(unsigned(route)>unsigned(Route::split)||!x||!y||x==y||frames<4||frames>512||(frames&1)||!word(firstStageGain)||!valid(c,{}))return false;
    for(auto v:state.y)if(!word(v))return false;
    for(unsigned i=0;i<frames;++i)if(!word(x[i])||!word(y[i]))return false;
    if(route==Route::serial6) {
        const Coefficients first{floor23(std::int64_t(c.b0)*firstStageGain),
            floor23(std::int64_t(c.b1)*firstStageGain),floor23(std::int64_t(c.b2)*firstStageGain),c.f1,c.f2};
        State a{state.y[0],state.y[1],state.y[2],state.y[3]};
        State b{state.y[2],state.y[3],state.y[4],state.y[5]};
        for(unsigned i=0;i<frames;++i)x[i]=fixed::fixedSecondOrder24Q22(
            fixed::fixedSecondOrder24Q22(y[i],first,a),c,b);
        state.y={a.input1,a.input2,a.output1,a.output2,b.output1,b.output2};
    } else {
        const bool split=route==Route::split;
        State a=split?State{state.y[0],state.y[1],state.y[2],state.y[3]}:
            State{state.y[1],state.y[0],state.y[3],state.y[2]};
        for(unsigned i=0;i<frames;++i)x[i]=fixed::fixedSecondOrder24Q22(split?x[i]:y[i],c,a);
        if(split){state.y[0]=a.input1;state.y[1]=a.input2;state.y[2]=a.output1;state.y[3]=a.output2;}
        else {state.y[0]=a.input2;state.y[1]=a.input1;state.y[2]=a.output2;state.y[3]=a.output1;}
    }
    return true;
}
// F2 source callbacks ONLY, on already-original Filter1 X and ingress Y words.
// c is the actual callback's generated B30..B34 coefficient vector; callers
// must not substitute generic coefficients or normalized/fitted output gains.
// Only even original vectors4..512 are admitted. No mutation on invalid input.
// X becomes the callback final source; Split also replaces Y. Arrays must
// not overlap. Original coefficient/descriptor/saturation control cadence is
// upstream; this API does not admit an unqualified whole voice graph.
// No allocations or float path.
inline bool processSecond(Route route,std::int32_t source,const Coefficients& c,
        State& state,std::int32_t* x,std::int32_t* y,unsigned frames) noexcept {
    if(unsigned(route)>unsigned(Route::split)||!x||!y||x==y||frames<4||frames>512||(frames&1)||!word(source)||!valid(c,state))return false;
    for(unsigned i=0;i<frames;++i)if(!word(x[i])||!word(y[i]))return false;
    if(route==Route::serial4||route==Route::serial6) {
        // AF1 ->5019B skips the recurrence and leaves F2 history unchanged.
        if(source>=0x7ff000) {
            const auto gain=floor23(std::int64_t(source)*0x5a7efa);
            for(unsigned i=0;i<frames;++i)x[i]=floor23(std::int64_t(x[i])*gain);
        } else if(source>0) {
            //501AA: round/store filter state before adding the original X tap.
            const auto gain=floor23(std::int64_t(source)*0x5a7efa)/2;
            for(unsigned i=0;i<frames;++i) {
                const auto dry=x[i];const auto filtered=recurrence(dry,c,state);
                x[i]=floor22(std::int64_t(filtered)*4194304+std::int64_t(gain)*dry);
            }
        } else if(source<0) {
            //501D6: mix X/Y before the recurrence. The parallel move at501F7
            // stores the filter result while the ALU starts the next input mix.
            const auto half=fixed::floorShiftClampI64x2<1,24>({source,0})[0];
            const auto through=half+4194304;
            const auto cross=floor23(std::abs(std::int64_t(half)*8388607));
            for(unsigned i=0;i<frames;++i) {
                const auto first=x[i];
                const auto input=floor22(std::int64_t(first)*through+std::int64_t(y[i])*cross);
                x[i]=fixed::fixedSecondOrder24Q22(input,c,state);
            }
        } else {
            // AFC optimized pair loop uses reversed physical history pairs.
            std::swap(state.input1,state.input2);std::swap(state.output1,state.output2);
            for(unsigned i=0;i<frames;++i)x[i]=fixed::fixedSecondOrder24Q22(x[i],c,state);
            std::swap(state.input1,state.input2);std::swap(state.output1,state.output2);
        }
    } else if(route==Route::parallel4) {
        // B2B: Y is filtered, X tap is added AFTER MACR in SR11 scaling.
        for(unsigned i=0;i<frames;++i) {
            const auto first=x[i];const auto filtered=recurrence(y[i],c,state);
            x[i]=floor22(std::int64_t(filtered)*4194304+std::int64_t(source)*first);
        }
    } else {
        //5021D uses ordinary SR0: Q23 MACR then double BEFORE state/X
        // transfers. Y receives Q23(oldX*source); SR11 would be incorrect.
        for(unsigned i=0;i<frames;++i) {
            const auto first=x[i];const auto filtered=recurrence<23>(y[i],c,state);
            state.output1=floor22(std::int64_t(filtered)*8388608);
            x[i]=state.output1;y[i]=floor23(std::int64_t(first)*source);
        }
    }
    return true;
}
} // namespace virion::ti2::filter_routing

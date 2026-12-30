#pragma once
#include "ti2_filterbank_xfade_controls.hpp"
#include "virion/ti2_biquad_denominator.hpp"

namespace virion::ti2_filterbank {
// Complete native control→coefficient→word-audio composition for selectors5–8.
// Tables remain caller-owned and immutable for this processor's lifetime.
// An explicit construct initializes audio histories. Same-selector control
// updates preserve histories; caller schedules them at original vector joins.
// No implicit reset, float/sample-rate bridge, Mix blend, host smoothing,
// fallback model, allocation or table/resource I/O occurs on the audio thread.
// Original graph admission, live port aliasing and selector/bypass/reset timing
// must be supplied by the integration; construction is not evidence of them.
class XFadeProcessor final {
public:
    bool construct(const StoredControls& controls,std::int32_t rateWord,
                   const XFadeControlTables& controlsTable,
                   const BiquadDenominatorTables& denominatorTable)noexcept {
        const auto row=generate(controls,rateWord,controlsTable,denominatorTable);
        if(!row||!graph_.construct(unsigned(controls.type/65536),*row))return false;
        controlsTable_=&controlsTable;denominatorTable_=&denominatorTable;
        rateWord_=rateWord;return true;
    }
    bool controls(const StoredControls& next)noexcept {
        if(!controlsTable_||next.type!=std::int32_t(graph_.selector()*65536))return false;
        const auto row=generate(next,rateWord_,*controlsTable_,*denominatorTable_);
        return row&&graph_.coefficients(*row);
    }
    std::optional<XFadeStereo> step(XFadeStereo input)noexcept{return graph_.step(input);}
    const XFadeGraph& graph()const noexcept{return graph_;}
    static std::optional<XFadeCoefficients> generate(
        const StoredControls& controls,std::int32_t rateWord,
        const XFadeControlTables& controlsTable,
        const BiquadDenominatorTables& denominatorTable,CoefficientWrites* actualWrites=nullptr)noexcept {
        if(rateWord!=denominatorTable.rateWords[0]&&rateWord!=denominatorTable.rateWords[1])return std::nullopt;
        const auto words=xfadeControls(controls,controlsTable);if(!words)return std::nullopt;
        const auto poles=denominator(words->frequency,words->slope,
                                     words->denominatorShape,rateWord,denominatorTable);
        if(!poles)return std::nullopt;
        const auto row=xfadeNumerator(words->weights,poles->f1,poles->f2);if(!row)return std::nullopt;
        if(actualWrites)*actualWrites={words->denominatorShape,*row};return row;
    }
private:
    const XFadeControlTables* controlsTable_=nullptr;
    const BiquadDenominatorTables* denominatorTable_=nullptr;
    std::int32_t rateWord_=0;
    XFadeGraph graph_;
};
} // namespace virion::ti2_filterbank

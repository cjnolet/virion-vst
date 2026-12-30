#pragma once
#include "ti2_primary_word_ingress.hpp"
#include "ti2_oscillator_source_init.hpp"

namespace virion::ti2::primary_word {
// These eighteen source cells are not owned by quality_owner::Physical or
// oscillator_init::Physical. Supply their actual startup/rebuild snapshot;
// there is no invented phase/filter seed and no duplicate authoritative cell.
struct Additional {
    std::array<Word,18> cells;
    Additional()=delete;
    explicit Additional(std::array<Word,18> actual)noexcept:cells(actual){}
    bool valid()const noexcept {for(auto v:cells)if(!word(v))return false;return true;}
};
inline constexpr std::array<unsigned,18> additionalOffsets{{
    0x17,0x1a,0x1b,0x1b,0x1c,0x1c,0x1d,0x1f,0x1f,
    0x20,0x21,0x21,0x22,0x22,0x24,0x24,0x25,0x25}};
inline constexpr std::array<bool,18> additionalY{{
    true,true,false,true,false,true,true,false,true,
    false,false,true,false,true,false,true,false,true}};
inline std::optional<Additional> additionalFromRows(const std::array<Word,50>& x,
                                                   const std::array<Word,50>& y)noexcept {
    std::array<Word,18> values{};
    for(unsigned i=0;i<18;++i){values[i]=additionalY[i]?y[additionalOffsets[i]]:x[additionalOffsets[i]];
        if(!word(values[i]))return {};}
    return Additional{values};
}
// Adapter for the same canonical state used by actual quality changes and
// fresh oscillator initialization. The local arrays are transactional views,
// never independently advancing physical/expanded owners. Expanded words are
// not involved in this primary path and are not treated as part target cells.
inline Status processSource(const Resources& resources,oscillator_init::Voice voice,
        Additional& additional,Cache& cache,Globals& globals,
        const quality_owner::Resources& qualityResources,quality_owner::State& quality,
        Visit visit,std::array<Word,512>& output,Result& result,
        const NoiseInput* noise=nullptr)noexcept {
    if(!voice.valid()||!additional.valid()||!quality.valid()||!qualityResources.valid())return Status::invalidInput;
    visit.qualityCode=quality_owner::oscillatorCode(qualityResources,quality);
    if(!visit.qualityCode)return Status::unsupportedQuality;
    for(unsigned i=0;i<5;++i)if(globals.y46A45[0x46a5a - 0x46a45+i]!=quality.y46A5A[i])return Status::invalidInput;
    auto q=*voice.shared;auto p=*voice.physical;
    std::array<Word,50> x{},y{};
    x[0x15]=q.x15;y[0x15]=q.y15;x[0x16]=q.x16;y[0x16]=q.y16;
    x[0x17]=p.x17;x[0x18]=q.x18;y[0x18]=p.y18;x[0x19]=p.x19;y[0x19]=p.y19;
    x[0x1a]=p.x1A;x[0x1d]=p.x1D;x[0x1e]=p.x1E;y[0x1e]=p.y1E;
    y[0x20]=p.y20;x[0x23]=q.x23;y[0x23]=p.y23;
    for(unsigned i=0;i<18;++i)(additionalY[i]?y[additionalOffsets[i]]:x[additionalOffsets[i]])=additional.cells[i];
    const auto status=process(resources,Physical::row(x,y),cache,globals,visit,output,result,noise);
    if(status!=Status::applied)return status;
    q.x15=x[0x15];q.y15=y[0x15];q.x16=x[0x16];q.y16=y[0x16];
    p.x17=x[0x17];q.x18=x[0x18];p.y18=y[0x18];p.x19=x[0x19];p.y19=y[0x19];
    p.x1A=x[0x1a];p.x1D=x[0x1d];p.x1E=x[0x1e];p.y1E=y[0x1e];
    p.y20=y[0x20];q.x23=x[0x23];p.y23=y[0x23];
    for(unsigned i=0;i<18;++i)additional.cells[i]=additionalY[i]?y[additionalOffsets[i]]:x[additionalOffsets[i]];
    for(unsigned i=0;i<5;++i)quality.y46A5A[i]=globals.y46A45[0x46a5a - 0x46a45+i];
    *voice.shared=q;*voice.physical=p;return Status::applied;
}
} // namespace virion::ti2::primary_word

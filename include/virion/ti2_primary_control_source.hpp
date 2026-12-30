#pragma once
#include "ti2_primary_control_frontend.hpp"
#include "ti2_primary_word_source.hpp"

namespace virion::ti2::primary_control {
// Five original cells outside042/044's physical owner ranges. Require actual
// startup/rebuild words. None is an independent native note, phase or clock.
struct Additional {
    Word x2A,y2A,x2E,x2F,y30;
    Additional()=delete;
    Additional(Word drift,Word driftStep,Word note,Word excitation,Word pair)noexcept:
        x2A(drift),y2A(driftStep),x2E(note),x2F(excitation),y30(pair){}
    bool valid()const noexcept {for(auto v:{x2A,y2A,x2E,x2F,y30})if(!primary_word::word(v))return false;return true;}
};
enum class SourceStatus {applied,invalidInput,unsupportedQuality,frontendUnavailable,vectorUnavailable};
struct SourceResult {
    Status frontend=Status::invalidInput;
    primary_word::Status vector=primary_word::Status::invalidInput;
    Result controls;
    primary_word::Result source;
};
// Canonical prefix AND source-vector composition. Same quality041,
// initialization042 and physical additional044 cells advance once, as a single
// transaction. No externally preparedB1A..B27 cache is required for note/live
// control changes. The source address and original service phase remain the
// caller's graph responsibility; this is not an automatic MIDI renderer.
inline SourceStatus process(const primary_word::Resources& resources,
        const part_control::PartSnapshot& part,const source_owner::Sources& sources,
        oscillator_init::Voice voice,primary_word::Additional& sourceAdditional,
        Additional& controlAdditional,primary_word::Cache& cache,
        primary_word::Globals& globals,Scratch& scratch,
        const quality_owner::Resources& qualityResources,quality_owner::State& quality,
        const Inputs& input,std::array<Word,512>& output,SourceResult& result,
        NoisePreparation* noise=nullptr)noexcept {
    if(!voice.valid()||!sourceAdditional.valid()||!controlAdditional.valid()||!quality.valid()||!qualityResources.valid())return SourceStatus::invalidInput;
    const auto code=quality_owner::oscillatorCode(qualityResources,quality);
    if(!code)return SourceStatus::unsupportedQuality;
    if(input.qualityX4816D!=quality.x4816D||input.unitY16!=quality.unitY16)return SourceStatus::invalidInput;
    for(unsigned i=0;i<5;++i)if(globals.y46A45[0x46a5a - 0x46a45+i]!=quality.y46A5A[i])return SourceStatus::invalidInput;
    const bool prepareNoise=part.readX(9)==0x6bc;
    if(prepareNoise&&(!noise||!noise->valid(part)||noise->expanded!=voice.expanded))return SourceStatus::frontendUnavailable;
    std::optional<shared_noise::Owner> noiseNext;
    std::optional<part_control::Expanded> noiseExpanded;
    noise_color::Scratch noiseScratch;NoisePreparation stagedNoise;
    if(prepareNoise) {
        noiseNext=*noise->shared;noiseExpanded=*noise->expanded;noiseScratch=*noise->scratch;
        stagedNoise={&*noiseNext,noise->resources,&*noiseExpanded,&noiseScratch};
    }
    auto q=*voice.shared;auto p=*voice.physical;auto g=globals;auto c=cache;auto s=scratch;
    auto extra=sourceAdditional;auto control=controlAdditional;
    part_control::PhysicalWorkingCopy rows;auto& x=rows.x;auto& y=rows.y;
    x[0x15]=q.x15;y[0x15]=q.y15;x[0x16]=q.x16;y[0x16]=q.y16;
    x[0x17]=p.x17;x[0x18]=q.x18;y[0x18]=p.y18;x[0x19]=p.x19;y[0x19]=p.y19;
    x[0x1a]=p.x1A;x[0x1d]=p.x1D;x[0x1e]=p.x1E;y[0x1e]=p.y1E;y[0x20]=p.y20;x[0x23]=q.x23;y[0x23]=p.y23;
    for(unsigned i=0;i<18;++i)(primary_word::additionalY[i]?y[primary_word::additionalOffsets[i]]:x[primary_word::additionalOffsets[i]])=extra.cells[i];
    x[0x26]=q.x26;y[0x26]=p.y26;x[0x27]=p.x27;y[0x27]=p.y27;x[0x28]=p.x28;y[0x28]=p.y28;x[0x29]=p.x29;y[0x29]=p.y29;
    y[0x2c]=p.y2C;x[0x2a]=control.x2A;y[0x2a]=control.y2A;x[0x2e]=control.x2E;x[0x2f]=control.x2F;y[0x30]=control.y30;
    SourceResult r;r.frontend=prepare(part,sources,rows,c,g,s,input,r.controls,prepareNoise?&stagedNoise:nullptr,*code);
    if(r.frontend!=Status::applied)return SourceStatus::frontendUnavailable;
    std::array<Word,512> vector{};
    primary_word::NoiseInput noiseWords{prepareNoise?&noiseNext->cells():nullptr};
    r.vector=primary_word::process(resources,primary_word::Physical::row(x,y),c,g,r.controls.visit,vector,r.source,prepareNoise?&noiseWords:nullptr);
    if(r.vector!=primary_word::Status::applied)return SourceStatus::vectorUnavailable;
    q.x15=x[0x15];q.y15=y[0x15];q.x16=x[0x16];q.y16=y[0x16];p.x17=x[0x17];q.x18=x[0x18];p.y18=y[0x18];p.x19=x[0x19];p.y19=y[0x19];
    p.x1A=x[0x1a];p.x1D=x[0x1d];p.x1E=x[0x1e];p.y1E=y[0x1e];p.y20=y[0x20];q.x23=x[0x23];p.y23=y[0x23];
    for(unsigned i=0;i<18;++i)extra.cells[i]=primary_word::additionalY[i]?y[primary_word::additionalOffsets[i]]:x[primary_word::additionalOffsets[i]];
    q.x26=x[0x26];p.y26=y[0x26];p.x27=x[0x27];p.y27=y[0x27];p.x28=x[0x28];p.y28=y[0x28];p.x29=x[0x29];p.y29=y[0x29];
    control.x2A=x[0x2a];control.y2A=y[0x2a];
    for(unsigned i=0;i<5;++i)quality.y46A5A[i]=g.y46A45[0x46a5a - 0x46a45+i];
    quality.code=qualityResources.instructions[*r.controls.visit.qualityCode==quality_owner::OscillatorCode::alternate?1:0];
    if(prepareNoise){*noise->shared=*noiseNext;*noise->expanded=*noiseExpanded;*noise->scratch=noiseScratch;}
    *voice.shared=q;*voice.physical=p;sourceAdditional=extra;controlAdditional=control;cache=c;globals=g;scratch=s;
    for(unsigned i=0;i<input.frames55FD9;++i)output[i]=vector[i];result=r;return SourceStatus::applied;
}
} // namespace virion::ti2::primary_control

#pragma once
#include "ti2_primary_control_frontend.hpp"
#include "ti2_canonical_quality.hpp"
#include "ti2_canonical_source_voice_init.hpp"

namespace virion::ti2::canonical_primary_frontend {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;
namespace pc=primary_control;namespace pw=primary_word;
enum class Status {applied,missingWord,invalidAddress,capacity,invalidInput,frontendUnavailable,unprepared,controlUnavailable,vectorUnavailable};
// The P72F data boundary supplies primary controls and the descriptors read
// by compiled source nodes. P430 produces the ordinary part of a mixed pair.
// A fully compiled pair returns before P430. The caller owns compiled graph
// scheduling and any source code epochs outside the recovered quality switch.
template<class Read>Status process(quality_owner::OscillatorCode code,const Read& read,Journal& writes,pc::Result& result)noexcept {
 auto pending=writes;canonical_source_init::detail::IO<Read> io{read,pending};
 const auto issue=[&](){using S=canonical_source_init::Status;return io.status==S::missingWord?Status::missingWord:io.status==S::capacity?Status::capacity:io.status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;};
 const auto part=program_context::bits(io.get(Space::x,0)),partY=program_context::bits(io.get(Space::y,0)),physical=program_context::bits(io.get(Space::x,2));
 if(io.status!=canonical_source_init::Status::applied)return issue();
 if(part<0x40||part>0xbffff-0x130||partY!=program_context::partY(part)||partY>0xbffff-0x130||physical<0x50||physical>0x1ffff-50)return Status::invalidAddress;
 part_control::PartSnapshot controls;controls.originalR1=part;
 for(unsigned i=0;i<controls.count;++i){controls.x[i]=io.get(Space::x,part-0x40+i);controls.y[i]=io.get(Space::y,partY-0x40+i);}
 part_control::PhysicalWorkingCopy state;
 for(unsigned i=0;i<50;++i){state.x[i]=io.get(Space::x,physical+i);state.y[i]=io.get(Space::y,physical+i);}
 source_owner::Sources sources;for(unsigned i=0;i<7;++i)sources.words[i]=io.get(Space::y,7+i);
 pw::Cache cache;for(unsigned i=0;i<12;++i){cache.x[i]=io.get(Space::x,0xb1c+i);cache.y[i]=io.get(Space::y,0xb1c+i);}
 pw::Globals globals;for(unsigned i=0;i<28;++i)globals.y46A45[i]=io.get(Space::y,0x46a45+i);
 globals.priorYB1B=io.get(Space::y,0xb1b);globals.sourceSelectorE=io.get(Space::y,0xe);
 globals.xB1A=io.get(Space::x,0xb1a);globals.xB1B=io.get(Space::x,0xb1b);globals.yB1A=io.get(Space::y,0xb1a);
 pc::Scratch scratch;scratch.xB1A=globals.xB1A;scratch.xB1B=globals.xB1B;scratch.yB1A=globals.yB1A;scratch.yB1B=globals.priorYB1B;
 scratch.y34=io.get(Space::y,0x34);scratch.y46A6E=io.get(Space::y,0x46a6e);scratch.y46A70=io.get(Space::y,0x46a70);
 for(unsigned i=0;i<20;++i)scratch.x566B2[i]=io.get(Space::x,0x566b2+i);
 pc::Inputs input;input.randomX4C000=io.get(Space::x,0x4c000);input.tuningX485A3=io.get(Space::x,0x485a3);input.modX4815B=io.get(Space::x,0x4815b);input.modX4815F=io.get(Space::x,0x4815f);input.pitchY46A75=io.get(Space::y,0x46a75);
 input.qualityX4816D=io.get(Space::x,0x4816d);input.rateX484B7=io.get(Space::x,0x484b7);input.rateX1E70=io.get(Space::x,0x1e70);input.controllerX1F81=io.get(Space::x,0x1f81);input.unitY16=io.get(Space::y,0x16);
 input.exponent55FDA=program_context::bits(io.get(Space::y,0x55fda));input.frames55FD9=program_context::bits(io.get(Space::y,0x55fd9));
 if(io.status!=canonical_source_init::Status::applied)return issue();
 const bool noise=controls.readX(9)==0x6bc;
 shared_noise::Owner shared;shared_noise::Buffer cells{};part_control::Expanded expanded;noise_color::Resources resources;noise_color::Scratch noiseScratch;pc::NoisePreparation preparation;unsigned expandedAt=0;
 if(noise){
  expandedAt=program_context::bits(io.get(Space::y,2));if(io.status!=canonical_source_init::Status::applied)return issue();if(expandedAt<0x20000||expandedAt>0xbffff-expanded.wordCount)return Status::invalidAddress;
  for(unsigned i=0;i<512;++i)cells[i]=io.get(Space::x,0x4c000+i);
  const auto output=io.get(Space::y,0x46ac3);for(unsigned i=0;i<expanded.wordCount;++i)expanded.at(i)=io.get(Space::x,expandedAt+i);
  for(unsigned i=0;i<resources.shape.size();++i)resources.shape[i]=io.get(Space::y,0x46ac4+i);
  for(unsigned i=0;i<resources.curve.size();++i)resources.curve[i]=io.get(Space::y,0x46cc1+i);
  for(unsigned i=0;i<resources.volume.sustain.size();++i)resources.volume.sustain[i]=io.get(Space::y,0x46d05+i);
  noiseScratch.partTargetR4=partY;noiseScratch.interpolationY4847A=io.get(Space::y,0x4847a);noiseScratch.halfFrames4856E=io.get(Space::y,0x4856e);
  if(io.status!=canonical_source_init::Status::applied)return issue();
  if(!shared.initialize(cells,output))return Status::invalidInput;preparation={&shared,&resources,&expanded,&noiseScratch};
 }
 if(io.status!=canonical_source_init::Status::applied)return issue();
 const auto previousOuter=globals.y46A45[0x46a5d - 0x46a45];
 pc::Result next;const auto applied=pc::prepare(controls,sources,state,cache,globals,scratch,input,next,noise?&preparation:nullptr,code,pc::SourceFamily::includeCompiled);
 if(applied!=pc::Status::applied)return Status::frontendUnavailable;
 // P88B reissues the alternate-quality instruction stores whenever the
 // received quality is active and the retained outer count differs from 64.
 // The source loop can change that count while retaining the alternate code.
 const bool compiledSplit=next.splitRouting&&next.ordinarySources<2;
 const bool alternate=next.visit.qualityCode==quality_owner::OscillatorCode::alternate;
 if(compiledSplit||(alternate&&input.qualityX4816D&&previousOuter!=64)){
  const auto& templates=canonical_quality::oscillatorCodeTemplates[unsigned(alternate)];
  for(unsigned i=0;i<templates.size();++i){
   const auto value=io.read(Space::x,templates[i]);
   if(!value)return issue();
   if(!pending.stage((2u<<24)|canonical_quality::oscillatorCodeCells[i],*value))return Status::capacity;
  }
 }
 for(unsigned i=0;i<50;++i)if(!io.put(Space::x,physical+i,state.x[i])||!io.put(Space::y,physical+i,state.y[i]))return issue();
 for(unsigned i=0;i<12;++i)if(!io.put(Space::x,0xb1c+i,cache.x[i])||!io.put(Space::y,0xb1c+i,cache.y[i]))return issue();
 for(unsigned i=0;i<28;++i)if(!io.put(Space::y,0x46a45+i,globals.y46A45[i]))return issue();
 for(unsigned i=0;i<20;++i)if(!io.put(Space::x,0x566b2+i,scratch.x566B2[i]))return issue();
 if(!io.put(Space::x,0xb1a,scratch.xB1A)||!io.put(Space::x,0xb1b,scratch.xB1B)||!io.put(Space::y,0xb1a,scratch.yB1A)||!io.put(Space::y,0xb1b,scratch.yB1B)||!io.put(Space::y,0x34,scratch.y34)||!io.put(Space::y,0x46a6e,scratch.y46A6E)||!io.put(Space::y,0x46a70,scratch.y46A70)||!io.put(Space::y,0xe,globals.sourceSelectorE))return issue();
 if(noise){
  // P4FE33 publishes the full/pair counts and saves the caller's half-frame
  // geometry in X:E, even though generation later restores Y4856E. These
  // shared scratch stores remain observable by subsequent native stages.
  if(!io.put(Space::x,0xf,Word(input.frames55FD9))||!io.put(Space::y,0xf,Word(input.frames55FD9/2))||!io.put(Space::x,0xe,noiseScratch.halfFrames4856E))return issue();
  for(unsigned i=0;i<512;++i)if(shared.cells()[i]!=cells[i]&&!io.put(Space::x,0x4c000+i,shared.cells()[i]))return issue();
  for(unsigned i=0;i<expanded.wordCount;++i)if(!io.put(Space::x,expandedAt+i,expanded.at(i)))return issue();
  if(!io.put(Space::y,0x4847a,noiseScratch.interpolationY4847A)||!io.put(Space::y,0x4856e,noiseScratch.halfFrames4856E))return issue();
 }
 writes=pending;result=next;return Status::applied;
}

// P566C6 retains the descriptor's filter routing while P60A/P70C select
// ordinary operand and store instructions for the advanced source pair.
// These low program-memory templates belong to the executing code owner.
template<class ReadCode>Status stageCompiledSplitBody(const ReadCode& readCode,Journal& writes)noexcept {
 constexpr std::array<std::array<unsigned,2>,3> stores{{
  {{0x471,0x62a}},{{0x4a0,0x62c}},{{0x4a1,0x712}}
 }};
 auto pending=writes;
 for(const auto& item:stores){
  const auto previous=writes.latest((2u<<24)|item[1]);
  const auto word=previous?previous:readCode(item[1]);
  if(!word)return Status::missingWord;
  if(!wave_cache::word(*word))return Status::invalidInput;
  if(!pending.stage((2u<<24)|item[0],*word))return Status::capacity;
 }
 writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_primary_frontend

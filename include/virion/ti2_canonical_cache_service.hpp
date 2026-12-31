#pragma once
#include "ti2_canonical_cache_workspace.hpp"
#include "ti2_canonical_cache_resources.hpp"
#include "ti2_wave_cache_service.hpp"

namespace virion::ti2::canonical_cache_service {
namespace wc=wave_cache;
namespace cpu=canonical_cache_workspace;
using Registers=canonical_registers::State;
using Status=wc::Status;
enum class Phase {ageBegin,ageRow,entryBudget,selectPending,savePending,decode,metadata,saveResume,frameBudget,frame,
 restorePause,restoreFinish,restoreFailure,releaseSpectrum,releaseFailedSpectrum,clearActive,done};
enum class Completion {more,idle,budget,allocationFailure};
struct Cursor {Registers registers;unsigned arithmeticMode=0;Phase phase=Phase::ageBegin;Completion completion=Completion::more;};
using Commands=dsp_lab::runtime::FixedWriteJournal<wc::Word,unsigned,4>;
struct Result {Cursor cursor;wc::Plan plan;Commands commands;std::optional<wc::fft::FrameResult> frame;};
// Spectrum payload uses the maintained wave-cache producer journal. Its
// existing whole-spectrum bound is distinct from the supervisor control
// journal and from the separately published workspace/metadata stages.
struct Scratch {program_context::Journal cpu;wc::Writes spectrum;wc::Plan plan;Commands commands;wc::fft::Scratch transform;wc::fft::Plan transformed;};
inline wc::fft::Registers frameRegisters(const Registers& r)noexcept {
 return {r.a,r.b,r.x0,r.x1,r.y0,r.y1,r.r,r.n,r.m};
}
inline Registers canonicalRegisters(const wc::fft::Registers& r)noexcept {
 return {r.r,r.m,r.n,r.x0,r.x1,r.y0,r.y1,r.a,r.b};
}
inline bool valid(const Cursor& cursor)noexcept {
 if(unsigned(cursor.phase)>unsigned(Phase::done)||unsigned(cursor.completion)>unsigned(Completion::allocationFailure))return false;
 return wc::service::begin(frameRegisters(cursor.registers),cursor.arithmeticMode).has_value();
}
inline std::optional<Cursor> begin(const Registers& actual,unsigned actualArithmeticMode)noexcept {
 Cursor cursor;cursor.registers=actual;cursor.arithmeticMode=actualArithmeticMode;
 return valid(cursor)?std::optional<Cursor>{cursor}:std::nullopt;
}
inline Status convert(cpu::Status status)noexcept {
 return status==cpu::Status::applied?Status::applied:status==cpu::Status::missingWord?Status::missingWord:status==cpu::Status::capacity?Status::capacity:Status::invalidInput;
}
// One published native CPU/resource prefix. The executing owner supplies R7
// observed at this boundary, coherent canonical allocator/queue RAM and the
// current resource manager. No time, completion IRQ, original owner or table
// content is synthesized. Genuine events are serialized between these visits
// through the existing wave_cache::service event adapters.
//
// plan and commands describe one complementary resource/peripheral publication.
// Scratch may change on rejection; actual, manager, RAM and output do not.
// A successful prefix is not a complete5FBAB return until phase==done.
template<class Read>
Status step(const Read& read,const resource_completion::State& manager,const Cursor& actual,
            unsigned actualR7,Scratch& scratch,Result& output)noexcept {
 if(!manager.valid()||!valid(actual)||actual.phase==Phase::done||actualR7>0xfffff)return Status::invalidInput;
 auto next=actual;next.registers.r[7]=actualR7;next.completion=Completion::more;
 scratch.cpu.clear();scratch.spectrum.clear();scratch.plan.writes.clear();scratch.plan.manager=manager;scratch.commands.clear();
 auto& r=next.registers;unsigned target=0;bool resourcePlan=false,framePlan=false,spectrumPlan=false;
 std::optional<wc::fft::FrameResult> frame;
 const auto forwarded=[&](wc::Space area,unsigned at)->std::optional<wc::Word>{
  if(const auto value=scratch.cpu.latest(wc::key(area,at)))return value;return read(area,at);
 };
 const auto restore=[&]()->Status {
  const auto restored=cpu::restorePrefix(r,read,scratch.cpu);if(restored!=cpu::Status::applied)return convert(restored);
  const auto released=canonical_cache_resources::release(r,read,manager,scratch.cpu,scratch.plan,scratch.cpu);
  if(released==Status::applied)resourcePlan=true;return released;
 };
 auto status=Status::applied;
 switch(actual.phase){
 case Phase::ageBegin:
  status=convert(cpu::age(cpu::AgeEntry::begin5FBD2,r,read,scratch.cpu,target));
  next.phase=target==0x101?Phase::entryBudget:Phase::ageRow;break;
 case Phase::ageRow:
  status=convert(cpu::age(cpu::AgeEntry::row5FBDE,r,read,scratch.cpu,target));
  if(status!=Status::applied)break;
  if(target==0x101){next.phase=Phase::entryBudget;break;}
  if(target==0x5fc01){
   status=canonical_cache_resources::release(r,read,manager,scratch.cpu,scratch.plan,scratch.cpu);
   if(status!=Status::applied)break;resourcePlan=true;
   status=convert(cpu::age(cpu::AgeEntry::resume5FC03,r,read,scratch.cpu,target));
  }
  next.phase=Phase::ageRow;break;
 case Phase::entryBudget:
  status=convert(cpu::budget(true,r,read,scratch.cpu,target));
  if(target==0x101){next.phase=Phase::done;next.completion=r.a>wc::I(0x700000)*0x1000000?Completion::budget:Completion::idle;}
  else next.phase=target==0x5fc2a?Phase::selectPending:Phase::saveResume;
  break;
 case Phase::selectPending:{
  cpu::PrepareResult prepared;status=convert(cpu::selectPending(r,read,scratch.cpu,prepared));
  if(prepared.nextEntry==0x101){next.phase=Phase::done;next.completion=Completion::idle;}
  else next.phase=Phase::savePending;
  break;}
 case Phase::savePending:
  status=convert(cpu::save(r,read,scratch.cpu));next.phase=Phase::decode;break;
 case Phase::decode:
  status=convert(cpu::decode(r,read,scratch.spectrum));spectrumPlan=true;next.phase=Phase::metadata;break;
 case Phase::metadata:{
  cpu::MetadataResult built;status=convert(cpu::metadata(r,read,scratch.cpu,built));
  next.phase=built.allocated?Phase::frameBudget:Phase::restoreFailure;break;}
 case Phase::saveResume:{
  status=convert(cpu::save(r,read,scratch.cpu));if(status!=Status::applied)break;
  const auto recipe=forwarded(wc::Space::y,0x5fba0);if(!recipe||!wc::word(*recipe))return Status::missingWord;
  r.r[3]=resource_completion::address(*recipe);next.phase=Phase::frame;break;}
 case Phase::frameBudget:
  status=convert(cpu::budget(false,r,read,scratch.cpu,target));
  next.phase=target==0x5fca2?Phase::frame:Phase::restorePause;break;
 case Phase::frame:{
  wc::fft::FrameResult produced;
  status=wc::fft::produceFrame(read,frameRegisters(r),actual.arithmeticMode,scratch.transform,scratch.transformed,produced);
  if(status!=Status::applied)break;
  r=canonicalRegisters(scratch.transformed.registers);frame=produced;framePlan=true;
  next.phase=produced.nextEntry==0x5fca1?Phase::frameBudget:Phase::restoreFinish;break;}
 case Phase::restorePause:
  status=restore();next.phase=Phase::done;next.completion=Completion::budget;break;
 case Phase::restoreFinish:
  status=restore();next.phase=Phase::releaseSpectrum;break;
 case Phase::restoreFailure:
  status=restore();next.phase=Phase::releaseFailedSpectrum;break;
 case Phase::releaseSpectrum:case Phase::releaseFailedSpectrum:{
  const auto first=read(wc::Space::y,0x5fdaf),count=read(wc::Space::y,0x5fdb0);
  if(!first||!count||!wc::word(*first)||!wc::word(*count))return Status::missingWord;
  r.y1=*first;r.y0=*count;
  status=canonical_cache_resources::release(r,read,manager,scratch.cpu,scratch.plan,scratch.cpu);
  if(status!=Status::applied)break;resourcePlan=true;
  next.phase=actual.phase==Phase::releaseSpectrum?Phase::clearActive:Phase::done;
  if(next.phase==Phase::done)next.completion=Completion::allocationFailure;break;}
 case Phase::clearActive:
  r.x0=0;if(!scratch.cpu.stage(0x5fba8,r.x0))return Status::capacity;next.phase=Phase::selectPending;break;
 case Phase::done:return Status::invalidInput;
 }
 if(status!=Status::applied)return status;
 if(!resourcePlan){
  if(framePlan){
   for(unsigned i=0;i<scratch.transformed.writes.size();++i){const auto& store=*scratch.transformed.writes.at(i);if(!scratch.plan.writes.stage(store.address,store.value))return Status::capacity;}
  }else if(spectrumPlan){
   for(unsigned i=0;i<scratch.spectrum.size();++i){const auto& store=*scratch.spectrum.at(i);if(!scratch.plan.writes.stage(store.address,store.value))return Status::capacity;}
  }else{
   for(unsigned i=0;i<scratch.cpu.size();++i){const auto& store=*scratch.cpu.at(i);if(!scratch.plan.writes.stage(store.address,store.value))return Status::capacity;}
  }
  status=canonical_resources::forwardManager(read,scratch.plan.writes,scratch.plan.manager);if(status!=Status::applied)return status;
 }else{
  for(unsigned i=0;i<scratch.cpu.size();++i){const auto& store=*scratch.cpu.at(i);if((store.address&0xffffffu)>=canonical_bus::peripheralBegin&&!scratch.commands.stage(store.address,store.value))return Status::capacity;}
 }
 scratch.plan.manager.originalR3=r.r[3];output.cursor=next;output.plan=scratch.plan;output.commands=scratch.commands;output.frame=frame;
 return Status::applied;
}
} // namespace virion::ti2::canonical_cache_service

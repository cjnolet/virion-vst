#pragma once
#include "ti2_canonical_allocation.hpp"
#include "ti2_descriptor_compiler.hpp"
#include "ti2_program_code_relocation.hpp"

namespace virion::ti2::canonical_graph_construction {
using Word=wave_cache::Word;using I=wave_cache::I;using Registers=canonical_registers::State;using Space=wave_cache::Space;
namespace compiler=descriptor_compiler;namespace bindings=source_bindings;
enum class Phase {control5513D,audio55177};
enum class Status {applied,unprepared,invalidInput,missingWord,invalidAddress,capacity,unsupportedAddressing,compilerRejected,codeRejected,missingEndpoint};
struct Result {
 Status status=Status::applied;compiler::Status compilerStatus=compiler::Status::applied;program_code::Status codeStatus=program_code::Status::applied;
 explicit operator bool()const noexcept{return status==Status::applied;}
};
// Metadata belongs to one actual retained program descriptor. Canonical RAM,
// code cache and allocator ownership stay with the executing shared DSP bank.
struct Plan {
 unsigned program=0;Word identity=0;bool prepared=false;
 std::array<compiler::Emission,3> graphs{};std::array<bool,3> emitted{};
 bool initialize(unsigned actualProgram,Word actualIdentity)noexcept {
  if(prepared||!actualProgram||actualProgram>0xbffff||!wave_cache::word(actualIdentity))return false;
  program=actualProgram;identity=actualIdentity;prepared=true;return true;
 }
};
inline Status convert(linked_shrink::Status status)noexcept {
 using S=linked_shrink::Status;return status==S::applied?Status::applied:status==S::missingWord?Status::missingWord:status==S::invalidAddress?Status::invalidAddress:status==S::capacity?Status::capacity:status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;
}
// Full actual P5513D (two control graphs) / P55177 (audio graph), including
// real53B71 allocation,54C07 emission/57D81 relocation and53B7F shrink.
// Per-graph bounded compiler scratch is appended in order to the enclosing
// caller-sized canonical journal; no store is coalesced or published early.
template<class Read,class Writable,class PWritable,class WriteJournal=wave_cache::Writes>
Result process(Phase phase,const bindings::Resources& sources,Plan& plan,Registers& registers,
               program_code::Programs& programs,const Read& original,const Writable& writable,
               const PWritable& programWritable,WriteJournal& writes)noexcept {
 if(phase!=Phase::control5513D&&phase!=Phase::audio55177)return {Status::invalidInput};
 if(!plan.prepared)return {Status::unprepared};
 compiler::Addressing addressing;addressing.actual=true;for(unsigned i=0;i<7;++i)addressing.m[i]=registers.m[i];
 if(!sources.valid()||!addressing.valid()||programs.writes.size())return {Status::invalidInput};
 auto pending=writes;auto next=plan;auto returned=registers;auto nextPrograms=programs;
 const auto current=[&](Space area,unsigned address)->std::optional<Word>{
  if(address>0xbffff)return {};if(const auto value=pending.latest(wave_cache::key(area,address)))return value;return original(area,address);
 };
 const auto owner=current(Space::x,0x54132),identity=current(Space::x,0x1f3a),unit=current(Space::y,0x16);
 if(!owner||!identity||!unit)return {Status::missingWord};
 if(!wave_cache::word(*owner)||!wave_cache::word(*identity)||!wave_cache::word(*unit)||(unsigned(*owner)&0xffffffu)!=plan.program||*identity!=plan.identity||*unit!=1)return {Status::invalidInput};
 const unsigned first=phase==Phase::control5513D?0:2,last=phase==Phase::control5513D?2:3;
 constexpr std::array<unsigned,3> templateCells{{0x1f63,0x1f66,0x1f69}},rootCells{{0x1f64,0x1f67,0x1f6a}},lengthCells{{0x1f65,0x1f68,0x1f6b}},continuations{{0xe1e,0xf60,0xe85}};
 constexpr I q=0x1000000;
 for(unsigned graph=first;graph<last;++graph){
  bindings::Journal work;linked_shrink::Machine<decltype(current),bindings::Journal> memory{current,work,returned};
  if(graph==first){returned.y0=graph==2?8:9;if(!work.stage(wave_cache::key(Space::y,0x2c),returned.y0))return {Status::capacity};}
  returned.y0=0x1000;returned.r[6]=0x1f4e;
  const auto allocated=canonical_allocation::process(canonical_allocation::Entry::linked53B71,returned,current,work);
  if(allocated!=linked_shrink::Status::applied)return {convert(allocated)};
  memory.put(rootCells[graph],returned.y1);returned.r[3]=unsigned(returned.y1)&0xffffffu;
  returned.r[4]=unsigned(memory.get(templateCells[graph]))&0xffffffu;returned.x0=Word(continuations[graph]);memory.put(0x54c22,returned.x0);
  if(memory.status!=linked_shrink::Status::applied)return {convert(memory.status)};
  const auto readX=[&](unsigned at){return current(Space::x,at);};
  program_code::Status codeStatus=program_code::Status::applied;
  const auto relocate=[&](unsigned descriptor,const auto& input,const auto& writableX,auto& ordered){
   program_code::Registers loader;const auto result=program_code::relocate(descriptor,input,writableX,programWritable,{0x20000,true,true},ordered,nextPrograms,loader);
   if(result!=program_code::Status::applied)codeStatus=result;
   return result==program_code::Status::applied?compiler::Status::applied:result==program_code::Status::capacity?compiler::Status::capacity:result==program_code::Status::invalidInput?compiler::Status::invalidInput:compiler::Status::missingMemory;
  };
  bindings::Registers cursor{returned.r[1],returned.r[2],returned.r[3],returned.r[4]};
  compiler::Endpoint endpoint;endpoint.x1=returned.x1;endpoint.n=returned.n;endpoint.y17=current(Space::y,0x17);compiler::Emission emitted;
  const auto compiled=compiler::emit(sources,readX,writable,work,cursor,relocate,addressing,&emitted,&endpoint);
  if(compiled!=compiler::Status::applied)return {codeStatus==program_code::Status::applied?Status::compilerRejected:Status::codeRejected,compiled,codeStatus};
  if(!endpoint.terminal||!endpoint.valid())return {Status::missingEndpoint};
  returned.r[0]=endpoint.r0;returned.r[1]=cursor.r1;returned.r[2]=cursor.r2;returned.r[3]=cursor.r3;returned.r[4]=cursor.r4;returned.r[5]=endpoint.r5;
  returned.x0=endpoint.x0;returned.x1=endpoint.x1;returned.n=endpoint.n;
  // All remaining unreported compiler scratch is overwritten by these actual
  // prefix instructions and53B7F before it can influence an output or read.
  returned.a=I(returned.r[3])*q;returned.y1=memory.get(rootCells[graph]);returned.a-=I(returned.y1)*q;
  memory.put(lengthCells[graph],wave_cache::transfer(returned.a));returned.y0=wave_cache::transfer(returned.a);
  if(memory.status!=linked_shrink::Status::applied)return {convert(memory.status)};
  const auto shrunk=linked_shrink::process(linked_shrink::Entry::shrink53B7F,returned,current,work);
  if(shrunk!=linked_shrink::Status::applied)return {convert(shrunk)};
  for(std::size_t i=0;i<work.size();++i){const auto* entry=work.at(i);if(!entry||!pending.stage(entry->address,entry->value))return {Status::capacity};}
  next.graphs[graph]=emitted;next.emitted[graph]=true;
 }
 plan=next;registers=returned;programs=nextPrograms;writes=pending;return {};
}
} // namespace virion::ti2::canonical_graph_construction

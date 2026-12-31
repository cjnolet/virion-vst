#pragma once
#include "ti2_canonical_program_supervisor.hpp"
#include "ti2_canonical_voice_graph.hpp"

namespace virion::ti2::canonical_work_voice_graph {
using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Stage {begin,voice,finish,complete};
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,graphRejected,unsupportedContinuation,budgetExceeded};
struct Cursor {Stage stage=Stage::begin;unsigned nextEntry=0xf59,visits=0;};
struct Result {unsigned callbacks=0;bool complete=false;};
namespace detail {
inline Status convert(canonical_program_supervisor::Status s)noexcept {
 using S=canonical_program_supervisor::Status;return s==S::applied?Status::applied:s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::capacity?Status::capacity:Status::invalidInput;
}
}
// Actual P0F59 -> native voice nodes -> P0F60/P55267. Each successful step
// publishes its journal before the next on the SAME retained RAM. This keeps
// ordered control/replay stores without one oversized whole-graph transaction.
// Qualified outputs are canonical RAM, continuation and native scratch; the
// nested voice graph does not promise all firmware volatile registers/flags.
template<class Read,class Voice>Status step(Cursor& cursor,Registers& context,const Read& read,Journal& writes,Result& result,const Voice& voice,unsigned budget=512)noexcept {
 if(!budget||unsigned(cursor.stage)>unsigned(Stage::complete)||cursor.stage==Stage::complete)return Status::invalidInput;
 if(cursor.visits>=budget)return Status::budgetExceeded;
 for(unsigned i=0;i<8;++i)if(context.r[i]>0xffffffu||context.m[i]>0xffffffu||context.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{context.x0,context.x1,context.y0,context.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(context.a<-(std::int64_t(1)<<55)||context.a>=(std::int64_t(1)<<55)||context.b<-(std::int64_t(1)<<55)||context.b>=(std::int64_t(1)<<55))return Status::invalidInput;
 auto q=context;auto pending=writes;auto next=cursor;Result returned;
 if(next.stage==Stage::voice){
  canonical_voice_graph::Result graph;
  const auto status=voice(next.nextEntry,q,read,pending,graph);
  using S=canonical_voice_graph::Status;
  if(status!=S::applied)return status==S::missingWord?Status::missingWord:status==S::invalidAddress?Status::invalidAddress:status==S::capacity?Status::capacity:Status::graphRejected;
  returned.callbacks=graph.callbacks;next.nextEntry=graph.nextEntry;
  if(graph.returned){if(graph.nextEntry!=0xf60)return Status::unsupportedContinuation;next.stage=Stage::finish;}
 }else{
  if((next.stage==Stage::begin&&next.nextEntry!=0xf59)||(next.stage==Stage::finish&&next.nextEntry!=0xf60))return Status::invalidInput;
  canonical_program_supervisor::Reject calls;
  canonical_program_supervisor::Machine<Read,Journal,canonical_program_supervisor::Reject> machine{read,pending,q,calls};
  if(next.stage==Stage::begin){machine.beginWork();next.nextEntry=q.r[5];next.stage=q.r[5]==0xf60?Stage::finish:Stage::voice;}
  else {machine.finishWork();next.stage=Stage::complete;next.nextEntry=0;returned.complete=true;}
  const auto status=detail::convert(machine.result().status);if(status!=Status::applied)return status;
 }
 ++next.visits;context=q;writes=pending;cursor=next;result=returned;return Status::applied;
}
}

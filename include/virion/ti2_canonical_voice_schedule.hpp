#pragma once

#include "ti2_canonical_work_voice_graph.hpp"

namespace virion::ti2::canonical_voice_schedule {
namespace work=canonical_work_voice_graph;
namespace supervisor=canonical_program_supervisor;
using Registers=work::Registers;
using Journal=work::Journal;
using Status=work::Status;
enum class Stage {begin,select,work,resume,complete};
struct Cursor {
 Stage stage=Stage::begin;
 unsigned entry=0xe8e,visits=0;
 supervisor::VoiceLoop loop{};
 work::Cursor workCall{};
};
struct Result {bool complete=false;unsigned compiledSources=0;bool workReturned=false;};

// A selected program's real E8E or 5443D visit. The caller publishes each
// successful stage to the same retained RAM and does not interleave edits,
// another program, or another frame inside the executing work call.
template<class Read,class Voice,class ProgramState=compiled_source::SignalWordsOnly>
Status step(const canonical_graph_construction::Plan& plan,Cursor& cursor,
            Registers& registers,const Read& read,Journal& writes,Result& result,
            const Voice& voice,const ProgramState& program={},unsigned visitBudget=32768,
            unsigned workBudget=512)noexcept {
 if(!visitBudget||!workBudget||!work::detail::valid(registers)||!plan.prepared||
    (cursor.entry!=0xe8e&&cursor.entry!=0x5443d)||cursor.stage>=Stage::complete)
  return Status::invalidInput;
 const auto get=[&](unsigned at){
  const auto current=writes.latest(wave_cache::key(wave_cache::Space::x,at));
  return current?current:read(wave_cache::Space::x,at);
 };
 const auto owner=get(0x54132),identity=get(0x1f3a);
 if(!owner||!identity)return Status::missingWord;
 if(*owner!=wave_cache::Word(plan.program)||*identity!=plan.identity)return Status::invalidInput;

 auto next=cursor;
 Result output;
 if(next.stage==Stage::work){
  if(!next.loop.active)return Status::invalidInput;
  work::Result current;
  const auto status=work::stepRetained(plan,next.workCall,registers,read,writes,current,voice,program,workBudget);
  if(status!=Status::applied)return status;
  output.compiledSources=current.compiledSources;
  if(current.complete)next.stage=Stage::resume;
 }else{
  auto q=registers;
  auto pending=writes;
  supervisor::Reject dependencies;
  supervisor::Machine<Read,Journal,supervisor::Reject> machine{read,pending,q,dependencies};
  switch(next.stage){
  case Stage::begin:
   if(next.visits||next.loop.active)return Status::invalidInput;
   machine.beginVoiceSchedule(next.loop,next.entry==0x5443d);
   break;
  case Stage::select:{
   if(!next.loop.active)return Status::invalidInput;
   if(next.visits>=visitBudget)return Status::budgetExceeded;
   if(next.loop.alternate&&!next.loop.remaining)return Status::invalidInput;
   ++next.visits;
   const auto visit=machine.scheduleVoiceVisit(next.loop);
   if(visit==supervisor::VoiceVisit::work){
    next.workCall=work::Cursor::forTransition();
    next.stage=Stage::work;
   }else if(machine.good())machine.finishVoiceVisit(next.loop,visit);
   break;
  }
  case Stage::resume:
   if(!next.loop.active||!next.visits||next.workCall.stage!=work::Stage::complete||
      (next.loop.alternate&&!next.loop.remaining))return Status::invalidInput;
   machine.finishVoiceVisit(next.loop,supervisor::VoiceVisit::work);
   output.workReturned=true;
   break;
  default:return Status::invalidInput;
  }
  const auto status=work::detail::convert(machine.result().status);
  if(status!=Status::applied)return status;
  if(next.stage!=Stage::work)next.stage=next.loop.active?Stage::select:Stage::complete;
  output.complete=next.stage==Stage::complete;
  registers=q;
  writes=pending;
 }
 cursor=next;
 result=output;
 return Status::applied;
}
} // namespace virion::ti2::canonical_voice_schedule

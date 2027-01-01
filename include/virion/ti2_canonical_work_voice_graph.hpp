#pragma once
#include "ti2_canonical_program_supervisor.hpp"
#include "ti2_canonical_voice_graph.hpp"
#include "ti2_canonical_graph_construction.hpp"
#include "ti2_canonical_work_gates.hpp"
#include "ti2_compiled_source.hpp"
#include <algorithm>

namespace virion::ti2::canonical_work_voice_graph {
using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Stage {begin,voice,finish,complete,beforeTransition,restoreTransition};
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,graphRejected,unsupportedContinuation,budgetExceeded};
struct RetainedIdentity {
 unsigned program=0,master=0,live=0,words=0;
 wave_cache::Word identity=0;
 bool operator==(const RetainedIdentity& other)const noexcept {
  return program==other.program&&master==other.master&&live==other.live&&words==other.words&&identity==other.identity;
 }
};
struct Cursor {
 Stage stage=Stage::begin;
 unsigned nextEntry=0xf59,visits=0;
 RetainedIdentity retained{};
 unsigned nextRecord=0;
 bool nativeTail=false;
 bool restoreGeometry=false;

 static Cursor forTransition(unsigned entry=0xf51)noexcept {
  Cursor cursor;cursor.stage=Stage::beforeTransition;cursor.nextEntry=entry;return cursor;
 }
};
struct Result {unsigned callbacks=0;bool complete=false;unsigned compiledSources=0;};
namespace detail {
inline Status convert(canonical_program_supervisor::Status s)noexcept {
 using S=canonical_program_supervisor::Status;return s==S::applied?Status::applied:s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::capacity?Status::capacity:Status::invalidInput;
}
inline bool valid(const Registers& context)noexcept {
 for(unsigned i=0;i<8;++i)if(context.r[i]>0xffffffu||context.m[i]>0xffffffu||context.n[i]>0xffffffu)return false;
 for(auto value:{context.x0,context.x1,context.y0,context.y1})if(!wave_cache::word(value))return false;
 return context.a>=-(std::int64_t(1)<<55)&&context.a<(std::int64_t(1)<<55)&&
        context.b>=-(std::int64_t(1)<<55)&&context.b<(std::int64_t(1)<<55);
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
 if(!detail::valid(context))return Status::invalidInput;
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

// P565BA uses graph 1. P543D0 publishes the master and live ranges before
// calling P0F59. Keep that same owner for the entire work call. The caller
// owns a live Plan and its code epoch until this Cursor reaches complete.
template<class Read,class Voice,class ProgramState=compiled_source::SignalWordsOnly>
Status stepRetained(const canonical_graph_construction::Plan& plan,Cursor& cursor,
 Registers& context,const Read& read,Journal& writes,Result& result,const Voice& voice,
 const ProgramState& program={},unsigned budget=512,bool prefixAlreadyRun=false)noexcept {
 const auto& manifest=plan.graphs[1];
 if(!plan.prepared||!plan.program||!plan.emitted[1]||
    !manifest.nodeCount||manifest.nodeCount>manifest.nodes.size())return Status::invalidInput;
 const auto readX=[&](unsigned at)->std::optional<wave_cache::Word>{
  const auto word=writes.latest(wave_cache::key(wave_cache::Space::x,at));
  const auto value=word?word:read(wave_cache::Space::x,at);
  if(!value||!wave_cache::word(*value))return {};
  return value;
 };
 const auto owner=readX(0x54132),identity=readX(0x1f3a),workTemplate=readX(0x1f66),master=readX(0x1f67),
            words=readX(0x1f68);
 if(!owner||!identity||!workTemplate||!master||!words)return Status::missingWord;
 if(*owner!=wave_cache::Word(plan.program)||*identity!=plan.identity||
    *workTemplate!=0x565ba||*master<=0||*words<2||
    unsigned(*words)>descriptor_compiler::maximumWords)return Status::invalidInput;
 constexpr unsigned end=canonical_memory::Owner::end;
 if(unsigned(*master)>=end||unsigned(*words)>end-unsigned(*master))return Status::invalidAddress;
 const auto& first=manifest.nodes.front();
 const auto& last=manifest.nodes[manifest.nodeCount-1];
 if(first.record!=unsigned(*master)||first.constructor!=0x563d6||
    !last.hasRuntime||!last.stop||last.runtime!=0xf60||
    last.record!=unsigned(*master)+unsigned(*words)-2||last.arguments!=last.record+1||
    last.count!=1)return Status::invalidInput;
 if(cursor.stage==Stage::beforeTransition||cursor.stage==Stage::restoreTransition){
  if(prefixAlreadyRun||!budget||!detail::valid(context))return Status::invalidInput;
  auto q=context;
  auto pending=writes;
  auto next=cursor;
  canonical_program_supervisor::Reject calls;
  canonical_program_supervisor::Machine<Read,Journal,canonical_program_supervisor::Reject> machine{read,pending,q,calls};
  Result returned;
  if(cursor.stage==Stage::beforeTransition){
   if(cursor.visits||cursor.retained.program||cursor.restoreGeometry)return Status::invalidInput;
   if(cursor.nextEntry==0xf51)next.restoreGeometry=machine.beginWorkGraph();
   else if(cursor.nextEntry==0x543d0)next.restoreGeometry=machine.beginWorkTransition();
   else return Status::unsupportedContinuation;
   next.stage=Stage::begin;
   next.nextEntry=0xf59;
  }else{
   const auto live=readX(0x1f88);
   if(!live)return Status::missingWord;
   if(!cursor.restoreGeometry||cursor.retained.program!=plan.program||
      cursor.retained.identity!=plan.identity||*master!=wave_cache::Word(cursor.retained.master)||
      *words!=wave_cache::Word(cursor.retained.words)||*live!=wave_cache::Word(cursor.retained.live))
    return Status::invalidInput;
   machine.finishWorkTransition();
   next.stage=Stage::complete;
   next.restoreGeometry=false;
   returned.complete=true;
  }
  const auto status=detail::convert(machine.result().status);
  if(status!=Status::applied)return status;
  context=q;writes=pending;cursor=next;result=returned;
  return Status::applied;
 }
 const auto live=readX(0x1f88);
 if(!live)return Status::missingWord;
 if(*live<=0)return Status::invalidInput;
 const RetainedIdentity binding{plan.program,unsigned(*master),unsigned(*live),unsigned(*words),*identity};
 if(binding.live>=end||binding.words>end-binding.live)return Status::invalidAddress;
 if(binding.master<binding.live+binding.words&&binding.live<binding.master+binding.words)return Status::invalidInput;
 auto next=cursor;
 if(cursor.stage==Stage::begin){
  if(cursor.visits||cursor.retained.program||cursor.nativeTail||cursor.nextRecord||
     context.r[3]!=binding.live+unsigned(prefixAlreadyRun)||
     manifest.sourceCount>manifest.sources.size())return Status::invalidInput;
  unsigned address=binding.master;
  for(unsigned i=0;i<manifest.nodeCount;++i){
   const auto& node=manifest.nodes[i];
   if(!compiled_source::detail::validSuccessor(node,address,binding.master+binding.words)||
      node.stop!=(i+1==manifest.nodeCount))return Status::invalidInput;
   address=node.arguments+node.count;
  }
  const auto runtime=readX(binding.live);
  const auto marker=readX(binding.live+binding.words-1);
  if(!runtime||!marker)return Status::missingWord;
  if(*runtime!=first.runtime||*marker!=wave_cache::Word(descriptor_compiler::terminator))
   return Status::invalidInput;
  if(prefixAlreadyRun){
   if(context.r[5]!=unsigned(first.runtime))return Status::invalidInput;
   next.stage=Stage::voice;
   next.nextEntry=context.r[5];
   next.nextRecord=binding.live;
  }
 }else if(prefixAlreadyRun||!(cursor.retained==binding))return Status::invalidInput;

 unsigned compiled=0;
 bool enteredNativeTail=false;
 const auto findNode=[&](unsigned record)->const descriptor_compiler::EmittedNode*{
  if(record<binding.live||record-binding.live>=binding.words)return nullptr;
  const unsigned masterRecord=binding.master+(record-binding.live);
  const auto endNode=manifest.nodes.begin()+manifest.nodeCount;
  const auto node=std::lower_bound(manifest.nodes.begin(),endNode,masterRecord,
      [](const auto& item,unsigned address){return item.record<address;});
  return node!=endNode&&node->record==masterRecord?&*node:nullptr;
 };
 const auto dispatch=[&](unsigned entry,Registers& state,const Read& memory,Journal& pending,
                         canonical_voice_graph::Result& output){
  using GraphStatus=canonical_voice_graph::Status;
  using SourceStatus=compiled_source::Status;
  if(next.nativeTail)return voice(entry,state,memory,pending,output);
  if(!state.r[3]||state.r[3]-1!=next.nextRecord||
     state.r[5]!=entry||!canonical_voice_graph::detail::linear(state))
   return GraphStatus::invalidContext;
  const unsigned liveRecord=state.r[3]-1;
  const auto* node=findNode(liveRecord);
  if(!node||node->stop||node->runtime!=wave_cache::Word(entry))
   return GraphStatus::unsupportedEntry;
  const auto actual=readX(liveRecord);
  if(!actual)return GraphStatus::missingWord;
  if(*actual!=node->runtime)return GraphStatus::unsupportedEntry;

  // These constructors copy the original fixed bodies to allocated P.
  // Dispatch the native body after matching its real relocated cursor/PC.
  if(node->constructor==0x563d6||node->constructor==0x5641a){
   const bool tail=node->constructor==0x5641a;
   const auto body=tail?canonical_voice_graph::Entry::additionalSource:canonical_voice_graph::Entry::source;
   const auto status=voice(unsigned(body),state,memory,pending,output);
   if(status==GraphStatus::applied)enteredNativeTail=tail;
   return status;
  }
  unsigned successorRecord=0,successorR3=0,successorPC=0;
  std::optional<unsigned> nextN3,nextN4;
  if(node->source!=descriptor_compiler::noSource){
   compiled_source::Result source;
   const auto status=compiled_source::processLive(manifest,
       compiled_source::LiveRecords{binding.master,binding.live,binding.words},
       entry,state.r[3],memory,pending,source,program);
   if(status==SourceStatus::missingWord)return GraphStatus::missingWord;
   if(status==SourceStatus::capacity)return GraphStatus::capacity;
   if(status!=SourceStatus::applied)return GraphStatus::sourceRejected;
   successorRecord=source.successorRecord;successorR3=source.r3;successorPC=source.r5;
   nextN3=source.n3;
   nextN4=source.n4;
   compiled=1;
  }else if(canonical_source_mix::supported(node->constructor)){
   canonical_source_mix::Result mix;
   const auto status=canonical_source_mix::process(*node,liveRecord,memory,pending,mix);
   using MixStatus=canonical_wave::Status;
   if(status==MixStatus::missingWord)return GraphStatus::missingWord;
   if(status==MixStatus::capacity)return GraphStatus::capacity;
   if(status!=MixStatus::applied)return GraphStatus::sourceRejected;
   successorRecord=mix.successorRecord;successorR3=mix.r3;successorPC=mix.r5;
  }else {
   canonical_work_gates::Result gate;
   using GateStatus=canonical_work_gates::Status;
   const auto status=canonical_work_gates::process(*node,liveRecord,state.r[3],memory,pending,gate);
   if(status==GateStatus::notGate)return GraphStatus::unsupportedEntry;
   if(status==GateStatus::missingWord)return GraphStatus::missingWord;
   if(status==GateStatus::capacity)return GraphStatus::capacity;
   if(status!=GateStatus::applied)return GraphStatus::sourceRejected;
   successorRecord=gate.successorRecord;successorR3=gate.r3;successorPC=gate.r5;
   nextN3=gate.n3;
   nextN4=gate.n4;
  }

  const auto* successor=findNode(successorRecord);
  if(!successor||successor->runtime!=wave_cache::Word(successorPC)||successorR3!=successorRecord+1)
   return GraphStatus::unsupportedEntry;
  state.r[3]=successorR3;
  state.r[5]=successorPC;
  if(nextN3)state.n[3]=*nextN3;
  if(nextN4)state.n[4]=*nextN4;
  output={successorPC,0,successor->stop};
  return GraphStatus::applied;
 };
 const auto applied=step(next,context,read,writes,result,dispatch,budget);
 if(applied!=Status::applied)return applied;
 next.retained=binding;
 next.nativeTail=next.nativeTail||enteredNativeTail;
 next.nextRecord=next.stage==Stage::voice&&!next.nativeTail?context.r[3]-1:0;
 if(next.stage==Stage::complete&&next.restoreGeometry){
  next.stage=Stage::restoreTransition;
  result.complete=false;
 }
 cursor=next;
 result.compiledSources=compiled;
 return Status::applied;
}

// The supervisor owns P543D0, P0F59 and P0F60. This service handles only
// the threaded nodes between them, using the same published graph plan and
// the provisional stores of the enclosing supervisor transaction.
template<class Voice,class ProgramState=compiled_source::SignalWordsOnly>
struct SupervisorWork {
 const canonical_graph_construction::Plan* plan=nullptr;
 const Voice* voice=nullptr;
 unsigned budget=512;
 ProgramState program{};

 template<class Read>
 canonical_program_supervisor::Status graph(unsigned entry,unsigned stop,Registers& context,
                                            const Read& read,Journal& writes)const noexcept {
  using SupervisorStatus=canonical_program_supervisor::Status;
  if(!plan||!voice||entry!=context.r[5]||stop!=0xf60)return SupervisorStatus::unsupportedGraph;
  Cursor cursor;
  Result result;
  do {
   const auto status=stepRetained(*plan,cursor,context,read,writes,result,*voice,program,budget,!cursor.visits);
   if(status==Status::missingWord)return SupervisorStatus::missingWord;
   if(status==Status::invalidAddress)return SupervisorStatus::invalidAddress;
   if(status==Status::capacity)return SupervisorStatus::capacity;
   if(status!=Status::applied)return SupervisorStatus::unsupportedGraph;
  }while(cursor.stage==Stage::voice);
  return cursor.stage==Stage::finish&&cursor.nextEntry==stop&&context.r[5]==stop
      ?SupervisorStatus::applied:SupervisorStatus::invalidSequence;
 }
 template<class Read>
 canonical_program_supervisor::Status operator()(unsigned,Registers&,const Read&,Journal&)const noexcept {
  return canonical_program_supervisor::Status::unsupportedCall;
 }
};
}

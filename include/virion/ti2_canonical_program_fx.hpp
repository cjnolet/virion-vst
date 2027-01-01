#pragma once
#include "ti2_canonical_compiled_fx.hpp"

namespace virion::ti2::canonical_program_fx {
using namespace canonical_program_supervisor;
using ReturnStack=canonical_registers::ReturnStack;
enum class Entry:unsigned {controlE04=0xe04,audioE65=0xe65};
namespace detail {
// These two supervisor bodies enter their threaded graph by JMP(R5), after
// their geometry JSR has returned. They retain the caller's actual SSH/LA.
// Work/voice scheduling and the full DE0 supervisor require other call contexts
// and are intentionally not admitted by this composition.
template<class Code,class Original,class Receivers>struct Services:Reject {
 const canonical_graph_construction::Plan* plan;unsigned graphIndex,continuation,mode,maximumNodes;
 const Code* code;const Original* authentic;Receivers receivers;
 const ReturnStack* stack;unsigned loopAddress;canonical_compiled_fx::DispatchScope scope;
 Services(const canonical_graph_construction::Plan& p,unsigned g,unsigned stop,unsigned arithmeticMode,unsigned budget,
          const Code& actualCode,const Original& original,Receivers calls,const ReturnStack* ssh,unsigned la,
          canonical_compiled_fx::DispatchScope dispatchScope)noexcept:
  plan(&p),graphIndex(g),continuation(stop),mode(arithmeticMode),maximumNodes(budget),code(&actualCode),authentic(&original),receivers(calls),stack(ssh),loopAddress(la),scope(dispatchScope){}
 template<class Read,class Writes>Result graph(unsigned entry,unsigned stop,Registers& r,const Read& read,Writes& writes)noexcept {
  if(stop!=continuation)return {Status::invalidSequence};
  canonical_fx_code::Bindings bindings;unsigned actualEntry=0;
  // Re-admit after the supervisor's actual prefix stores. No cached code or
  // manifest identity survives a program/bank change between visits.
  const auto admitted=canonical_compiled_fx::prepare(*plan,graphIndex,continuation,read,*code,*authentic,writes,bindings,actualEntry,scope);
  if(!admitted)return admitted;
  if(actualEntry!=entry||r.r[3]!=plan->graphs[graphIndex].nodes[0].arguments)return {Status::invalidSequence};
  return canonical_threaded_fx_graph::processGraph(entry,stop,mode,r,read,writes,receivers,stack,loopAddress,maximumNodes,&bindings);
 }
};
}
// Complete E04/E65 prefix -> admitted native FX graph -> original cost/return.
// Actual caller context and immutable original code authentication are required
// for every visit. Preparation and all native stores/callbacks form one
// transaction. Failed code admission or a late supervisor read publishes none.
template<class Read,class Code,class Original,class Writes,class Receivers>
Result process(Entry entry,const canonical_graph_construction::Plan& plan,unsigned actualArithmeticModeWord,
 Registers& r,const Read& read,const Code& code,const Original& authentic,Writes& writes,Receivers& receivers,
 const ReturnStack* actualEntryStack,std::optional<unsigned> actualEntryLoopAddress,unsigned maximumNodes=1024,
 canonical_compiled_fx::DispatchScope scope=canonical_compiled_fx::DispatchScope::entireGraph)noexcept {
 if((entry!=Entry::controlE04&&entry!=Entry::audioE65)||!maximumNodes||actualArithmeticModeWord>0xffffffu||(actualArithmeticModeWord&0x326c00u)||
    !actualEntryStack||!actualEntryStack->valid()||!actualEntryLoopAddress||*actualEntryLoopAddress>0xffffffu)return {Status::invalidInput};
 const unsigned graph=entry==Entry::controlE04?0:2,continuation=graph==0?0xe1e:0xe85;
 // Empty graphs bypass the graph callback in the actual supervisor, but must
 // still belong to this retained program and have an authenticated terminator.
 canonical_fx_code::Bindings bindings;unsigned actualEntry=0;
 const auto admitted=canonical_compiled_fx::prepare(plan,graph,continuation,read,code,authentic,writes,bindings,actualEntry,scope);
 if(!admitted)return admitted;
 detail::Services<Code,Original,Receivers> services{plan,graph,continuation,actualArithmeticModeWord,maximumNodes,code,authentic,receivers,actualEntryStack,*actualEntryLoopAddress,scope};
 const auto result=canonical_program_supervisor::process(unsigned(entry),r,read,writes,services);
 if(result)receivers=services.receivers;return result;
}
template<class Read,class Code,class Original,class Writes>
Result process(Entry entry,const canonical_graph_construction::Plan& plan,unsigned actualArithmeticModeWord,
 Registers& r,const Read& read,const Code& code,const Original& authentic,Writes& writes,
 const ReturnStack* actualEntryStack,std::optional<unsigned> actualEntryLoopAddress,unsigned maximumNodes=1024,
 canonical_compiled_fx::DispatchScope scope=canonical_compiled_fx::DispatchScope::entireGraph)noexcept {
 canonical_threaded_fx_graph::NativeReceiverCalls receivers;
 return process(entry,plan,actualArithmeticModeWord,r,read,code,authentic,writes,receivers,actualEntryStack,actualEntryLoopAddress,maximumNodes,scope);
}
} // namespace virion::ti2::canonical_program_fx

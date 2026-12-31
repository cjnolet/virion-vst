#pragma once
#include "ti2_canonical_filter_coefficient_nodes.hpp"
#include "ti2_canonical_fixed_filter_nodes.hpp"
#include "ti2_descriptor_compiler.hpp"
#include "ti2_gain_buffer.hpp"

namespace virion::ti2::canonical_fixed_character {
using Word=wave_cache::Word;using Space=wave_cache::Space;using Journal=program_context::Journal;
namespace compiler=descriptor_compiler;
enum class Status {applied,invalidManifest,invalidContext,missingWord,invalidAddress,capacity,nodeRejected};
struct Context {std::array<unsigned,7> modifiers{};};
struct Result {unsigned r3=0,nextEntry=0,nodes=0;};
namespace detail {
template<class Read> Status gain(unsigned record,const Context& context,const Read& read,Journal& writes,Result& result)noexcept {
 for(unsigned i=0;i<4;++i)if(context.modifiers[i]!=0xffffffu)return Status::invalidContext;
 auto pending=writes;canonical_clock::detail::IO<Read,Journal> io{read,pending};
 const auto last=io.get(Space::y,0x24),shift=io.get(Space::y,0x20),prefix=io.get(Space::y,0x27);
 if(io.status!=canonical_clock::Status::applied)return Status::missingWord;
 if(last<1||last>511||shift<0||shift>9)return Status::invalidContext;
 const auto get=[&](unsigned at){return io.read(Space::x,at);};
 const auto put=[&](unsigned at,Word value){io.put(Space::x,at,value);return io.status==canonical_clock::Status::applied;};
 gain_buffer::Result output;
 const bool applied=gain_buffer::dry(record,{unsigned(last)+1,unsigned(shift),prefix},get,put,output);
 if(io.status!=canonical_clock::Status::applied)return io.status==canonical_clock::Status::capacity?Status::capacity:io.status==canonical_clock::Status::invalidAddress?Status::invalidAddress:Status::missingWord;
 if(!applied)return Status::nodeRejected;
 writes=pending;result={output.recordEnd,output.continuation,1};return Status::applied;
}
}
// Execute the actual fixed Character invocation emitted by the native compiler.
// Current canonical records/tables/geometry remain authoritative; the manifest
// identifies recovered native bodies after code relocation. It never executes
// instructions. Unknown descriptors, modified links or records reject the
// complete invocation atomically. RAM and continuation are outputs, not flags
// or all firmware volatile registers. The caller owns manifest/RAM provenance.
template<class Read> Status process(const compiler::Emission& emission,unsigned invocation,const Context& context,
 const Read& read,Journal& writes,Result& result)noexcept {
 if(emission.sourceCount>emission.sources.size()||emission.nodeCount>emission.nodes.size()||invocation>=emission.sourceCount)return Status::invalidManifest;
 const auto& owner=emission.sources[invocation];
 if(!owner.completed||owner.model!=compiler::noSource||!compiler::fixedCharacterWrapper(owner.wrapper)||!owner.nodeCount||owner.firstNode>emission.nodeCount||owner.nodeCount>emission.nodeCount-owner.firstNode)return Status::invalidManifest;
 for(auto m:context.modifiers)if(m!=0xffffffu)return Status::invalidContext;
 auto pending=writes;Result output;unsigned cursor=owner.firstRecord;
 const auto current=[&](unsigned at)->std::optional<Word>{if(auto value=pending.latest(at))return value;return read(Space::x,at);};
 for(unsigned index=0;index<owner.nodeCount;++index){
  const auto& node=emission.nodes[owner.firstNode+index];const auto recipe=compiler::constructor(node.constructor);
  if(!node.hasRuntime||node.stop||node.source!=invocation||node.record!=cursor||node.arguments!=cursor+1||!recipe||recipe->count!=node.count)return Status::invalidManifest;
  const auto runtime=current(cursor);if(!runtime)return Status::missingWord;if(*runtime!=node.runtime)return Status::invalidManifest;
  cursor=node.arguments+node.count;
  if(cursor>owner.endRecord||cursor>=canonical_memory::Owner::end)return Status::invalidManifest;
  unsigned returned=0,next=0;
  namespace coefficients=canonical_filter_coefficient_nodes;namespace filters=canonical_fixed_filter_nodes;
  if(node.descriptor==0x5aaa7||node.descriptor==0x594a2||node.descriptor==0x595b7){
   const auto entry=node.descriptor==0x5aaa7?coefficients::Entry::coordinate:node.descriptor==0x594a2?coefficients::Entry::firstOrder:coefficients::Entry::biquad;
   const unsigned ctor=node.descriptor==0x5aaa7?0x5aa99:node.descriptor==0x594a2?0x5949a:0x595ad;
   if(node.constructor!=ctor)return Status::invalidManifest;
   coefficients::Context q;q.r3=node.arguments;q.modifiers.fill(0xffffffu);
   coefficients::Result out;const auto status=coefficients::process(entry,q,read,pending,out);
   if(status!=coefficients::Status::applied)return status==coefficients::Status::capacity?Status::capacity:status==coefficients::Status::missingWord?Status::missingWord:Status::nodeRejected;
   returned=out.r3;next=out.nextEntry;
  }else if(node.descriptor==0x5951f||node.descriptor==0x5969b||node.descriptor==0x5971f){
   const auto entry=node.descriptor==0x5951f?filters::Entry::firstOrder:node.descriptor==0x5969b?filters::Entry::biquad:filters::Entry::scaledBiquad;
   const unsigned ctor=node.descriptor==0x5951f?0x59516:node.descriptor==0x5969b?0x59690:0x59712;
   if(node.constructor!=ctor)return Status::invalidManifest;
   filters::Context q;q.r3=node.arguments;for(unsigned i=0;i<4;++i)q.modifiers[i]=context.modifiers[i];
   filters::Result out;const auto status=filters::process(entry,q,read,pending,out);
   if(status!=filters::Status::applied)return status==filters::Status::capacity?Status::capacity:status==filters::Status::missingWord?Status::missingWord:Status::nodeRejected;
   returned=out.r3;next=out.nextEntry;
  }else if(node.descriptor==0x5af59){
   if(node.constructor!=0x5af4f)return Status::invalidManifest;
   Result out;const auto status=detail::gain(node.arguments,context,read,pending,out);if(status!=Status::applied)return status;returned=out.r3;next=out.nextEntry;
  }else return Status::invalidManifest;
  const auto link=current(cursor);if(!link)return Status::missingWord;
  if(returned!=cursor+1||next!=(unsigned(*link)&0xffffffu))return Status::invalidManifest;
  if(index+1<owner.nodeCount&&next!=(unsigned(emission.nodes[owner.firstNode+index+1].runtime)&0xffffffu))return Status::invalidManifest;
  output={returned,next,index+1};
 }
 if(cursor!=owner.endRecord)return Status::invalidManifest;
 writes=pending;result=output;return Status::applied;
}
}

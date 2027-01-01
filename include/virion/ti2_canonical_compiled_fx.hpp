#pragma once
#include "ti2_canonical_graph_construction.hpp"
#include "ti2_canonical_threaded_fx_graph.hpp"

namespace virion::ti2::canonical_compiled_fx {
using namespace canonical_program_supervisor;
using Bindings=canonical_fx_code::Bindings;
enum class DispatchScope {entireGraph, reachedNodes};
// Setup/frontier admission only. The caller retains this program's Plan and
// actual canonical bank, and authenticates the immutable original code reader.
// ReadCode supplies actual P; ReadOriginal supplies the authenticated original
// P image (including its external descriptor headers). Pending P/X stores are
// forwarded in canonical physical order. No instructions execute here.
// The caller must invalidate/reprepare bindings if their code epoch changes.
template<class Read,class ReadCode,class ReadOriginal,class Writes>
Result prepare(const canonical_graph_construction::Plan& plan,unsigned graph,unsigned continuation,
 const Read& read,const ReadCode& code,const ReadOriginal& authentic,const Writes& writes,
 Bindings& bindings,unsigned& entry,DispatchScope scope=DispatchScope::entireGraph)noexcept {
 if(!plan.prepared||graph>=plan.graphs.size()||!plan.emitted[graph]||continuation>=canonical_memory::Owner::end)return {Status::invalidInput};
 const auto& manifest=plan.graphs[graph];if(!manifest.nodeCount||manifest.nodeCount>manifest.nodes.size())return {Status::invalidInput};
 const auto x=[&](unsigned at)->std::optional<Word>{const auto key=canonical_memory::Owner::key(canonical_memory::Area::x,at);if(!key)return {};auto value=writes.latest(*key);if(!value)value=read(Space::x,at);return value&&wave_cache::word(*value)?value:std::nullopt;};
 const auto p=[&](unsigned at)->std::optional<Word>{const auto key=canonical_memory::Owner::key(canonical_memory::Area::p,at);if(!key)return {};auto value=writes.latest(*key);if(!value)value=code(at);return value&&wave_cache::word(*value)?value:std::nullopt;};
 const auto original=[&](unsigned at)->std::optional<Word>{const auto value=authentic(at);return value&&wave_cache::word(*value)?value:std::nullopt;};
 constexpr std::array<unsigned,3> roots{{0x1f64,0x1f67,0x1f6a}};
 const auto owner=x(0x54132),identity=x(0x1f3a),root=x(roots[graph]),length=x(roots[graph]+1);
 if(!owner||!identity||!root||!length)return {Status::missingWord};
 if(source_bindings::bits(*owner)!=plan.program||*identity!=plan.identity||*root<0||*length<1||*length>4096)return {Status::invalidSequence};
 unsigned cursor=unsigned(*root);if(cursor>=canonical_memory::Owner::end||unsigned(*length)>canonical_memory::Owner::end-cursor)return {Status::invalidAddress};
 const unsigned end=cursor+unsigned(*length);Bindings prepared;
 for(unsigned i=0;i<manifest.nodeCount;++i){
  const auto& node=manifest.nodes[i];
  if(!node.hasRuntime||node.record!=cursor||node.arguments!=cursor+1||node.arguments>end||node.count>end-node.arguments)return {Status::invalidSequence,node.descriptor};
  const auto runtime=x(cursor);if(!runtime)return {Status::missingWord,cursor};if(*runtime!=node.runtime)return {Status::invalidSequence,cursor};
  if(node.stop){
   if(i+1!=manifest.nodeCount||node.constructor!=0x54c1b||node.descriptor!=descriptor_compiler::terminator||node.count!=1||node.runtime!=Word(continuation))return {Status::invalidSequence,node.descriptor};
   const auto marker=x(node.arguments);if(!marker)return {Status::missingWord,node.arguments};if(*marker!=Word(descriptor_compiler::terminator))return {Status::invalidSequence,node.arguments};
  }else{
   if(node.descriptor>0xffffffu-6)return {Status::invalidAddress,node.descriptor};
   const unsigned source=node.descriptor+6;
   const auto* spec=canonical_fx_code::spec(source);
   if((!spec&&scope==DispatchScope::entireGraph)||(spec&&spec->constructor!=node.constructor))
    return {Status::unsupportedGraph,node.descriptor};
   const auto recipe=descriptor_compiler::constructor(node.constructor);if(!recipe||recipe->count!=node.count)return {Status::invalidSequence,node.descriptor};
   const auto constructor=original(node.descriptor+1),count=original(node.descriptor+3);if(!constructor||!count)return {Status::missingWord,node.descriptor};
   if(*constructor!=Word(node.constructor)||*count<1||node.runtime<1||
      source>=canonical_memory::Owner::end||unsigned(*count)>canonical_memory::Owner::end-source||
      unsigned(node.runtime)>=canonical_memory::Owner::end||
      unsigned(*count)>=canonical_memory::Owner::end-unsigned(node.runtime))
    return {Status::invalidSequence,node.descriptor};
   const auto words=unsigned(*count)+1;
   if(spec?!prepared.add(source,unsigned(node.runtime),words):
           !prepared.reserveUnrecovered(source,unsigned(node.runtime),words))
    return {Status::invalidSequence,node.descriptor};
   //57D81 copies one prefetch word beyond the executable body. Its
   // storage is shared with the next allocation header, not a native opcode.
   for(unsigned word=0;word<unsigned(*count);++word){
    const auto expected=original(source+word),actual=p(unsigned(node.runtime)+word);
    if(!expected||!actual)return {Status::missingWord,source+word};
    if(*expected!=*actual)return {Status::unsupportedGraph,unsigned(node.runtime)+word};
   }
   // Unrecovered ranges are reserved to detect collisions. Only the native
   // dispatcher decides whether the authenticated body can actually run.
  }
  cursor=node.arguments+node.count;
 }
 if(cursor!=end||!manifest.nodes[manifest.nodeCount-1].stop)return {Status::invalidSequence,cursor};
 bindings=prepared;entry=source_bindings::bits(manifest.nodes[0].runtime);return {Status::applied,0,entry};
}
} // namespace virion::ti2::canonical_compiled_fx

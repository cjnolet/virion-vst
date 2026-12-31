#pragma once
#include "ti2_canonical_resources.hpp"
#include "ti2_canonical_resource_release.hpp"

namespace virion::ti2::canonical_cache_resources {
using Registers=canonical_registers::State;
using Status=wave_cache::Status;
namespace wc=wave_cache;
namespace rc=resource_completion;

// P53BDC with both of its maintained contracts: literal CPU register/command
// execution and the executing resource owner's RAM, fixed-source DMA fill and
// issue identity. Coherent canonical allocator/queue words are mandatory.
//
// output owns the resource publication; cpuOutput retains the complete CPU
// append order, including the four actual peripheral commands when DMA arms.
// These are complementary views of one action, not two RAM publications.
// The caller serializes its resource/peripheral publication and admits only
// genuine DMA completion events. Staging never delivers an IRQ or frees the
// queued block merely because the CPU call has returned.
//
// All arguments borrow the same executing bank/heap. Output journals must be
// distinct. Missing words, inconsistent owners/commands, unsupported contexts
// and capacity errors preserve both outputs and the complete input registers.
template<class Read,class Prior,class Journal>
Status release(Registers& registers,const Read& read,const rc::State& manager,
               const Prior& preceding,wc::Plan& output,Journal& cpuOutput)noexcept {
 if(!manager.valid()||registers.y0<1||registers.y1<0)return Status::invalidInput;
 Journal cpu;
 for(std::size_t i=0;i<preceding.size();++i){
  const auto* store=preceding.at(i);
  if(!store||(store->address&0xffffffu)>=canonical_bus::peripheralBegin)return Status::invalidInput;
  if(!cpu.stage(store->address,store->value))return Status::capacity;
 }
 const auto busy=cpu.latest(0x53b0b)?cpu.latest(0x53b0b):read(wc::Space::x,0x53b0b);
 if(!busy||!wc::word(*busy))return Status::missingWord;
 if(rc::address(*busy)!=manager.dma.pendingBlock||(manager.dma.pendingBlock&&!manager.dma.issue))return Status::invalidInput;
 auto returned=registers;
 const auto literal=canonical_release::process(canonical_release::Entry::free53BDC,returned,read,cpu);
 using L=canonical_release::Status;
 if(literal!=L::applied)return literal==L::missingWord?Status::missingWord:literal==L::capacity?Status::capacity:Status::invalidInput;
 wc::Plan next;canonical_resources::FreeRegisters projected;
 const auto planned=canonical_resources::stageReleaseRange(read,manager,unsigned(registers.y1),registers.y0,registers.r[3],preceding,next,projected);
 if(planned!=Status::applied)return planned;
 if(returned.y0!=projected.y0||returned.y1!=projected.y1||returned.r[3]!=projected.r3||returned.r[6]!=projected.r6)return Status::invalidInput;
 unsigned commands=0;
 for(std::size_t i=0;i<cpu.size();++i){
  const auto* store=cpu.at(i);if(!store)return Status::invalidInput;
  const auto at=store->address&0xffffffu;
  if(at>=canonical_bus::peripheralBegin){
   if(commands>=4)return Status::invalidInput;
   const auto& dma=next.manager.dma;
   const std::array<unsigned,4> addresses{{0xffffef,0xffffee,0xffffed,0xffffec}};
   const std::array<rc::Word,4> values{{rc::pointer(dma.source),rc::pointer(dma.pendingBlock+2),dma.counter,rc::pointer(dma.control)}};
   if(store->address!=addresses[commands]||store->value!=values[commands])return Status::invalidInput;
   ++commands;continue;
  }
  const auto expected=wc::detail::read(next.writes,read,wc::Space(store->address>>24),at);
  if(!expected||*expected!=*cpu.latest(store->address))return Status::invalidInput;
 }
 const bool issued=next.manager.dma.issue!=manager.dma.issue;
 if((commands!=0&&commands!=4)||issued!=(commands==4))return Status::invalidInput;
 if(issued&&(next.manager.dma.source!=0x4d||next.manager.dma.counter<0||
             next.manager.dma.destination!=next.manager.dma.pendingBlock+unsigned(next.manager.dma.counter)+3))return Status::invalidInput;
 registers=returned;output=next;cpuOutput=cpu;return Status::applied;
}
} // namespace virion::ti2::canonical_cache_resources

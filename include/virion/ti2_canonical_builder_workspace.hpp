#pragma once
#include "ti2_canonical_activation.hpp"
#include "ti2_canonical_cache_resources.hpp"

namespace virion::ti2::canonical_builder_workspace {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=program_context::Journal;using Status=linked_shrink::Status;
enum class Entry {initialize551CC,reset5520D};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;using Base::r;using Base::q;using Base::get;using Base::put;using Base::wrap;
 Machine(const Read& read,Writes& writes,Registers& registers)noexcept:Base{read,writes,registers}{}
 bool good()const noexcept{return this->status==Status::applied;}
 void allocate(unsigned count)noexcept {
  r.y0=Word(count);if(good())this->status=canonical_allocation::process(canonical_allocation::Entry::high53B23,r,this->original,this->writes);
 }
 void reset()noexcept {
  r.b=0;r.y1=get(0x1f8c);put(0x1f8d,r.y1);r.y1=get(0x1f97);put(0x1f98,r.y1);put(0x1f9b,wave_cache::transfer(r.b));
  r.y1=get(0x54d04);put(0x54d05,r.y1);put(0x54d08,wave_cache::transfer(r.b));r.y1=get(0x54dba);put(0x54dbb,r.y1);
 }
 void range(unsigned first,unsigned current,unsigned end)noexcept {
  r.a=I(r.y1)*q;put(first,r.y1);put(current,r.y1);r.a=wrap(r.a+I(r.y0)*q);put(end,wave_cache::transfer(r.a));
 }
 void initialize()noexcept {
  r.x0=0xc00;put(0x57da3,r.x0);r.a=I(get(0x550a9))*q;r.x0=0x10000;if(!good())return;if(r.a){reset();return;}
  put(0x550a9,r.x0);allocate(128);put(0x57e30,r.y1);
  allocate(4000);range(0x1f8c,0x1f8d,0x1f8e);
  allocate(400);r.a=I(r.y1)*q;put(0x1f97,r.y1);put(0x1f98,r.y1);r.a=wrap(r.a+I(r.y0)*q);r.x0=0;put(0x1f99,wave_cache::transfer(r.a));put(0x1f9b,r.x0);
  allocate(80);r.a=I(r.y1)*q;put(0x54d04,r.y1);put(0x54d05,r.y1);r.a=wrap(r.a+I(r.y0)*q);r.x0=0;put(0x54d06,wave_cache::transfer(r.a));put(0x54d08,r.x0);
  allocate(200);range(0x54dba,0x54dbb,0x54dbc);
 }
};
inline bool valid(const Registers& r)noexcept {
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.n[i]>0xffffffu||r.m[i]>0xffffffu)return false;
 for(auto value:{r.x0,r.x1,r.y0,r.y1})if(!wave_cache::word(value))return false;
 return r.a>=-(I(1)<<55)&&r.a<(I(1)<<55)&&r.b>=-(I(1)<<55)&&r.b<(I(1)<<55);
}
}
// Full original initialization/reset CPU bodies. Every high allocation uses
// the actual canonical free table. Unchecked DEBUG exhaustion rejects; no null
// allocation or successful replacement workspace is manufactured.
template<class Read,class Writes>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 if((entry!=Entry::initialize551CC&&entry!=Entry::reset5520D)||!detail::valid(registers))return Status::invalidInput;
 auto returned=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,returned};if(entry==Entry::initialize551CC)machine.initialize();else machine.reset();if(!machine.good())return machine.status;registers=returned;writes=pending;return Status::applied;
}

enum class ReleasePhase {begin,pool400,pool80,pool200,pool128,done};
struct ReleaseCursor {Registers registers;ReleasePhase phase=ReleasePhase::begin;};
using Commands=dsp_lab::runtime::FixedWriteJournal<Word,unsigned,4>;
struct ReleaseScratch {Journal prefix,cpu;wave_cache::Plan plan;Commands commands;};
struct ReleaseResult {ReleaseCursor cursor;wave_cache::Plan plan;Commands commands;};
// Original P55222 release, published one genuine P53BDC call at a time.
// Output plan and commands are complementary views of one resource action.
// The executing owner must serialize publication and actual peripheral events.
// CPU done leaves genuine queued DMA owners pending; it never admits an IRQ.
template<class Read>wave_cache::Status releaseStep(const Read& read,const resource_completion::State& manager,
 const ReleaseCursor& actual,ReleaseScratch& scratch,ReleaseResult& output)noexcept {
 using S=wave_cache::Status;
 if(!manager.valid()||!detail::valid(actual.registers)||unsigned(actual.phase)>=unsigned(ReleasePhase::done))return S::invalidInput;
 auto next=actual;scratch.prefix.clear();scratch.cpu.clear();scratch.plan.writes.clear();scratch.plan.manager=manager;scratch.commands.clear();
 detail::Machine<Read,Journal> machine{read,scratch.prefix,next.registers};auto& r=next.registers;
 unsigned source=0,count=0;
 switch(actual.phase){
 case ReleasePhase::begin:
  r.a=I(machine.get(0x550a9))*0x1000000;r.x0=0;
  if(!machine.good())return machine.status==Status::missingWord?S::missingWord:S::invalidInput;
  if(!r.a){next.phase=ReleasePhase::done;output={next,scratch.plan,scratch.commands};return S::applied;}
  machine.put(0x550a9,r.x0);source=0x1f8c;count=4000;next.phase=ReleasePhase::pool400;break;
 case ReleasePhase::pool400:source=0x1f97;count=400;next.phase=ReleasePhase::pool80;break;
 case ReleasePhase::pool80:source=0x54d04;count=80;next.phase=ReleasePhase::pool200;break;
 case ReleasePhase::pool200:source=0x54dba;count=200;next.phase=ReleasePhase::pool128;break;
 case ReleasePhase::pool128:source=0x57e30;count=128;next.phase=ReleasePhase::done;break;
 case ReleasePhase::done:return S::invalidInput;
 }
 r.y1=machine.get(source);r.y0=Word(count);
 if(!machine.good())return machine.status==Status::missingWord?S::missingWord:machine.status==Status::capacity?S::capacity:S::invalidInput;
 const auto status=canonical_cache_resources::release(r,read,manager,scratch.prefix,scratch.plan,scratch.cpu);
 if(status!=S::applied)return status;
 for(unsigned i=0;i<scratch.cpu.size();++i){const auto& store=*scratch.cpu.at(i);if((store.address&0xffffffu)>=canonical_bus::peripheralBegin&&!scratch.commands.stage(store.address,store.value))return S::capacity;}
 output={next,scratch.plan,scratch.commands};return S::applied;
}
} // namespace virion::ti2::canonical_builder_workspace

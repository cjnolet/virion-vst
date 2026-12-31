#pragma once
#include "ti2_canonical_source_voice_init.hpp"
#include "ti2_graph_budget.hpp"

namespace virion::ti2::canonical_voice_replay {
using Word=program_context::Word;using I=std::int64_t;using Space=program_context::Space;using Journal=program_context::Journal;
enum class Status {applied,unprepared,missingWord,invalidAddress,capacity,invalidInput,receiverRejected};
struct Result {unsigned callbacks=0;bool suppressed=false;};
template<class IO>Status issue(const IO& io)noexcept {
 using S=canonical_source_init::Status;
 return io.status==S::missingWord?Status::missingWord:io.status==S::invalidAddress?Status::invalidAddress:io.status==S::capacity?Status::capacity:Status::receiverRejected;
}
// P BFB snapshots the shared primary seven-word records into the secondary
// bank, preserving the actual external X/Y alias and retained zero-gate bank.
template<class Read>Status snapshot(const Read& read,Journal& writes)noexcept {
 auto pending=writes;canonical_source_init::detail::IO<Read> io{read,pending};const auto enabled=io.get(Space::y,0x481a4);
 if(io.status!=canonical_source_init::Status::applied)return issue(io);if(!enabled)return Status::applied;
 for(unsigned i=0;i<56;++i){const auto x=io.get(Space::x,0x49951+2*i),y=io.get(Space::y,0x49952+2*i);
  if(!io.put(Space::x,0x499c1+2*i,x)||!io.put(Space::y,0x499c2+2*i,y))return issue(io);}
 writes=pending;return Status::applied;
}
// P C0E secondary service. Read each current record/mode in firmware order;
// a callback can change the queue or a later record's owner/mode immediately.
// Output is canonical RAM, not the firmware's volatile callback registers.
template<class Read>Status service(const canonical_control::Receiver& receiver,const Read& read,Journal& writes,Result& result)noexcept {
 if(!receiver.initialized())return Status::unprepared;
 auto pending=writes;canonical_source_init::detail::IO<Read> io{read,pending};Result next;
 const auto gate=io.get(Space::y,0x48295);if(io.status!=canonical_source_init::Status::applied)return issue(io);
 if(gate>126){result={0,true};return Status::applied;}
 const auto enabled=io.get(Space::y,0x481a4);if(io.status!=canonical_source_init::Status::applied)return issue(io);
 if(!enabled){result={0,true};return Status::applied;}
 const auto owner=io.get(Space::x,0);if(!io.put(Space::y,0x481a3,owner))return issue(io);
 unsigned row=0x499c1;
 for(unsigned i=0;i<16;++i){
  if(row>0xbffff-6)return Status::invalidAddress;
  const auto active=io.get(Space::x,row),partWord=io.get(Space::x,row+2);
  if(io.status!=canonical_source_init::Status::applied)return issue(io);
  const auto selected=io.get(Space::y,0x481a3);if(io.status!=canonical_source_init::Status::applied)return issue(io);
  if(!active||(selected&&selected!=partWord)){row+=7;continue;}
  const unsigned part=program_context::bits(partWord);if(part>0xbffff-0xb1)return Status::invalidAddress;
  const auto mode=io.get(Space::x,part+0xb1);if(io.status!=canonical_source_init::Status::applied)return issue(io);
  if(mode>=0x40000){row+=7;continue;}
  const auto descriptor=io.get(Space::x,row+3),current=io.get(Space::x,row+4),target=io.get(Space::x,row+5),increment=io.get(Space::x,row+6),shift=io.get(Space::y,0x4856b);
  if(io.status!=canonical_source_init::Status::applied)return issue(io);if(shift<0||shift>7)return Status::invalidInput;
  const I candidate=I(current)+I(increment)*(I{1}<<unsigned(shift));const auto updated=Word(increment<0?std::max<I>(target,candidate):std::min<I>(target,candidate));
  if(!io.put(Space::x,row+4,updated)||!io.put(Space::x,row,updated==target?0:0x10000)||!io.put(Space::y,0x481a2,Word(row+1)))return issue(io);
  const auto expanded=program_context::bits(io.get(Space::y,2));if(io.status!=canonical_source_init::Status::applied)return issue(io);
  const auto forwarding=[&](Space space,unsigned at){return io.read(space,at);};
  if(!receiver.receiveDescriptor(program_context::bits(descriptor),updated,part,expanded,forwarding,pending))return issue(io);
  ++next.callbacks;
  const auto returned=io.get(Space::y,0x481a2);if(!io.put(Space::y,0x481a4,returned))return issue(io);
  row=program_context::bits(returned);if(row>0xbffff-6)return Status::invalidAddress;row+=6;
 }
 writes=pending;result=next;return Status::applied;
}
// P5210D/P55267: actual DSP ring observation, never native elapsed CPU time.
template<class Read>Status observe(unsigned originalR7,const Read& read,Journal& writes)noexcept {
 auto pending=writes;canonical_source_init::detail::IO<Read> io{read,pending};
 graph_budget::RingMeter meter{io.get(Space::x,0x55249)};const auto reader=io.get(Space::y,0x55247),bank=io.get(Space::x,0x5524a);
 if(io.status!=canonical_source_init::Status::applied)return issue(io);
 const auto raw=meter.observe(originalR7,reader,bank);if(!raw)return Status::invalidInput;
 const auto input=graph_budget::transfer(*raw*graph_budget::one);
 if(!io.put(Space::x,0x55249,meter.peak55249)||!io.put(Space::y,0x48294,graph_budget::transfer(2048*I(input)-512*graph_budget::one)))return issue(io);
 writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_voice_replay

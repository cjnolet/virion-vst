#pragma once
#include "ti2_program_context.hpp"
#include "ti2_linked_allocation.hpp"
#include "ti2_canonical_control_registers.hpp"
#include "ti2_canonical_note_flush.hpp"
#include "ti2_physical_note_control.hpp"
#include "ti2_note_owner.hpp"

namespace virion::ti2::part_snapshot {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;
enum class Status {applied,missingWord,invalidInput,capacity,allocation,receiver,physicalControl};
// Actual stack remaining after P52044 pops its own return PC, top first.
// The caller supplies hardware DO-stack words too when inside a real DO.
struct Context {
 std::array<Word,15> returnPCs{};unsigned count=0;Word y1=0,y0=0;
 canonical_control::CallbackRegisters callback;
 bool valid()const noexcept {if(!callback.m4||!callback.m5)return false;for(const auto* value:{&callback.r3,&callback.r6,&callback.m0,&callback.m1,&callback.m4,&callback.m5,&callback.m6})if(*value&&!wave_cache::word(**value))return false;if(count>returnPCs.size()||!wave_cache::word(y1)||!wave_cache::word(y0))return false;for(unsigned i=0;i<count;++i)if(!wave_cache::word(returnPCs[i]))return false;return true;}
};
template<class Read,class Writable>class Machine {
public:
 const Read& original;const Writable& writable;const canonical_control::Receiver& receiver;Journal& journal;Status status=Status::applied;
 Word get(Space area,unsigned at)noexcept {
  if(status!=Status::applied)return 0;if(at>0xbffff){status=Status::invalidInput;return 0;}
  auto v=journal.latest(wave_cache::key(area,at));if(!v)v=original(area,at);
  if(!v||!wave_cache::word(*v)){status=Status::missingWord;return 0;}return *v;
 }
 Word x(unsigned at)noexcept{return get(Space::x,at);}
 void put(Space area,unsigned at,Word v)noexcept {
  if(status!=Status::applied)return;if(at>0xbffff){status=Status::invalidInput;return;}
  if(!journal.stage(wave_cache::key(area,at),v))status=Status::capacity;
 }
 void sx(unsigned at,Word v)noexcept{put(Space::x,at,v);}void sy(unsigned at,Word v)noexcept{put(Space::y,at,v);}
 void copy(unsigned source,unsigned target,unsigned count)noexcept {for(unsigned i=0;i<count&&status==Status::applied;++i){const auto v=x(source+i);sx(target+i,v);}}
 unsigned allocate(Word count)noexcept {
  if(status!=Status::applied)return 0;const auto read=[&](unsigned at){return original(Space::x,at);};
  const auto result=canonical_startup::allocateLinked(count,0x1f4e,read,writable,journal);
  if(!result){status=Status::allocation;return 0;}return program_context::bits(*result);
 }
 void control(physical_note_control::Operation operation,unsigned part,const Context& c)noexcept {
  if(status!=Status::applied)return;
  if(physical_note_control::process(operation,{part,program_context::partY(part),c.y1,c.y0},original,journal)!=physical_note_control::Status::applied)status=Status::physicalControl;
 }
 template<class Current>bool receivePending(note_flush::Registers& registers,unsigned descriptor,const Current& current,Journal& writes)noexcept {
  canonical_control::CallbackRegisters callback{registers.r1,registers.r4,registers.r3,registers.r6,registers.m0,registers.m1,
   registers.m4?std::optional<Word>(Word(dsp_lab::sign_extend(*registers.m4,24))):std::nullopt,
   Word(dsp_lab::sign_extend(registers.m5,24)),registers.m6};
  if(descriptor!=0x47bd2){
   if(!receiver.receiveDescriptor(descriptor,registers.y0,callback,0,current,writes))return false;
   registers.r1=callback.r1;registers.r4=callback.r4;return true;
  }
  if(!canonical_control_registers::valid(callback))return false;
  const ti2_control_receivers::ReceiverWord incoming{64,{descriptor,0x535a3,true},registers.y0};
  const auto sustain=[&](const matrix_words::Publication& projected,unsigned r1,unsigned r4,const auto& read,Journal& pending){
   arpeggiator::Registers returned;
   const auto status=note_owner::processKernel(note_owner::Kernel::sustainController,{r1,r4,registers.y1,registers.y0,{}},read,note_owner::Reject{},pending,&returned,0,projected.accumulatorWord.value_or(projected.coordinate));
   if(status!=note_owner::Status::applied)return false;
   registers.r1=returned.part;registers.r4=returned.partY;return true;
  };
  return receiver.receiveSustain(incoming,registers.r1,0,current,writes,sustain);
 }
 unsigned run(unsigned descriptor,const Context& c)noexcept {
  const auto selected=x(0x54132);sx(0x561eb,selected);
  unsigned part=program_context::bits(x(descriptor+0x3e)),partY=program_context::partY(part);
  if(status!=Status::applied)return 0;
  if(part<0x40||part>0xbffff-0x2d2){status=Status::invalidInput;return 0;}
  sx(0x52032,Word(c.count));sx(0x52033,Word(0x52034+c.count));for(unsigned i=0;i<c.count;++i)sx(0x52034+i,c.returnPCs[i]);
  // Compose the same redirectable P51AA9 owner used by live control dispatch.
  if(!c.callback.m4||!c.callback.m5){status=Status::invalidInput;return 0;}
  note_flush::Registers registers;registers.r1=part;registers.r4=partY;registers.y1=c.y1;registers.y0=c.y0;
  registers.m4=program_context::bits(*c.callback.m4);registers.m5=program_context::bits(*c.callback.m5);
  registers.r3=c.callback.r3;registers.r6=c.callback.r6;registers.m0=c.callback.m0;registers.m1=c.callback.m1;registers.m6=c.callback.m6;
  const auto callback=[&](auto& actual,unsigned pendingDescriptor,const auto& current,Journal& writes){return receivePending(actual,pendingDescriptor,current,writes);};
  const auto flushed=note_flush::process(registers,original,journal,callback);
  if(flushed!=note_flush::Status::applied){status=flushed==note_flush::Status::receiver?Status::receiver:flushed==note_flush::Status::capacity?Status::capacity:flushed==note_flush::Status::missingWord?Status::missingWord:Status::invalidInput;return 0;}
  part=registers.r1;partY=registers.r4;
  const auto saved=x(0x561eb);sx(0x54132,saved);
  const auto mode=x(part+0x95),hold=get(Space::y,partY+0x99);if(mode&&hold)control(physical_note_control::Operation::modeOff,part,c);
  if(get(Space::y,partY+0x118)==0x50000)control(physical_note_control::Operation::scanHold,part,c);
  const unsigned pattern=allocate(0xe2);sy(0x34,Word(pattern));const auto patternPartY=program_context::bits(get(Space::y,0));const auto source=program_context::bits(get(Space::y,patternPartY+0x9e));copy(source,pattern,0xe2);
  const unsigned allocation=allocate(0x2d2);copy(part-0x40,allocation,0x2d2);part=allocation+0x40;partY=program_context::partY(part);
  sx(0,Word(part));sy(0,Word(partY));sx(0x1f76,Word(part));const auto retainedPattern=get(Space::y,0x34);sx(part+0x9d,retainedPattern);sy(partY+0x9e,retainedPattern);
  const auto identity=x(0x1f3a);const auto table=std::int64_t(identity)-0x100000+0x48469;
  if(status!=Status::applied)return 0;
  if(table<0||table>0xbffff){status=Status::invalidInput;return 0;}
  const auto current=x(0x54132);sx(part+0x126,current);const auto prior=x(unsigned(table));sx(unsigned(table),Word(part));
  const auto selectedPart=get(Space::y,0x48468),held=x(0x4994e);sy(0x48468,selectedPart==prior?Word(part):selectedPart);sx(0x4994e,held==prior?Word(part):held);sx(part+0x118,0);
  control(physical_note_control::Operation::resetKeys,part,c);
  for(unsigned offset:{0x58u,0x4au,0x4fu,0x50u,0x6cu,0x6du,0x6eu,0x6fu,0x87u,0x88u,0x89u,0x8au,0x8fu})sx(part+offset,0);
  for(unsigned offset:{0x4fu,0x50u,0x64u,0x7fu,0x8fu})sy(partY+offset,0);
  sy(partY+0x6f,Word(part));sy(partY+0x8a,Word(part));for(unsigned offset:{0x2eu,0x2fu,0x30u,0x31u})sy(partY+offset,-8388608);
  for(unsigned offset:{0x39u,0x3au,0x3bu,0x3cu,0x3fu,0x40u,0x41u,0x42u,0x35u,0x36u}){sx(part+offset,0);sy(partY+offset,0);}
  return part;
 }
};
// Full P561EC, including pending CB4 receivers and both physical-note branches.
// Failure leaves both the input journal and returned R1 unchanged.
template<class Read,class Writable>Status process(unsigned descriptor,const Context& context,const canonical_control::Receiver& receiver,const Read& read,const Writable& writable,Journal& writes,unsigned& actualR1)noexcept {
 if(descriptor>0xbffff-0x3e||!context.valid())return Status::invalidInput;
 auto pending=writes;Machine<Read,Writable> machine{read,writable,receiver,pending};const unsigned part=machine.run(descriptor,context);
 if(machine.status==Status::applied){writes=pending;actualR1=part;}return machine.status;
}
} // namespace virion::ti2::part_snapshot

#pragma once
#include <virion/ti2_canonical_held_note.hpp>
#include <virion/ti2_canonical_note_input.hpp>
#include <virion/ti2_canonical_program_note.hpp>
#include <virion/ti2_canonical_midi_output.hpp>
#include <utility>
#include <type_traits>
#include <virion/ti2_canonical_midi_controls.hpp>
#include <virion/ti2_canonical_program_messages.hpp>
#include <virion/ti2_canonical_system_values.hpp>
#include <virion/ti2_canonical_key_scale.hpp>

namespace virion::ti2::midi_router {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Registers=canonical_registers::State;using Journal=program_context::Journal;
constexpr I unit=I{1}<<24;
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedAddressing,downstreamRejected,budgetExceeded,missingContext};
enum class Entry:unsigned {queued52CAD=0x52cad,mirror5231D=0x5231d};
// The transmit-control word is actual caller-owned C2 state. It is the same
// explicit formatter result used by send(); absence is never replaced by zero.
// The remaining added fields describe the latest native note entry and totals.
struct State {Registers registers{};std::optional<Word> transmitControl{};canonical_note_input::Result noteInput{};unsigned noteCalls=0;canonical_registers::ReturnStack noteEntryStack{};std::optional<unsigned>noteEntryLoopAddress{};unsigned noteEntry=0;bool noteEntryStackKnown=false;canonical_program_note::Result programNote{};unsigned programNoteCalls=0;canonical_program_messages::Result programMessage{};unsigned programMessageCalls=0,controlCalls=0,protocolResetCalls=0;canonical_registers::ReturnStack handlerEntryStack{};std::optional<unsigned>handlerEntryLoopAddress{};unsigned handlerEntry=0;bool handlerEntryStackKnown=false;};
using ReturnStack=canonical_registers::ReturnStack;
namespace detail {
inline bool valid(const Registers& r)noexcept {
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.n[i]>0xffffffu||r.m[i]>0xffffffu)return false;
 for(auto v:{r.x0,r.x1,r.y0,r.y1})if(!wave_cache::word(v))return false;
 return r.a>=-(I{1}<<55)&&r.a<(I{1}<<55)&&r.b>=-(I{1}<<55)&&r.b<(I{1}<<55);
}
struct MissingProgram {std::optional<Word>operator()(unsigned)const noexcept{return {};}};
struct ProgramReceivers {
 template<class Read,class Writes>canonical_program_messages::Status operator()(unsigned entry,Registers&r,const Read&read,Writes&writes,const ReturnStack*stack,std::optional<unsigned>la)noexcept {
  using S=canonical_program_messages::Status;
  if(entry==0x519b2){const auto status=canonical_frame_service::process(entry,r,read,writes);using C=canonical_frame_service::Status;return status==C::applied?S::applied:status==C::missingWord?S::missingWord:status==C::capacity?S::capacity:status==C::invalidAddress?S::invalidAddress:S::invalidInput;}
  if(canonical_system_values::supports(entry)){const auto status=canonical_system_values::process(canonical_system_values::Entry(entry),r,read,writes);using C=canonical_system_values::Status;return status==C::applied?S::applied:status==C::missingWord?S::missingWord:status==C::capacity?S::capacity:status==C::invalidAddress?S::invalidAddress:status==C::invalidInput?S::invalidInput:S::unsupportedCall;}
  if(entry==0x53319){const auto status=canonical_key_scale::process(canonical_key_scale::Entry::control53319,r,read,writes);using C=canonical_key_scale::Status;return status==C::applied?S::applied:status==C::missingWord?S::missingWord:status==C::capacity?S::capacity:status==C::invalidAddress?S::invalidAddress:status==C::unsupportedAddressing?S::unsupportedAddressing:status==C::budgetExceeded?S::budgetExceeded:S::invalidInput;}
  return canonical_receiver_services::supports(entry)&&canonical_receiver_services::ReceiverCalls{}(entry,r,read,writes,stack,la)?S::applied:S::unsupportedCall;
 }
};
template<class Read,class Calls,class ProgramRead=MissingProgram>class Router final {
public:
 Router(const Read& read,Calls& calls,Journal& writes,State& state,const ReturnStack*stack,std::optional<unsigned>la,unsigned noteBudget,const ProgramRead*program=nullptr)noexcept:read_(read),calls_(calls),writes_(writes),state_(state),q(state.registers),loopAddress_(la),noteBudget_(noteBudget),program_(program){if(stack){reached_=*stack;stackKnown_=true;}}
 Status status=Status::applied;
 Word get(Space area,unsigned at)noexcept {
  if(status!=Status::applied)return 0;if(at>0xbffffu){status=Status::invalidAddress;return 0;}
  const auto key=wave_cache::key(area,at);auto v=writes_.latest(key);if(!v)v=read_(area,at);
  if(!v||!wave_cache::word(*v)){status=Status::missingWord;return 0;}return *v;
 }
 Word x(unsigned at)noexcept{return get(Space::x,at);}Word y(unsigned at)noexcept{return get(Space::y,at);}
 void put(unsigned at,Word v)noexcept {
  if(status!=Status::applied)return;if(at>0xbffffu){status=Status::invalidAddress;return;}
  if(!writes_.stage(wave_cache::key(Space::x,at),v))status=Status::capacity;
 }
 unsigned advance(unsigned r,unsigned count)noexcept {
  if(status!=Status::applied)return 0;
  const auto next=dsp_lab::runtime::advanceDsp56300Address24(q.r[r],count,q.m[r],dsp_lab::runtime::AddressDirection::add);
  if(!next){status=Status::unsupportedAddressing;return 0;}return *next;
 }
 template<class Function>bool within(unsigned returned,Function&&function)noexcept {
  if(status!=Status::applied)return false;if(!stackKnown_)return function();if(reached_.size==63){status=Status::invalidInput;return false;}for(unsigned i=reached_.size;i>0;--i)reached_.top[i]=reached_.top[i-1];reached_.top[0]=returned;++reached_.size;const bool applied=function();--reached_.size;for(unsigned i=0;i<reached_.size;++i)reached_.top[i]=reached_.top[i+1];return applied;
 }
 bool call(unsigned entry,unsigned returned)noexcept{return within(returned,[&](){return invoke(entry);});}
 bool controller(unsigned entry)noexcept {
  if constexpr(std::is_same_v<ProgramRead,MissingProgram>){status=Status::missingWord;return false;}
  else {
   if(!program_){status=Status::missingWord;return false;}
   const auto nativeRead=[&](Space space,unsigned at)->std::optional<Word>{if(space==Space::x&&at==0xffffc2)return state_.transmitControl;return read_(space,at);};
   if(entry==0x519ba||entry==0x519ce||entry==0x519d6||entry==0x519d9){
    const auto applied=canonical_midi_controls::process(canonical_midi_controls::Entry(entry),q,nativeRead,*program_,writes_,stackKnown_?&reached_:nullptr,loopAddress_);using S=canonical_midi_controls::Status;
    if(applied!=S::applied){status=applied==S::missingWord?Status::missingWord:applied==S::capacity?Status::capacity:applied==S::invalidAddress?Status::invalidAddress:applied==S::missingStack?Status::missingContext:Status::downstreamRejected;return false;}++state_.controlCalls;
   }else{
    ProgramReceivers receivers;canonical_program_messages::Result output;
    const auto applied=canonical_program_messages::process(canonical_program_messages::Entry(entry),q,nativeRead,*program_,writes_,receivers,output,stackKnown_?&reached_:nullptr,loopAddress_,noteBudget_);using S=canonical_program_messages::Status;
    if(applied!=S::applied){status=applied==S::missingWord?Status::missingWord:applied==S::capacity?Status::capacity:applied==S::invalidAddress?Status::invalidAddress:applied==S::unsupportedAddressing?Status::unsupportedAddressing:applied==S::budgetExceeded?Status::budgetExceeded:Status::downstreamRejected;return false;}
    ++state_.programMessageCalls;auto&total=state_.programMessage;total.receivers+=output.receivers;total.created+=output.created;total.retargeted+=output.retargeted;total.controllerState+=output.controllerState;
   }
   state_.handlerEntry=entry;state_.handlerEntryStack=reached_;state_.handlerEntryStackKnown=stackKnown_;state_.handlerEntryLoopAddress=loopAddress_;if(const auto control=writes_.latest(0xffffc2))state_.transmitControl=*control;return true;
  }
 }
 bool invoke(unsigned entry)noexcept {
  if(status!=Status::applied)return false;
  const auto read=[&](Space area,unsigned at)->std::optional<Word>{const auto v=get(area,at);return status==Status::applied?std::optional<Word>{v}:std::nullopt;};
  if(entry>0xbffffu){status=Status::invalidAddress;return false;}
  if(entry==0x53337||entry==0x53548){
   const auto nativeRead=[&](Space s,unsigned at)->std::optional<Word>{if(s==Space::x&&at==0xffffc2)return state_.transmitControl;return read_(s,at);};
   canonical_note_input::Result out;const auto applied=canonical_note_input::process(canonical_note_input::Entry(entry),q,nativeRead,writes_,out,noteBudget_,stackKnown_?&reached_:nullptr,loopAddress_);using S=canonical_note_input::Status;
   if(applied!=S::applied){status=applied==S::missingWord?Status::missingWord:applied==S::capacity?Status::capacity:applied==S::invalidAddress?Status::invalidAddress:applied==S::unsupportedAddressing?Status::unsupportedAddressing:applied==S::missingContext?Status::missingContext:applied==S::budgetExceeded?Status::budgetExceeded:applied==S::invalidInput?Status::invalidInput:Status::downstreamRejected;return false;}
   state_.noteEntryStack=reached_;state_.noteEntryStackKnown=stackKnown_;state_.noteEntryLoopAddress=loopAddress_;state_.noteEntry=entry;++state_.noteCalls;auto& total=state_.noteInput;total.rangeRejected+=out.rangeRejected;total.specialCalls+=out.specialCalls;auto& notes=total.notes;const auto& n=out.notes;notes.pulses+=n.pulses;notes.noteOns+=n.noteOns;notes.noteOffs+=n.noteOffs;notes.programs+=n.programs;notes.echoes+=n.echoes;notes.released.releases+=n.released.releases;notes.released.transients+=n.released.transients;notes.released.queued=notes.released.queued||n.released.queued;notes.released.physical=notes.released.physical||n.released.physical;
   if(n.noteOns){notes.onset.entry=n.onset.entry;notes.onset.entryStack=n.onset.entryStack;notes.onset.entryStackKnown=n.onset.entryStackKnown;notes.onset.entryLoopAddress=n.onset.entryLoopAddress;}notes.onset.allocations+=n.onset.allocations;notes.onset.initialized+=n.onset.initialized;notes.onset.queued+=n.onset.queued;notes.onset.skippedAllocations+=n.onset.skippedAllocations;if(const auto control=writes_.latest(0xffffc2))state_.transmitControl=*control;
  }else if(entry==0x547da||entry==0x5483d){
   const auto nativeRead=[&](Space s,unsigned at)->std::optional<Word>{if(s==Space::x&&at==0xffffc2)return state_.transmitControl;return read_(s,at);};
   canonical_program_note::Result out;const auto applied=canonical_program_note::process(canonical_program_note::Entry(entry),q,nativeRead,writes_,out,noteBudget_);using S=canonical_program_note::Status;
   if(applied!=S::applied){status=applied==S::missingWord?Status::missingWord:applied==S::capacity?Status::capacity:applied==S::invalidAddress?Status::invalidAddress:applied==S::unsupportedAddressing?Status::unsupportedAddressing:applied==S::budgetExceeded?Status::budgetExceeded:Status::invalidInput;return false;}
   ++state_.programNoteCalls;auto& total=state_.programNote;total.created+=out.created;total.retargeted+=out.retargeted;total.released+=out.released;total.retained+=out.retained;total.restored+=out.restored;total.removed+=out.removed;total.queued=total.queued||out.queued;if(const auto control=writes_.latest(0xffffc2))state_.transmitControl=*control;
  }else if(entry==0x19b){
   const auto applied=canonical_frame_service::process(entry,q,read_,writes_);using S=canonical_frame_service::Status;
   if(applied!=S::applied){status=applied==S::missingWord?Status::missingWord:applied==S::capacity?Status::capacity:applied==S::invalidAddress?Status::invalidAddress:Status::downstreamRejected;return false;}
   ++state_.protocolResetCalls;state_.handlerEntry=entry;state_.handlerEntryStack=reached_;state_.handlerEntryStackKnown=stackKnown_;state_.handlerEntryLoopAddress=loopAddress_;
  }else if(entry==0x519ba||entry==0x519ce||entry==0x519d6||entry==0x519d9||entry==0x54ff0||entry==0x55991||entry==0x55aa5){if(!controller(entry))return false;}else{
   bool accepted;
   if constexpr(std::is_invocable_v<Calls&,unsigned,State&,const decltype(read)&,Journal&,const ReturnStack*,std::optional<unsigned>>){
    if(!stackKnown_||!loopAddress_){status=Status::missingContext;return false;}
    accepted=calls_(entry,state_,read,writes_,&reached_,loopAddress_);
   }else accepted=calls_(entry,state_,read,writes_);
   if(!accepted){if(status==Status::applied)status=Status::downstreamRejected;return false;}
  }
  if(!valid(q)||(state_.transmitControl&&!wave_cache::word(*state_.transmitControl))){status=Status::invalidInput;return false;}
  for(unsigned r:{0u,1u,4u})if((q.m[r]&0xffffu)!=0xffffu){status=Status::unsupportedAddressing;return false;}return status==Status::applied;
 }
 bool send()noexcept {
  if(status!=Status::applied)return false;
  midi_output::Context context;context.m0=arpeggiator::store(q.m[0]);context.m1=arpeggiator::store(q.m[1]);context.transmitControl=state_.transmitControl;
  const auto read=[&](Space area,unsigned at)->std::optional<Word>{const auto v=get(area,at);return status==Status::applied?std::optional<Word>{v}:std::nullopt;};
  midi_output::Result out;const auto sent=midi_output::send(wave_cache::transfer(q.b),q.y1,q.y0,context,read,writes_,out);
  if(sent!=note_owner::Status::applied){if(status==Status::applied)status=sent==note_owner::Status::capacity?Status::capacity:sent==note_owner::Status::missingWord?Status::missingWord:Status::invalidInput;return false;}
  q.r[0]=out.r0;q.m[0]=arpeggiator::bits(*out.context.m0);q.a=I(out.a1)*unit;q.b=I(out.b1)*unit;q.x1=out.b1;
  q.y1=out.y1;q.y0=out.y0;state_.transmitControl=out.context.transmitControl;return true;
 }
 bool runMirror(unsigned budget)noexcept {remaining_=budget;return mirror(budget);}
 bool run(unsigned budget)noexcept {
  remaining_=budget;
  q.r[1]=arpeggiator::bits(y(0x48468));const auto forced=y(0x48467);q.a=I(y(0x48466))*unit;
  q.x1=x(q.r[1]+0x116);if(!forced)q.a=I(q.x1)*unit;q.x1=wave_cache::transfer(q.a);
  if(status!=Status::applied)return false;
  if(!forced){q.a=I(x(0x48354))*unit;if(status!=Status::applied)return false;if(q.a)return retained(budget);}
  constexpr I noteOn=-I(0x700000)*unit;q.x0=-0x700000;
  if(q.b<=noteOn){
   const auto original=held_note::process(q.b<noteOn,q,read_,writes_);
   if(original!=held_note::Status::applied){status=original==held_note::Status::capacity?Status::capacity:original==held_note::Status::missingWord?Status::missingWord:original==held_note::Status::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return false;}
  }
  q.b+=I(q.x1)*unit;if(!send())return false;q.a=I(x(0x48353))*unit;
  return status==Status::applied&&(!q.a||mirror(budget));
 }
 // P54FA5 saves the encoded event, selects the actual incoming-message
 // handler (including note-on velocity zero), and restores the event scratch.
 bool receive()noexcept {
  put(0x482c4,wave_cache::transfer(q.b));
  q.b=I(arpeggiator::bits(wave_cache::transfer(q.b))>>1)*unit;
  put(0x482bb,q.y1);put(0x482bc,q.y0);q.x1=wave_cache::transfer(q.b);q.b=I(q.y0)*unit;
  q.a=I(0x54f96)*unit+32*I(q.x1);const bool zero=q.b==0;q.x0=0x54f9f;q.a=I(wave_cache::transfer(q.a))*unit;
  const bool noteOnZero=zero&&q.a==I(q.x0)*unit;q.x0=y(0x16);if(noteOnZero)q.a-=I(q.x0)*unit;
  q.r[2]=arpeggiator::bits(wave_cache::transfer(q.a));q.b=I(arpeggiator::bits(x(0x482c4))&0xf0000u)*unit;
  q.b=dsp_lab::runtime::detail::floorShiftI64<16>(q.b);put(0x54ec5,q.y1);put(0x54ec6,q.y0);
  q.r[5]=arpeggiator::bits(x(q.r[2]));if(!within(0x54fc4,[&](){return messagePrograms();}))return false;
  q.b=I(x(0x482c4))*unit;q.y1=x(0x482bb);q.y0=x(0x482bc);return status==Status::applied;
 }
 bool spend()noexcept {if(!remaining_){status=Status::budgetExceeded;return false;}--remaining_;return true;}
 bool partY()noexcept {
  q.n[4]=0x169;q.r[4]=q.r[1];q.b=I(q.r[1])*unit;q.r[4]=advance(4,q.n[4]);if(q.b<I(0x4000)*unit)q.r[4]=q.r[1];return status==Status::applied;
 }
 // Actual P102 descriptor iteration, including loaded-bank alias selection.
 bool nextProgram()noexcept {
  q.b=I(q.r[1])*unit;q.x0=x(0x54131);q.a=I(x(q.r[1]+1))*unit;if(!q.b)q.a=I(q.x0)*unit;q.x1=x(0x54133);
  if(!q.a)return status==Status::applied;put(0x54132,wave_cache::transfer(q.a));const bool loaded=q.a==I(q.x1)*unit;q.x0=0x1f38;if(loaded)q.a=I(q.x0)*unit;q.r[1]=arpeggiator::bits(wave_cache::transfer(q.a));return status==Status::applied;
 }
 // Actual P54F3C message fan-out. The actual R5 handler remains explicit.
 bool messagePrograms()noexcept {
  put(0x54136,wave_cache::transfer(q.b));put(0x54eca,arpeggiator::store(q.r[5]));q.x0=0;put(0x54137,0);q.r[1]=0;
  while(status==Status::applied){
   if(!spend()||!nextProgram())return false;q.x1=x(0x54136);if(!q.a)return status==Status::applied;
   q.b=I(x(q.r[1]+2))*unit;if(q.b!=I(q.x1)*unit)continue;
   if(!call(q.r[5],0x54f4c))return false;q.a=I(x(0x54137))*unit;q.r[1]=arpeggiator::bits(x(0x54132));if(q.a)return status==Status::applied;
   q.y1=x(0x54ec5);q.y0=x(0x54ec6);q.r[5]=arpeggiator::bits(x(0x54eca));
  }
  return false;
 }
 bool selectPartProgram()noexcept {
  q.a=I(x(q.r[1]+0x126))*unit;q.r[1]=arpeggiator::bits(wave_cache::transfer(q.a));if(!q.a)return status==Status::applied;
  q.a=I(q.r[1])*unit;q.x0=0x1f38;q.x1=x(0x54133);
  if(q.r[1]==0x1f38)put(0x54132,q.x1);
  else {put(0x54132,arpeggiator::store(q.r[1]));q.r[2]=unsigned(q.x0);if(q.a==I(q.x1)*unit)q.r[1]=q.r[2];}
  q.x0=x(q.r[1]+2);put(0x54136,q.x0);return status==Status::applied;
 }
 bool restorePart()noexcept {
  q.r[1]=arpeggiator::bits(x(q.r[1]+0x3e));if(!partY())return false;
  put(0,arpeggiator::store(q.r[1]));if(!writes_.stage(wave_cache::key(Space::y,0),arpeggiator::store(q.r[4])))status=Status::capacity;return status==Status::applied;
 }
 // P5605B's real per-descriptor continuation and restored-part publication.
 // resume requests its original tail back to52342, without recursive calls.
 bool dispatchPart(bool& resume)noexcept {
  q.x0=0;put(0x54137,0);put(0x482e6,arpeggiator::store(q.r[1]));if(!call(q.r[2],0x56061))return false;
  q.b=I(x(0x54137))*unit;q.r[1]=arpeggiator::bits(x(0x482e6));
  if(!q.b){
   if(!selectPartProgram())return false;
   while(status==Status::applied){
    if(!spend()||!nextProgram())return false;q.x1=x(0x54136);
    if(!q.a){if(!restorePart())return false;break;}
    q.b=I(x(q.r[1]+2))*unit;if(q.b!=I(q.x1)*unit)continue;
    if(!restorePart())return false;q.r[2]=arpeggiator::bits(x(0x482c3));q.y0=x(0x482bc);q.a=I(q.y0)*unit;q.y1=x(0x482bb);
    put(1,arpeggiator::store(q.r[1]));if(!writes_.stage(wave_cache::key(Space::y,1),arpeggiator::store(q.r[4]))){status=Status::capacity;return false;}
    if(!call(q.r[2],0x56078))return false;q.r[1]=arpeggiator::bits(x(0x54132));
   }
  }
  q.b=I(y(0x48467))*unit;if(q.b){resume=false;return status==Status::applied;}
  q.b=I(x(0x482c6))*unit;q.r[4]=arpeggiator::bits(y(1));
  if(q.b){resume=true;return status==Status::applied;}
  q.b=I(y(q.r[4]+0x116))*unit;resume=q.b==0;return status==Status::applied;
 }
 bool scanMirror()noexcept {
  while(status==Status::applied){
   q.r[0]=arpeggiator::bits(x(0x482c5));q.a=I(q.r[0])*unit;if(status!=Status::applied)return false;
   if(q.r[0]==0x48479)return true;if(!spend())return false;
   q.r[1]=arpeggiator::bits(x(q.r[0]));q.r[0]=advance(0,1);put(0x482c5,arpeggiator::store(q.r[0]));q.a=I(x(0x482c4))*unit;q.x0=x(q.r[1]+0x116);
   if(q.a!=I(q.x0)*unit)continue;
   q.y1=x(0x482bb);q.y0=x(0x482bc);q.a=I(q.y0)*unit;q.r[2]=arpeggiator::bits(x(0x482c3));bool resume=false;
   if(!partY()||!dispatchPart(resume))return false;if(!resume)return true;
  }
  return false;
 }
 // P5231D..52365, including the actual M6 save/restore and part-table scan.
 bool mirror(unsigned)noexcept {
  if(q.m[0]!=0xffffffu){status=Status::unsupportedAddressing;return false;}
  const auto key=wave_cache::key(Space::y,0xe);
  if(!writes_.stage(key,arpeggiator::store(q.m[6]))){status=Status::capacity;return false;}
  q.m[6]=q.m[0];q.a=I(arpeggiator::store(q.m[6]))*unit;if(!within(0x52325,[&](){return receive();}))return false;
  q.m[6]=arpeggiator::bits(y(0xe));q.n[6]=2;put(0x482bb,q.y1);put(0x482bc,q.y0);
  q.b=I(arpeggiator::bits(wave_cache::transfer(q.b))>>1)*unit;q.x1=wave_cache::transfer(q.b);
  q.b=I((arpeggiator::bits(wave_cache::transfer(q.b))&0x78000u)<<1)*unit;q.x0=0;put(0x482c4,wave_cache::transfer(q.b));
  q.a=I(0x482c2)*unit+32*I(q.x1);q.x0=0x48469;q.r[2]=arpeggiator::bits(wave_cache::transfer(q.a));q.b=0;
  put(0x482c5,q.x0);put(0x482c6,0);q.r[2]=arpeggiator::bits(y(q.r[2]));q.b=I(y(0x48467))*unit;put(0x482c3,arpeggiator::store(q.r[2]));
  if(status!=Status::applied)return false;
  if(q.b){
   q.r[0]=0x48469;q.x0=y(0x48466);q.b=I(x(0x482c4))*unit;if(q.b!=I(q.x0)*unit)return status==Status::applied;
   q.a=I(q.y0)*unit;q.r[1]=arpeggiator::bits(x(q.r[0]));bool resume=false;if(!partY()||!dispatchPart(resume))return false;if(!resume)return true;
  }
  return scanMirror();
 }
 bool retained(unsigned)noexcept {
  constexpr I noteOn=-I(0x700000)*unit;q.x0=-0x700000;q.a=I(x(0x48355))*unit;
  if(q.b>noteOn)q.a=0;q.a+=I(q.y1)*unit;if(q.a<0)q.a=0;q.y1=wave_cache::transfer(q.a);
  put(0x482c7,wave_cache::transfer(q.b));put(0x482bb,q.y1);put(0x482bc,q.y0);
  // LSR B operates on the unsigned24 B1 and clears the fractional word.
  q.b=I(arpeggiator::bits(wave_cache::transfer(q.b))>>1)*unit;q.x1=wave_cache::transfer(q.b);
  q.a=I(0x482c2)*unit+32*I(q.x1);q.x0=0x48469;q.r[2]=arpeggiator::bits(wave_cache::transfer(q.a));put(0x482c5,q.x0);
  q.r[2]=arpeggiator::bits(y(q.r[2]));put(0x482c3,arpeggiator::store(q.r[2]));
  while(status==Status::applied){
   q.r[0]=arpeggiator::bits(x(0x482c5));q.a=I(q.r[0])*unit;if(status!=Status::applied)return false;
   if(q.r[0]==0x48479)return true;
   if(!spend())return false;
   q.r[1]=arpeggiator::bits(x(q.r[0]));q.r[0]=advance(0,1);put(0x482c5,arpeggiator::store(q.r[0]));
   // P1D6 always executes its AGU update before the low-part conditional move.
   partY();
   q.a=I(x(q.r[1]+0x113))*unit;q.y1=x(0x482bb);
   if(status!=Status::applied)return false;
   bool external=q.a!=0;
   if(external){
    q.b=I(x(0x482c7))*unit;q.x0=-0x700000;q.y0=x(0x482bc);
    if(q.b<=noteOn){
     q.a=I(x(q.r[1]+0x11a))*unit;q.b=I(y(q.r[4]+0x11a))*unit;const I pitch=I(q.y1)*unit;
     external=q.b>=q.a?(pitch>=q.a&&pitch<=q.b):(pitch>=q.a||pitch<=q.b);
     if(external){q.a=dsp_lab::runtime::detail::floorShiftI64<1>(I(y(q.r[4]-9))*unit)+pitch;if(q.a<0)q.a=0;q.b=I(x(0x482c7))*unit;q.y1=wave_cache::transfer(q.a);}
    }
    if(external){
     q.b=I(x(0x482c7))*unit;q.a=I(q.y1)*unit;q.x0=-0x500000;
     if(q.b==-I(0x500000)*unit&&q.a==I(0x400000)*unit){q.a=I(x(q.r[1]+0x119))*unit;const bool zero=q.a==0;q.a=I(q.y0)*unit;if(zero)q.a=0;q.y0=wave_cache::transfer(q.a);}
     q.x0=x(q.r[1]+0x116);q.b+=I(q.x0)*unit;if(!send())return false;
    }
   }
   q.a=I(x(0x48353))*unit;q.r[2]=arpeggiator::bits(x(0x482c3));
   if(!q.a)continue;q.a=I(y(q.r[4]+0x113))*unit;q.y0=x(0x482bc);if(!q.a)continue;
   q.a=I(q.y0)*unit;q.y1=x(0x482bb);if(!call(q.r[2],0x52d38))return false;
  }
  return false;
 }
private:
 const Read& read_;Calls& calls_;Journal& writes_;State& state_;Registers& q;unsigned remaining_=0;ReturnStack reached_{};bool stackKnown_=false;std::optional<unsigned>loopAddress_;unsigned noteBudget_=4096;const ProgramRead*program_=nullptr;
};
} // namespace detail
// Native P52CAD,5231D,54FA5,54F3C and5605B routing composition. The actual
// 53337/53548 part-note and 547DA/5483D program-note targets always use their
// built-in native owners, including failures. Native controller/program and19B
// handlers also cannot escape to Calls; controller code is an explicit separate
// dependency. Other R5/R2 handlers remain explicit
// allocation-free native value policies in this same journal. Missing work
// rejects atomically. Entry B is signed24 protocol status with zero fraction.
// Optional actual SSH/LA propagate through the real fixed call boundaries;
// copied status and serial/timer/IRQ scheduling remain caller-owned. Descriptor
// and native-note loop budgets are separate and are not elapsed CPU time.
template<class Read,class Calls>Status process(Entry entry,State& state,const Read& read,Journal& writes,
                                               Calls& calls,unsigned retainedVisitBudget,const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualLoopAddress=std::nullopt,unsigned noteVisitBudget=4096)noexcept {
 if((entry!=Entry::queued52CAD&&entry!=Entry::mirror5231D)||(actualEntryStack&&!actualEntryStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return Status::invalidInput;
 if(!detail::valid(state.registers)||state.registers.b%unit||(state.transmitControl&&!wave_cache::word(*state.transmitControl)))return Status::invalidInput;
 for(unsigned r:{0u,1u,4u})if((state.registers.m[r]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
 auto next=state;auto pending=writes;auto downstream=calls;detail::Router<Read,Calls> router(read,downstream,pending,next,actualEntryStack,actualLoopAddress,noteVisitBudget);
 if(!(entry==Entry::queued52CAD?router.run(retainedVisitBudget):router.runMirror(retainedVisitBudget)))return router.status;
 state=next;writes=pending;calls=std::move(downstream);return Status::applied;
}
// Actual P-code is a separate explicit dependency. Known native handlers never
// escape to the external policy, including when code/state/context is missing.
template<class Read,class ProgramRead,class Calls>Status process(Entry entry,State&state,const Read&read,const ProgramRead&program,Journal&writes,Calls&calls,unsigned retainedVisitBudget,const ReturnStack*stack=nullptr,std::optional<unsigned>la=std::nullopt,unsigned noteVisitBudget=4096)noexcept {
 if((entry!=Entry::queued52CAD&&entry!=Entry::mirror5231D)||(stack&&!stack->valid())||(la&&*la>0xffffffu))return Status::invalidInput;
 if(!detail::valid(state.registers)||state.registers.b%unit||(state.transmitControl&&!wave_cache::word(*state.transmitControl)))return Status::invalidInput;
 for(unsigned r:{0u,1u,4u})if((state.registers.m[r]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
 auto next=state;auto pending=writes;auto downstream=calls;detail::Router<Read,Calls,ProgramRead>router(read,downstream,pending,next,stack,la,noteVisitBudget,&program);
 if(!(entry==Entry::queued52CAD?router.run(retainedVisitBudget):router.runMirror(retainedVisitBudget)))return router.status;
 state=next;writes=pending;calls=std::move(downstream);return Status::applied;
}
template<class Read,class Calls>Status process(State& state,const Read& read,Journal& writes,Calls& calls,unsigned retainedVisitBudget,const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualLoopAddress=std::nullopt,unsigned noteVisitBudget=4096)noexcept {
 return process(Entry::queued52CAD,state,read,writes,calls,retainedVisitBudget,actualEntryStack,actualLoopAddress,noteVisitBudget);
}
} // namespace virion::ti2::midi_router

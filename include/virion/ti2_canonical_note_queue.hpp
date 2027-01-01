#pragma once
#include <virion/ti2_canonical_midi_router.hpp>
// Native retained queue preparation, dispatch and packet consumers. Actual RAM,
// C2, caller frames and budgets remain caller-owned. Other MIDI handlers are
// explicit transactional policies; no serial/IRQ epoch is manufactured here.
namespace virion::ti2::canonical_note_queue {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_arpeggiator::Status;
enum class Entry:unsigned {parent53C6F=0x53c6f,dispatch53CDC=0x53cdc,on53D51=0x53d51,off53D89=0x53d89,clear53DB7=0x53db7,hold53DC4=0x53dc4,release53DCD=0x53dcd,midi53E07=0x53e07};
struct State {Registers registers{};std::optional<Word>transmitControl{};};
struct Result {canonical_arpeggiator::Result physical{};canonical_program_note::Result program{};midi_router::State latestMidi{};unsigned packets=0,onPackets=0,offPackets=0,midiPackets=0,clears=0;};
namespace detail {
struct MissingProgram{};
template<class Read,class Calls,class ProgramRead=MissingProgram>struct Machine:canonical_arpeggiator_input::detail::Machine<Read,Journal> {
 using Base=canonical_arpeggiator_input::detail::Machine<Read,Journal>;using Base::r;using Base::io;using Base::q;using Base::issue;using Base::good;using Base::get;using Base::put;using Base::at;using Base::step;using Base::px;using Base::word;using Base::bits;using Base::transfer;using Base::wrap;using Base::spend;using Base::within;
 Calls& policies;State&state;Result output{};unsigned descriptorBudget,noteBudget;const ProgramRead*programRead=nullptr;
 Machine(Registers&r,const Read&read,Journal&w,canonical_arpeggiator_input::detail::Reject&reject,unsigned visits,Calls&calls,State&state,unsigned descriptors,unsigned notes,const ProgramRead*program=nullptr)noexcept:Base{r,read,w,reject,visits},policies(calls),state(state),descriptorBudget(descriptors),noteBudget(notes),programRead(program){}
 Word takeY()noexcept {const auto v=get(Space::y,r.r[0]);step(0,int(word(r.n[0])));return v;}
 template<class S>bool accept(S s)noexcept {if(s==S::applied)return good();issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return false;}
 bool frame(unsigned entry)noexcept {if(!good())return false;const auto s=canonical_frame_service::process(entry,r,io.original,io.writes);using S=canonical_clock::Status;if(s!=S::applied)issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedCall?Status::unsupportedCall:Status::invalidInput;return good();}
 bool program(canonical_program_note::Entry entry)noexcept {if(!good())return false;canonical_program_note::Result out;const auto s=canonical_program_note::process(entry,r,io.original,io.writes,out,noteBudget);using S=canonical_program_note::Status;if(s!=S::applied){issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::budgetExceeded?Status::budgetExceeded:Status::invalidInput;return false;}auto&total=output.program;total.created+=out.created;total.retargeted+=out.retargeted;total.released+=out.released;total.retained+=out.retained;total.restored+=out.restored;total.removed+=out.removed;total.queued=total.queued||out.queued;return good();}
 bool physical(bool onset)noexcept {
  if(!accept(canonical_part_context::process(canonical_part_context::Entry::part257,r,io.original,io.writes)))return false;
  if(onset){const bool applied=this->note(canonical_note_on::Entry::physical53385);if(applied)if(const auto control=io.writes.latest(0xffffc2))state.transmitControl=*control;return applied;}
  canonical_note_release::Result out;const auto s=canonical_note_release::process(canonical_note_release::Entry::physical5356B,r,io.original,io.writes,out,noteBudget);using S=canonical_note_release::Status;if(s!=S::applied){issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::budgetExceeded?Status::budgetExceeded:Status::invalidInput;return false;}++this->result.noteOffs;this->result.released.releases+=out.releases;this->result.released.transients+=out.transients;this->result.released.physical=this->result.released.physical||out.physical;return good();
 }
 bool on(bool&stop)noexcept {
  ++output.onPackets;r.y1=takeY();r.a=I(get(Space::x,0x53c5d))*q;r.r[1]=bits(transfer(r.a));
  if(!r.a){put(Space::x,0x54136,r.y1);r.r[1]=0;
   for(;;){if(!spend()||!this->primitive(0x102))return false;if(!r.a){stop=true;return good();}r.b=I(px(2))*q;if(r.b==I(r.y1)*q)break;}
   put(Space::x,0x53c5e,r.y1);r.x0=get(Space::x,0x54132);put(Space::x,0x53c5d,r.x0);put(Space::y,0x34,word(r.r[0]));r.n[5]=0x12345a;if(!frame(0x53da4))return false;r.r[0]=bits(get(Space::y,0x34));
  }
  if(!this->select())return false;r.y1=takeY();r.y0=takeY();r.a=I(takeY())*q;r.b=I(0x100)*q;r.b=canonical_clock::detail::shift(r.b,10);r.a=wrap(r.a-r.b);put(Space::x,0x54145,word(canonical_clock::detail::high(r.a)));put(Space::x,0x53c56,word(r.r[0]));r.a=I(get(Space::x,0x53c5e))*q;
  if(r.a<I(0x100000)*q&&!within(0x53d7f,[&](){return program(canonical_program_note::Entry::body547E5);}))return false;
  r.a=I(get(Space::x,0x53c5e))*q;if(r.a>=I(0x100000)*q&&!within(0x53d85,[&](){return physical(true);}))return false;r.r[0]=bits(get(Space::x,0x53c56));r.n[0]=0x20;return good();
 }
 bool off()noexcept {
  ++output.offPackets;r.r[1]=bits(get(Space::x,0x53c5d));if(!this->select())return false;r.y1=takeY();r.y0=takeY();r.x0=get(Space::x,0x55868);put(Space::x,0x54145,r.x0);put(Space::x,0x53c56,word(r.r[0]));r.a=I(get(Space::x,0x53c5e))*q;
  if(r.a<I(0x100000)*q&&!within(0x53d9a,[&](){return program(canonical_program_note::Entry::body5483F);}))return false;r.a=I(get(Space::x,0x53c5e))*q;if(r.a>=I(0x100000)*q&&!within(0x53da0,[&](){return physical(false);}))return false;r.r[0]=bits(get(Space::x,0x53c56));r.n[0]=0x20;return good();
 }
 midi_router::Status route(midi_router::State&next)noexcept {
  if constexpr(std::is_same_v<ProgramRead,MissingProgram>)return midi_router::process(midi_router::Entry::queued52CAD,next,io.original,io.writes,policies,descriptorBudget,this->stackKnown?&this->actualStack:nullptr,this->actualLoopAddress,noteBudget);
  else {if(!programRead)return midi_router::Status::missingWord;return midi_router::process(midi_router::Entry::queued52CAD,next,io.original,*programRead,io.writes,policies,descriptorBudget,this->stackKnown?&this->actualStack:nullptr,this->actualLoopAddress,noteBudget);}
 }
 bool midi(bool&stop)noexcept {
  ++output.midiPackets;r.b=I(takeY())*q;const bool message=r.b<0;r.y1=takeY();r.y0=takeY();if(!message){stop=true;return good();}put(Space::x,0x53c56,word(r.r[0]));
  if(!within(0x53e0f,[&](){midi_router::State next{r,state.transmitControl};const auto s=route(next);using S=midi_router::Status;if(s!=S::applied){issue=s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::missingContext?Status::missingContext:s==S::budgetExceeded?Status::budgetExceeded:s==S::downstreamRejected?Status::unsupportedCall:Status::invalidInput;return false;}r=next.registers;state.transmitControl=next.transmitControl;output.latestMidi=next;return good();}))return false;
  r.r[0]=bits(get(Space::x,0x53c56));r.n[0]=0x20;return good();
 }
 bool parent(bool&stop)noexcept {
  r.a=I(get(Space::y,0x4a00b))*q;r.x1=word(0xedc987);
  if(r.a!=I(r.x1)*q){stop=true;return frame(0x53e85);}
  if(!frame(0x560ed)||!frame(0x56103))return false;
  r.a=I(get(Space::x,0x55247))*q;r.x1=5;r.a=wrap(r.a+I(r.x1)*q);r.n[0]=32;r.r[0]=bits(transfer(r.a));r.x0=0;put(Space::x,0x53c60,0);step(0,int(word(r.n[0])));
  for(unsigned at:{0x55865u,0x548d4u,0x53c59u,0x53c61u,0x53c62u,0x53c63u,0x53c64u}){r.x0=get(Space::x,at);put(Space::y,r.r[0],r.x0);step(0,int(word(r.n[0])));}
  r.a=I(get(Space::x,0x55247))*q;r.x1=21;r.a=wrap(r.a+I(r.x1)*q);r.x0=0x800;r.r[0]=bits(transfer(r.a));r.a=wrap(r.a+I(r.x0)*q);r.b=0;put(Space::x,0x53c57,transfer(r.a));put(Space::y,r.r[0],0);put(Space::x,0x53c55,word(r.r[0]));
  r.a=I(get(Space::x,0x55247))*q;r.x1=11;r.a=wrap(r.a+I(r.x1)*q);r.r[0]=bits(transfer(r.a));step(0,int(word(r.n[0])));r.x0=takeY();r.a=canonical_clock::detail::shift(4*q,16);r.b=I(get(Space::x,0x48293))*q;r.a=wrap(r.a+I(r.x0)*q);r.x0=get(Space::x,0x55865);if(r.b)r.a=I(r.x0)*q;put(Space::x,0x55865,word(canonical_clock::detail::high(r.a)));
  for(unsigned at:{0x53c58u,0x53c5au,0x53c65u,0x53c66u,0x53c67u,0x53c68u}){r.x0=takeY();put(Space::x,at,r.x0);}
  r.a=I(get(Space::x,0x55247))*q;r.x1=27;r.a=wrap(r.a+I(r.x1)*q);r.r[0]=bits(transfer(r.a));return good();
 }
 bool run(Entry entry)noexcept {
  unsigned current=unsigned(entry);
  for(;;){if(!spend())return false;bool stop=false;
   switch(current){
   case 0x53c6f:if(!parent(stop))return false;if(stop)return good();break;
   case 0x53cdc:r.b=I(takeY())*q;if(!r.b)return good();++output.packets;r.b=wrap(r.b-I(0x123456)*q+I(0x53c69)*q);r.r[2]=bits(transfer(r.b));if(r.b<I(0x53c69)*q)return good();r.r[5]=bits(get(Space::x,r.r[2]));if(r.b>=I(0x53c6f)*q)return good();current=r.r[5];continue;
   case 0x53d51:if(!on(stop))return false;if(stop)return good();break;
   case 0x53d89:if(!off())return false;break;
   case 0x53db7:r.a=I(get(Space::x,0x53c5d))*q;if(!r.a)return good();r.r[1]=bits(transfer(r.a));if(!this->select())return false;r.x0=0;put(Space::x,0x53c5d,r.x0);put(Space::x,at(1,0x11),r.x0);if(!frame(0x53e7b))return false;++output.clears;break;
   case 0x53dc4:r.a=I(get(Space::x,0x53c5c))*q;if(!r.a)return good();r.x0=12;put(Space::x,0x53c5f,r.x0);break;
   case 0x53dcd:r.x0=-0x10000;put(Space::x,0x53c5f,r.x0);break;
   case 0x53e07:if(!midi(stop))return false;if(stop)return good();break;
   default:issue=Status::unsupportedCall;return false;
   }
   current=0x53cdc;
  }
 }
};
}
template<class Read,class Calls>Status process(Entry entry,State&state,const Read&read,Journal&writes,Calls&calls,Result&result,unsigned visits=4096,const ReturnStack*stack=nullptr,std::optional<unsigned>la=std::nullopt,unsigned descriptors=4096,unsigned notes=4096)noexcept {
 if((stack&&!stack->valid())||(la&&*la>0xffffffu)||(state.transmitControl&&!wave_cache::word(*state.transmitControl)))return Status::invalidInput;auto next=state;auto pending=writes;auto policy=calls;
 const auto actualRead=[&](Space s,unsigned at)->std::optional<Word>{if(s==Space::x&&at==0xffffc2)return next.transmitControl;return read(s,at);};
 canonical_arpeggiator_input::detail::Reject reject;detail::Machine<decltype(actualRead),Calls>m{next.registers,actualRead,pending,reject,visits,policy,next,descriptors,notes};if(stack){m.actualStack=*stack;m.stackKnown=true;}m.actualLoopAddress=la;if(!m.valid()||!m.run(entry))return m.outcome();m.output.physical=m.result;state=next;writes=pending;calls=std::move(policy);result=m.output;return Status::applied;
}
template<class Read,class ProgramRead,class Calls>Status process(Entry entry,State&state,const Read&read,const ProgramRead&program,Journal&writes,Calls&calls,Result&result,unsigned visits=4096,const ReturnStack*stack=nullptr,std::optional<unsigned>la=std::nullopt,unsigned descriptors=4096,unsigned notes=4096)noexcept {
 if((stack&&!stack->valid())||(la&&*la>0xffffffu)||(state.transmitControl&&!wave_cache::word(*state.transmitControl)))return Status::invalidInput;auto next=state;auto pending=writes;auto policy=calls;
 const auto actualRead=[&](Space s,unsigned at)->std::optional<Word>{if(s==Space::x&&at==0xffffc2)return next.transmitControl;return read(s,at);};
 canonical_arpeggiator_input::detail::Reject reject;detail::Machine<decltype(actualRead),Calls,ProgramRead>m{next.registers,actualRead,pending,reject,visits,policy,next,descriptors,notes,&program};if(stack){m.actualStack=*stack;m.stackKnown=true;}m.actualLoopAddress=la;if(!m.valid()||!m.run(entry))return m.outcome();m.output.physical=m.result;state=next;writes=pending;calls=std::move(policy);result=m.output;return Status::applied;
}
}

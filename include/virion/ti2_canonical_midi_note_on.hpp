#pragma once
#include "ti2_canonical_character_control.hpp"
#include "ti2_note_owner.hpp"

namespace virion::ti2::canonical_midi_note_on {
using Word=wave_cache::Word;
using I=wave_cache::I;
using Space=wave_cache::Space;
using Registers=canonical_registers::State;
using Journal=program_context::Journal;
using Status=canonical_program_context::Status;

enum class Entry:unsigned {incoming53337=0x53337,afterAtomizer5334E=0x5334e};
enum class Continuation:unsigned {
 returned=0, polyphonic53379=0x53379, held5347D=0x5347d,
 arp516A4=0x516a4, release53548=0x53548, atomizer5EF93=0x5ef93
};

struct Result {
 Continuation continuation=Continuation::returned;
 // P5334C is a real JSR. Its callee returns here before the onset is tested.
 unsigned atomizerReturn=0;
};

namespace detail {
template<class Read,class Writes>
class Machine {
 using IO=canonical_clock::detail::IO<Read,Writes>;
 static constexpr I unit=I{1}<<24;
 Registers& r;
 IO io;
 Status issue=Status::applied;

 static Word stored(unsigned value)noexcept{return canonical_clock::detail::raw(value);}
 Word get(Space space,unsigned address)noexcept{return io.get(space,address);}
 Word x(unsigned address)noexcept{return get(Space::x,address);}
 Word y(unsigned address)noexcept{return get(Space::y,address);}
 void put(Space space,unsigned address,Word value)noexcept{io.put(space,address,value);}
 void putX(unsigned address,Word value)noexcept{put(Space::x,address,value);}
 unsigned at(unsigned index,int offset)noexcept {
  if(status()!=Status::applied)return 0;
  const auto address=dsp_lab::runtime::advanceDsp56300Address24(
      r.r[index],offset,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!address)issue=Status::unsupportedAddressing;
  return address.value_or(0);
 }
 Word partX(int offset)noexcept {
  const unsigned address=at(1,offset);
  return status()==Status::applied?x(address):0;
 }
 Word partY(int offset)noexcept {
  const unsigned address=at(4,offset);
  return status()==Status::applied?y(address):0;
 }
 bool acceptedRange()noexcept {
  r.a=I(partX(0x11a))*unit;
  r.b=I(partY(0x11a))*unit;
  const I pitch=I(r.y1)*unit;
  const bool inRange=r.b<r.a?(pitch>=r.a||pitch<=r.b):(pitch>=r.a&&pitch<=r.b);
  // P5336C BSR pushes P5336D. The original P1A2 range-reject helper
  // consumes that SSH into B and returns from the enclosing part handler.
  if(!inRange)r.b=I(0x5336d)*unit;
  return inRange;
 }

public:
 Machine(Registers& registers,const Read& read,Writes& writes)noexcept:r(registers),io{read,writes}{}

 Status status()const noexcept {
  if(issue!=Status::applied)return issue;
  using S=canonical_clock::Status;
  switch(io.status){
  case S::applied:return Status::applied;
  case S::missingWord:return Status::missingWord;
  case S::invalidAddress:return Status::invalidAddress;
  case S::capacity:return Status::capacity;
  default:return Status::invalidInput;
  }
 }

 Result incoming()noexcept {
  r.a=I(r.y0)*unit;
  if(!r.a)return {Continuation::release53548,0};
  r.a=I(partY(0x116))*unit;
  putX(0x482c6,stored(r.r[1]));
  putX(0x54137,stored(r.r[1]));
  if(!r.a||status()!=Status::applied)return {};

  r.x0=x(0x55868);
  putX(0x54145,r.x0);
  putX(1,stored(r.r[1]));
  issue=canonical_part_context::process(canonical_part_context::Entry::select24C,
                                        r,io.original,io.writes);
  if(status()!=Status::applied)return {};
  const auto offset=canonical_character_control::process(0x124,r,io.original,io.writes);
  using CharacterStatus=canonical_character_control::Status;
  if(offset.status!=CharacterStatus::applied){
   issue=offset.status==CharacterStatus::missingWord?Status::missingWord:
         offset.status==CharacterStatus::invalidAddress?Status::invalidAddress:
         offset.status==CharacterStatus::capacity?Status::capacity:
         offset.status==CharacterStatus::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;
   return {};
  }
  const auto tapAddress=at(2,0x566b0);
  if(status()!=Status::applied)return {};
  r.a=I(x(tapAddress))*unit;
  putX(3,r.y1);
  put(Space::y,3,r.y0);
  if(r.a){
   const auto owner=x(0x5eead);
   const auto selected=x(0x54132);
   if(owner==selected)return {Continuation::atomizer5EF93,0x5334e};
   // The unmatched-owner path returns directly from P5EF93.
   r.x0=selected;
   r.a=I(r.y1)*unit;
  }
  return afterAtomizer();
 }

 Result afterAtomizer()noexcept {
  r.a=I(partX(0x37))*unit;
  r.r[1]=canonical_clock::detail::bits(x(1));
  if(r.a||status()!=Status::applied)return {};
  r.a=I(x(0x54136))*unit;
  r.x1=y(0x16);
  r.a=I(canonical_clock::detail::raw(canonical_clock::detail::bits(
     canonical_clock::detail::high(r.a))&canonical_clock::detail::bits(r.x1)))*unit;
  r.b=I(x(0x48293))*unit;
  if(r.b)r.a=canonical_clock::detail::wrap(r.a-I(r.x1)*unit);
  if(r.a||status()!=Status::applied)return {};

  r.x0=0;
  putX(0x4923b,r.x0);
  putX(0x49239,r.x0);
  r.a=I(partX(0x93))*unit;
  r.x0=0x30000;
  if(r.a>=I(r.x0)*unit||status()!=Status::applied)return {};
  r.a=I(partX(0x111))*unit;
  r.x0=0x30000;
  if(r.a==I(0x20000)*unit||r.a==I(r.x0)*unit||!acceptedRange()||status()!=Status::applied)
   return {};

  r.a=I(partX(0x95))*unit;
  if(r.a)return {Continuation::arp516A4,0};
  r.a=I(partY(0x118))*unit;
  r.x0=0x50000;
  return {(!r.a||r.a==I(r.x0)*unit)?Continuation::polyphonic53379:Continuation::held5347D,0};
 }
};
} // namespace detail

// P53337 runs before the actual note allocation or held-key list update.
// Return the original selected next PC with its actual represented registers.
// A caller that reaches P5EF93 resumes at P5334E with that call's real return
// state. No caller, voice context or effect processing is synthesized here.
template<class Read,class Writes=Journal>
Status process(Entry entry,Registers& registers,const Read& read,Writes& writes,Result& result)noexcept {
 if(entry!=Entry::incoming53337&&entry!=Entry::afterAtomizer5334E)return Status::invalidInput;
 auto next=registers;
 auto pending=writes;
 if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)
  return Status::invalidInput;
 detail::Machine<Read,Writes> machine{next,read,pending};
 const auto returned=entry==Entry::incoming53337?machine.incoming():machine.afterAtomizer();
 const auto status=machine.status();
 if(status!=Status::applied)return status;
 registers=next;
 writes=pending;
 result=returned;
 return Status::applied;
}

// Continue from the actual P53379/P5347D register state and forwarded onset
// journal. The note owner returns its own register subset; the enclosing MIDI
// dispatcher still owns its full register/stack return contract.
template<class Read,class Sources>
note_owner::Status processVoice(const Result& result,const Registers& registers,const Read& read,
        note_owner::Dependencies<Sources>& owners,Journal& writes,note_owner::Context* output=nullptr)noexcept {
 const bool polyphonic=result.continuation==Continuation::polyphonic53379;
 if(!polyphonic&&result.continuation!=Continuation::held5347D)return note_owner::Status::invalidInput;
 const auto validWord=[](unsigned value){return value<=0xffffffu;};
 if(!validWord(registers.r[3])||!validWord(registers.r[5])||!validWord(registers.r[6])||
    !validWord(registers.n[5])||!validWord(registers.m[0])||!validWord(registers.m[1])||
    !validWord(registers.m[2])||!validWord(registers.m[4])||!validWord(registers.m[5])||
    !validWord(registers.m[6]))return note_owner::Status::invalidInput;
 // The retained note owner uses linear X/Y part fields. Keep addressing
 // outside that declared owner contract at the original continuation.
 if((registers.m[1]&0xffffu)!=0xffffu||(registers.m[4]&0xffffu)!=0xffffu)
  return note_owner::Status::invalidInput;
 if(!polyphonic){
  // P5347D prepends the held key. P53372 is equivalent at that entry only
  // while the selected canonical part still has a held-key mode.
  if(registers.r[4]>=0xc0000-0x118)return note_owner::Status::invalidInput;
  const unsigned at=registers.r[4]+0x118;
  auto mode=writes.latest(wave_cache::key(Space::y,at));
  if(!mode)mode=read(Space::y,at);
  if(!mode||!wave_cache::word(*mode))return note_owner::Status::missingWord;
  if(!*mode||*mode==0x50000)return note_owner::Status::invalidSequence;
 }
 const auto word=[](unsigned value){return canonical_clock::detail::raw(value);};
 note_owner::Context context;
 context.n5=word(registers.n[5]);
 context.m0=word(registers.m[0]);context.m1=word(registers.m[1]);
 context.m2=word(registers.m[2]);context.m4=word(registers.m[4]);
 context.m5=word(registers.m[5]);context.m6=word(registers.m[6]);
 context.r3=word(registers.r[3]);context.r5=word(registers.r[5]);context.r6=word(registers.r[6]);
 const auto entry=polyphonic?note_owner::Endpoint::noteOn:note_owner::Endpoint::matrixOn;
 const note_owner::Request request{entry,registers.r[1],registers.r[4],0,registers.y1,registers.y0,0,context};
 return note_owner::processOwned(request,read,owners,writes,output);
}
} // namespace virion::ti2::canonical_midi_note_on

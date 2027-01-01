#pragma once
#include "ti2_canonical_receiver_services.hpp"
#include "ti2_canonical_midi_dump.hpp"
#include "ti2_canonical_control_ingress.hpp"
#include "ti2_canonical_input_mixer.hpp"
#include "ti2_canonical_key_scale.hpp"
#include "ti2_canonical_system_values.hpp"
#include "ti2_canonical_midi_echo.hpp"
#include "ti2_canonical_transport.hpp"

namespace virion::ti2::canonical_boot_defaults {
using Word=wave_cache::Word;using I=std::int64_t;using Space=wave_cache::Space;
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Journal=dsp_lab::runtime::IndexedWriteJournal<Word,unsigned,16384>;
enum class Stage {firstPrototype,firstSetup,firstCatalog,secondSetup,secondCatalog,lastPrototype,complete};
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedAddressing,unsupportedCallback,budgetExceeded};
struct Cursor {Stage stage=Stage::firstPrototype;unsigned callbacks=0;};
struct Result {unsigned callback=0;bool complete=false;};
namespace detail {
inline Status convert(canonical_clock::Status s)noexcept {
 using S=canonical_clock::Status;return s==S::applied?Status::applied:s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::capacity?Status::capacity:s==S::unsupportedCall||s==S::unsupportedEntry||s==S::missingStack?Status::unsupportedCallback:Status::invalidInput;
}
template<class Read,class Writes>struct Machine {
 const Read& read;Writes& writes;Registers& r;Cursor& cursor;
 canonical_clock::detail::IO<Read,Writes> io;
 const ReturnStack& entryStack;std::optional<unsigned> loopAddress;Status issue=Status::applied;
 Machine(const Read& read,Writes& writes,Registers& r,Cursor& cursor,const ReturnStack& stack,std::optional<unsigned> la)noexcept:read(read),writes(writes),r(r),cursor(cursor),io{read,writes},entryStack(stack),loopAddress(la){}
 Status status()const noexcept{return io.status==canonical_clock::Status::applied?issue:convert(io.status);}
 Word get(Space s,unsigned at)noexcept{return io.get(s,at);}
 Word program(unsigned at)noexcept{
  const auto key=canonical_memory::Owner::key(canonical_memory::Area::p,at);if(!key){issue=Status::invalidAddress;return 0;}
  auto value=writes.latest(*key);
  if(!value){if constexpr(std::is_invocable_v<const Read&,canonical_memory::Area,unsigned>)value=read(canonical_memory::Area::p,at);}
  if(!value||!wave_cache::word(*value)){issue=Status::missingWord;return 0;}return *value;
 }
 void put(Space s,unsigned at,Word value)noexcept{io.put(s,at,value);}
 static Word stored(unsigned value)noexcept{return canonical_clock::detail::raw(value);}
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 void move(unsigned index,int displacement)noexcept {
  if(status()!=Status::applied)return;
  const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],displacement,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!next){issue=Status::unsupportedAddressing;return;}r.r[index]=*next;
 }
 // P52F46: actual data/address outputs, not a copied captured prototype bank.
 void prototype()noexcept {
  for(unsigned i:{0u,1u,2u})if(r.m[i]!=0xffffffu){issue=Status::unsupportedAddressing;return;}
  r.r[1]=0x50;r.n[1]=r.n[0]=50;
  for(unsigned i=0;i<50&&status()==Status::applied;++i){
   r.r[0]=r.r[1]+r.n[1];r.x1=get(Space::x,r.r[1]);r.x0=get(Space::y,r.r[1]);move(1,1);
   for(unsigned row=0;row<54&&status()==Status::applied;++row){put(Space::x,r.r[0],r.x1);put(Space::y,r.r[0],r.x0);move(0,int(r.n[0]));}
  }
  r.r[1]=0x45c80;r.n[1]=r.n[0]=59;
  for(unsigned i=0;i<59&&status()==Status::applied;++i){
   r.r[0]=r.r[1]+r.n[1];r.x0=get(Space::x,r.r[1]);move(1,1);
   for(unsigned row=0;row<54&&status()==Status::applied;++row){put(Space::x,r.r[0],r.x0);move(0,int(r.n[0]));}
  }
  r.r[0]=0x50;r.n[0]=50;r.r[2]=0x45c80;r.n[2]=59;
  for(unsigned row=0;row<55&&status()==Status::applied;++row){put(Space::x,r.r[0]+0x2b,stored(r.r[2]));put(Space::x,r.r[2]+0x32,stored(r.r[0]));move(0,int(r.n[0]));move(2,int(r.n[2]));}
 }
 void setup(bool first)noexcept {
  r.r[2]=first?0x47b51:0x47f53;if(first)r.b=0;
  put(Space::y,0x48479,stored(r.r[2]));
  if(first){put(Space::y,0x481a6,canonical_clock::detail::high(r.b));put(Space::y,0x481a8,canonical_clock::detail::high(r.b));}
  // P52F6F entry, before reading the first actual callback/default pair.
  r.r[1]=0xc40;r.b=0;put(Space::y,0x482e6,stored(r.r[1]));put(Space::y,0x481a8,0);
  cursor.stage=first?Stage::firstCatalog:Stage::secondCatalog;
 }
 bool clock(unsigned entry)noexcept {
  if(status()!=Status::applied)return false;
  const auto applied=canonical_clock::process(entry,r,read,writes);if(applied!=canonical_clock::Status::applied)issue=convert(applied);return status()==Status::applied;
 }
 bool forwarded(unsigned entry,const ReturnStack& stack)noexcept {
  canonical_receiver_services::ReceiverCalls calls{&stack,loopAddress};
  if(!calls(entry,r,read,writes)){issue=Status::unsupportedCallback;return false;}return true;
 }
 void systemValue(unsigned actualReturnPC)noexcept {
  // P22E -> P1A2 reads the actual SSH created by this literal JSR.
  r.b=I(get(Space::y,0x48467))*0x1000000;if(r.b)r.b=I(actualReturnPC)*0x1000000;
 }
 bool send()noexcept {
  constexpr I unit=0x1000000;
  r.a=I(get(Space::x,0x482be))*unit;const bool disabled=r.a<0;r.a=I(get(Space::y,0x48467))*unit;if(disabled)return status()==Status::applied;
  const bool global=r.a!=0;r.a=I(get(Space::y,0x48466))*unit;r.x1=get(Space::x,r.r[1]+0x116);if(!global)r.a=I(r.x1)*unit;
  r.x0=0xf0000;r.a=I(stored(bits(wave_cache::transfer(r.a))&bits(r.x0)))*unit;r.b=canonical_clock::detail::wrap(r.b+r.a);
  const auto sent=canonical_frame_service::process(0x52430,r,read,writes);if(sent!=canonical_clock::Status::applied)issue=convert(sent);return status()==Status::applied;
 }
 bool allNotesOff()noexcept {
  constexpr I unit=0x1000000;r.b=I(get(Space::x,0x483d7))*unit;if(!r.b)return status()==Status::applied;
  r.b=I(-0x500000)*unit;
  for(unsigned i=0;i<16&&status()==Status::applied;++i){put(Space::x,0xe,wave_cache::transfer(r.b));r.y1=0x7b0000;r.y0=0;const auto sent=canonical_frame_service::process(0x52430,r,read,writes);if(sent!=canonical_clock::Status::applied){issue=convert(sent);return false;}r.b=I(get(Space::x,0xe))*unit;r.x0=0x10000;r.b=canonical_clock::detail::wrap(r.b+I(r.x0)*unit);}
  return status()==Status::applied;
 }
 void notify()noexcept {
  constexpr I unit=0x1000000;
  r.b=I(get(Space::x,0x48354))*unit;put(Space::y,0xe,wave_cache::transfer(r.a));if(!r.b||status()!=Status::applied)return;
  r.b=I(get(Space::x,r.r[1]+0x113))*unit;if(!r.b||status()!=Status::applied)return;
  if(r.a==I(r.x1)*unit)return;r.b=I(-0x500000)*unit;r.y1=0x7b0000;r.y0=0;if(!send())return;
  r.y0=get(Space::y,0xe);r.a=I(r.y0)*unit;
 }
 void partValue(unsigned actualReturnPC)noexcept {
  r.b=I(get(Space::y,0x481a6))*0x1000000;if(r.b)r.b=I(actualReturnPC)*0x1000000;
 }
 void volumeNotify()noexcept {
  constexpr I unit=0x1000000;
  put(Space::y,0xe,wave_cache::transfer(r.a));r.a=I(r.y0)*unit;r.b=I(get(Space::x,0x48354))*unit;r.x0=0xffff;
  if(r.b){r.a=canonical_ordinary_controls::detail::Visit<Read,Writes>::andWord(r.a,bits(r.x0));if(!r.a){r.a=I(r.y0)*unit;r.x0=0x7f0000;if(!r.a)r.a=I(r.x0)*unit;r.b=I(-0x500000)*unit;r.y1=0x70000;r.y0=wave_cache::transfer(r.a);if(!send())return;}}
  r.y0=get(Space::y,0xe);r.a=I(r.y0)*unit;
 }
 bool rateCurve()noexcept {
  // P12D: original exponential table, signed/unsigned MAC and interpolation.
  constexpr I unit=0x1000000;r.x0=wave_cache::transfer(r.a);r.b=2*I(r.x0)*r.y1;
  r.b=canonical_clock::detail::wrap(r.b-2*I(r.y1)*r.y0);r.y1=0x20;r.b=dsp_lab::runtime::detail::floorShiftI64<18>(r.b);
  r.a=I(0x5ba8a)*unit;r.x0=stored(unsigned(std::uint64_t(r.b)&0xffffffu));r.a=canonical_clock::detail::wrap(r.a+2*I(r.y1)*bits(r.x0));
  r.r[6]=bits(wave_cache::transfer(r.a));r.a=canonical_ordinary_controls::detail::Visit<Read,Writes>::lslWord(r.a);r.a=canonical_clock::detail::half(r.a);
  r.b=I(canonical_clock::detail::high(r.b))*unit;r.b=-r.b;r.y1=7;r.b+=I(r.x1)*unit;r.b+=I(r.y1)*unit;
  r.x0=get(Space::y,r.r[6]);move(6,1);r.y1=stored(unsigned(std::uint64_t(r.a)&0xffffffu));r.a=I(r.x0)*unit-2*I(r.x0)*r.y1;
  r.x0=get(Space::y,r.r[6]);r.a=canonical_clock::detail::wrap(r.a+2*I(r.x0)*r.y1);r.y0=wave_cache::transfer(r.b);
  if(r.y0<0||r.y0>55){issue=Status::unsupportedAddressing;return false;}
  for(int i=0;i<r.y0;++i)r.a=canonical_clock::detail::half(r.a);r.a=canonical_clock::detail::shift(r.a,8);return status()==Status::applied;
 }
 bool sourceRate()noexcept {
  constexpr I unit=0x1000000;
  // P53095 -> P4F077: both literal rate/configuration tables.
  r.x0=0x20000;if(!r.a)r.a+=I(r.x0)*unit;r.y0=wave_cache::transfer(r.a);
  r.a=I(0x484b8)*unit+I(r.y0)*1024;r.x0=0x484d3;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.r[2]=bits(wave_cache::transfer(r.a));
  for(unsigned i=0;i<4;++i){r.x0=get(Space::x,r.r[2]);if(i<3)move(2,1);put(Space::x,0x484b4+i,r.x0);}
  r.a=I(0x4f058)*unit+I(r.y0)*1024;r.x0=0x4f073;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.r[2]=bits(wave_cache::transfer(r.a));
  r.x0=get(Space::x,r.r[2]);move(2,1);
  for(unsigned i=0;i<3;++i){r.x0=get(Space::x,r.r[2]);move(2,1);put(Space::y,0x43+i,r.x0);}r.x0=get(Space::x,r.r[2]);
  r.y0=get(Space::y,0x4f0b7);r.a=I(r.y0)*unit;r.y0=get(Space::y,0x43);r.a+=I(r.y0)*unit;r.x0=0x400000;r.a-=I(r.x0)*unit;
  r.x0=get(Space::x,0x4f0b9);if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.x1=7;r.y0=0x400000;r.y1=stored(0xd55556);if(!rateCurve())return false;
  r.y1=wave_cache::transfer(r.a);r.b=I(get(Space::x,0x47b69))*unit;const bool halfTable=r.b!=0;
  r.a=I(0x8000)*unit;const auto division=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffULL,false,false,false},r.y1,24);
  if(!division){issue=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(division->accumulator,56);r.y0=0x400000;r.a=I(stored(unsigned(std::uint64_t(r.a)&0xffffffu)))*unit;
  r.a=dsp_lab::runtime::detail::floorShiftI64<15>(r.a);r.a=I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({r.a,0})[0])*unit;r.b=canonical_clock::detail::shift(r.a,16);
  put(Space::y,0x18,wave_cache::transfer(r.a));r.x0=wave_cache::transfer(r.b);r.b=2*I(r.y0)*r.x0;put(Space::y,0x1d,r.x0);put(Space::y,0x1e,wave_cache::transfer(r.b));r.b=-r.b;
  r.x1=halfTable?0x58a55:0x58354;put(Space::y,0x1f,wave_cache::transfer(r.b));r.b=I(r.x1)*unit;r.b+=r.a;r.x0=halfTable?6:12;r.a=2*I(r.x0)*r.y1;r.x0=0x1f;r.a=canonical_clock::detail::shift(r.a,7);
  put(Space::y,0x1c,wave_cache::transfer(r.b));if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;r.b=canonical_clock::detail::half(r.a);r.a+=unit;r.b+=unit;
  put(Space::y,0x19,wave_cache::transfer(r.a));put(Space::y,0x1a,wave_cache::transfer(r.b));r.a-=unit;r.a=canonical_clock::detail::half(r.a);r.b=I(0x10)*unit-r.a;r.a-=unit;r.a=canonical_clock::detail::shift(r.a,7);r.b=canonical_clock::detail::shift(r.b,7);put(Space::y,0x1b,wave_cache::transfer(r.b));
  // P5921A sees the unchanged original rate coordinate.
  r.a=I(get(Space::y,0x4f0b7))*unit;r.y0=get(Space::y,0x43);r.a+=I(r.y0)*unit;r.x0=0x400000;r.a-=I(r.x0)*unit;r.x0=get(Space::x,0x4f0ba);if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;
  r.x1=7;r.y0=0x400000;r.y1=stored(0xd55556);if(!rateCurve())return false;put(Space::y,0x59219,wave_cache::transfer(r.a));return status()==Status::applied;
 }
 bool system(unsigned entry,const ReturnStack& stack)noexcept {
  constexpr I unit=0x1000000;
  switch(entry){
  case 0x4f346:
   r.y0=wave_cache::transfer(r.a);r.a=I(0x4692d)*unit+I(r.y0)*32;if(!clock(0x1a8))return true;
   r.b=I(get(Space::y,0x48293))*unit;if(r.b){issue=Status::unsupportedCallback;return true;}
   r.b=I(get(Space::x,0x4806d))*unit;if(r.b){issue=Status::unsupportedCallback;return true;}
   r.y0=wave_cache::transfer(r.a);r.x0=get(Space::x,0x480b7);r.b=dsp_lab::runtime::detail::floorShiftI64<12>(-2*I(r.y0)*r.x0);r.b-=unit;put(Space::x,0xb11,wave_cache::transfer(r.b));
   r.x0=get(Space::x,0xffff8f);put(Space::x,0xffff8f,stored(bits(r.x0)|2u));r.x0=program(0x4f1bd);
   if(status()==Status::applied&&!writes.stage(*canonical_memory::Owner::key(canonical_memory::Area::p,0x56),r.x0))issue=Status::capacity;return true;
  case 0x520ad:
   r.x1=0x640000;r.a=dsp_lab::runtime::detail::floorShiftI64<16>(r.a-I(r.x1)*unit);put(Space::x,0x5205a,wave_cache::transfer(r.a));r.a=I(get(Space::x,0x52058))*unit;return system(0x5205b,stack);
  case 0x520ba:{
   put(Space::y,0x34,stored(r.r[6]));put(Space::y,0x35,stored(r.m[6]));r.m[6]=r.m[0];r.r[6]=0x5bbfd;
   // Actual P15A table interpolation, including its B/R6 returned scratch.
   r.x0=get(Space::y,0x16);r.b=I(stored(r.r[6]))*unit;r.x1=wave_cache::transfer(r.a);r.b+=I(r.x0)*unit;r.x0=get(Space::y,r.r[6]);r.b=canonical_clock::detail::wrap(r.b+2*I(r.x1)*r.x0);r.r[6]=bits(wave_cache::transfer(r.b));r.b=canonical_ordinary_controls::detail::Visit<Read,Writes>::lslWord(r.b);r.b=canonical_clock::detail::half(r.b);
   r.x0=get(Space::y,r.r[6]);move(6,1);r.x1=stored(unsigned(std::uint64_t(r.b)&0xffffffu));r.a=I(r.x0)*unit-2*I(r.x1)*r.x0;r.x0=get(Space::y,r.r[6]);r.a=canonical_clock::detail::wrap(r.a+2*I(r.x1)*r.x0);put(Space::y,0x520b7,wave_cache::transfer(r.a));
   r.r[6]=bits(get(Space::y,0x34));r.m[6]=bits(get(Space::y,0x35));r.x0=wave_cache::transfer(r.a);r.y0=get(Space::y,0x520cd);r.a=2*I(r.y0)*r.x0;put(Space::y,0x520b8,wave_cache::transfer(r.a));return true;
  }
  case 0x52210:case 0x5221f:{
   if(entry==0x52210){put(Space::x,0x48297,wave_cache::transfer(r.a));if(!r.a)return true;r.x0=0x480000;r.a=2*I(r.y0)*r.x0;r.x0=0x380000;r.a+=I(r.x0)*unit;}
   if(!forwarded(0x233,stack))return true;
   if(entry==0x52210){r.x0=r.y0=wave_cache::transfer(r.a);r.a=2*I(r.y0)*r.x0;put(Space::x,0x48297,wave_cache::transfer(r.a));}
   else{r.a=dsp_lab::runtime::detail::floorShiftI64<3>(r.a);put(Space::x,0x48299,wave_cache::transfer(r.a));}
   const auto sent=canonical_midi_dump::process(0x5244b,r,read,writes);if(!sent)issue=Status::unsupportedCallback;return true;
  }
  case 0x505ba:
   r.x0=0x10000;if(r.a)r.a-=I(r.x0)*unit;put(Space::x,0x46d2b,wave_cache::transfer(r.a));if(!r.a)return true;
   r.y0=wave_cache::transfer(r.a);r.a=I(0x51f68)*unit+I(r.y0)*256;r.x0=0x51f79;r.r[2]=bits(wave_cache::transfer(r.a));{const bool outside=r.a>I(r.x0)*unit;r.a=I(get(Space::y,r.r[2]))*unit;if(outside)r.a=0;}put(Space::x,0x46d2b,wave_cache::transfer(r.a));return true;
  case 0x52d7b:
   r.x0=get(Space::x,0x48354);{const bool same=r.a==I(r.x0)*unit;put(Space::x,0x48354,wave_cache::transfer(r.a));if(!same)issue=Status::unsupportedCallback;}return true;
  case 0x52d94:
   r.x0=0x400000;r.a=canonical_clock::detail::shift(r.a-I(r.x0)*unit,1);r.a=canonical_clock::detail::half(r.a);r.b=I(get(Space::x,0x48354))*unit;put(Space::x,0x48355,wave_cache::transfer(r.a));if(r.b){const auto reset=canonical_key_reset::process(canonical_key_reset::Entry::allStop5360A,r,read,writes);if(reset!=canonical_key_reset::Status::applied)issue=Status::unsupportedCallback;else allNotesOff();}return true;
  case 0x53319:{
   const auto applied=canonical_key_scale::process(canonical_key_scale::Entry::control53319,r,read,writes);using S=canonical_key_scale::Status;
   if(applied!=S::applied)issue=applied==S::missingWord?Status::missingWord:applied==S::capacity?Status::capacity:applied==S::unsupportedAddressing?Status::unsupportedAddressing:applied==S::invalidAddress?Status::invalidAddress:applied==S::budgetExceeded?Status::budgetExceeded:Status::invalidInput;return true;
  }
  case 0x523f0:case 0x523f4:{
   const auto applied=canonical_midi_echo::process(canonical_midi_echo::Entry(entry),r,read,writes);if(applied!=canonical_clock::Status::applied)issue=convert(applied);return true;
  }
  case 0x4fb97:
   if(clock(0x1b4))put(Space::y,0x46a75,wave_cache::transfer(r.a));return true;
  case 0x4f33a:
   r.a=I(0x4693e)*unit+I(r.y0)*256;r.x0=0x46948;r.r[2]=bits(wave_cache::transfer(r.a));if(r.a>I(r.x0)*unit)return true;r.x0=get(Space::y,r.r[2]);put(Space::y,0xb11,r.x0);return true;
  case 0x4fdeb:
   partValue(0x4fded);r.a=canonical_clock::detail::half(r.a);r.x0=0x400000;r.a+=I(r.x0)*unit;put(Space::y,r.r[4]+0x12,wave_cache::transfer(r.a));return true;
  case 0x52eef:
   r.x0=0x100000;r.b=I(get(Space::y,0x48467))*unit;if(r.a>=I(r.x0)*unit)return true;put(Space::y,0x48466,wave_cache::transfer(r.a));if(r.b){const auto reset=canonical_key_reset::process(canonical_key_reset::Entry::allStop5360A,r,read,writes);if(reset!=canonical_key_reset::Status::applied)issue=Status::unsupportedCallback;}return true;
  case 0x55948:{const auto applied=canonical_input_mixer::process(entry,r,read,writes);if(applied!=canonical_clock::Status::applied)issue=convert(applied);return true;}
  case 0x5205b:
   r.x0=get(Space::y,0x52058);{const bool same=r.a==I(r.x0)*unit;put(Space::y,0x52058,wave_cache::transfer(r.a));if(same)return true;}
   if(!sourceRate())return true;r.a=I(get(Space::y,0x52058))*unit;r.b=r.a?0:I(0x158)*unit;put(Space::y,0x52059,wave_cache::transfer(r.b));
   if(r.a)issue=Status::unsupportedCallback;return true; // Live hardware rate transition remains explicit.
  case 0x520ce:case 0x520dc:{
   bool alternate=r.a!=0;
   if(entry==0x520ce){
    const bool positive=r.a>0;r.x0=get(Space::y,0x17);r.a=positive?0:I(r.x0)*unit;r.b=positive?I(r.x0)*unit:0;
    put(Space::y,0x520cb,wave_cache::transfer(r.a));put(Space::y,0x520cc,wave_cache::transfer(r.b));r.a=I(r.y0)*unit;r.x0=0x20000;alternate=r.a==I(r.x0)*unit;
   }
   const std::array<unsigned,4> addresses{{0x51f01,0x51f04,0x51f43,0x51f46}};
   const std::array<Word,4> values=alternate?std::array<Word,4>{{3,0x13,0x19,9}}:std::array<Word,4>{{0,0x10,6,0x16}};
   for(unsigned i=0;i<4;++i){r.x0=values[i];put(Space::x,addresses[i],r.x0);}
   r.x0=alternate?0:get(Space::y,0x17);put(Space::y,0x520cd,r.x0);
   if(!alternate)r.x0=get(Space::x,0x520b7);put(Space::y,0x520b8,r.x0);return true;
  }
  case 0x5211a:
   r.x0=0x550000;if(r.a==I(r.x0)*unit)issue=Status::unsupportedCallback;return true; // RESET/STOP requires explicit device lifecycle.
  case 0x540ca:
   r.a=dsp_lab::runtime::detail::floorShiftI64<16>(r.a);r.b=I(get(Space::y,0x53eb9))*unit;r.b=canonical_clock::detail::wrap(r.b+r.a);put(Space::y,0x53eb9,wave_cache::transfer(r.b));return true;
  case 0x53014:case 0x53019:case 0x53021:{
   if(entry!=0x53014){if(!clock(0x1bd))return true;if(entry==0x53019)r.a=canonical_clock::detail::wrap(-r.a);r.y0=wave_cache::transfer(r.a);}
   r.r[2]=entry==0x53014?0x47b4d:0x47b4f;
   const auto program=[&](unsigned at)->std::optional<Word>{
    if constexpr(std::is_invocable_v<const Read&,canonical_memory::Area,unsigned>)return read(canonical_memory::Area::p,at);
    else return {};
   };
   const auto applied=canonical_control_ingress::process(r,read,program,writes,&stack,loopAddress);
   if(applied!=canonical_clock::Status::applied)issue=convert(applied);return true;
  }
  case 0x5359c:
   systemValue(0x5359e);put(Space::x,r.r[1]+0x119,wave_cache::transfer(r.a));r.y0=wave_cache::transfer(r.a);if(!r.a)forwarded(0x535aa,stack);return true;
  case 0x5197f:case 0x50eec:case 0x50ef0:case 0x52226:case 0x52557:case 0x53210:{
   const auto applied=canonical_system_values::process(canonical_system_values::Entry(entry),r,read,writes);if(applied!=canonical_clock::Status::applied){issue=convert(applied);return false;}return true;}
  case 0x519b2:put(Space::x,r.r[2],wave_cache::transfer(r.a));return true;
  case 0x50eef:case 0x5f157:return true; // Authenticated literal RTS bodies.
  case 0x52fb3:
   r.a=I(get(Space::x,0x484a0))*unit;r.x1=wave_cache::transfer(r.a);if(r.a==I(0x2ee)*unit){r.a=0;put(Space::x,0x484a0,0);const auto reset=canonical_key_reset::process(canonical_key_reset::Entry::allStop5360A,r,read,writes);if(reset!=canonical_key_reset::Status::applied){issue=Status::unsupportedCallback;return true;}allNotesOff();return true;}
   put(Space::x,0x484a0,wave_cache::transfer(r.a));r.x0=-0x10000;put(Space::x,0x484a0,r.x0);return true;
  case 0x52ff0:
   r.r[1]=bits(get(Space::y,0x48468));if(!clock(0x1d6))return true;
   if(r.a){issue=Status::unsupportedCallback;return true;}r.a=I(get(Space::x,0x484b3))*unit;if(r.a>0){forwarded(0x535f1,stack);return true;}r.x0=-0x10000;put(Space::x,0x484b3,r.x0);return true;
  case 0x540d3:{
   const auto applied=canonical_transport::process(canonical_transport::Entry::start540D3,r,read,writes);if(applied!=canonical_clock::Status::applied)issue=convert(applied);return true;
  }
  case 0x53f83:
   r.b=I(0x400000)*unit;r.x0=0x20000;if(r.a==I(r.x0)*unit)r.b=I(0x466666)*unit;r.x0=0x10000;if(r.a==I(r.x0)*unit)r.b=I(0x3a2e8c)*unit;r.x0=0x3a2e8c;r.y0=get(Space::y,0x53f81);put(Space::y,0x53f82,wave_cache::transfer(r.b));
   r.a=I(get(Space::y,0x53eba))*unit;put(Space::y,0x53f81,r.y0);if(r.a){r.b=I(get(Space::y,0x53ebb))*unit;if(r.b<I(0x158)*unit)return true;r.x0=0;put(Space::y,0x53eba,0);}clock(0x53f62);return true;
  case 0x4fbd5:
   systemValue(0x4fbd7);r.x0=0x400000;r.a=canonical_clock::detail::shift(r.a-I(r.x0)*unit,1);r.x1=get(Space::y,r.r[4]-9);notify();put(Space::y,r.r[4]-9,wave_cache::transfer(r.a));
   r.a=I(get(Space::x,r.r[1]-9))*unit;r.x0=get(Space::y,r.r[4]-9);r.a=canonical_clock::detail::wrap(r.a+I(r.x0)*unit);put(Space::x,r.r[1]-8,wave_cache::transfer(r.a));
   r.y0=get(Space::x,r.r[1]+0x17);r.a=I(r.y0)*unit;if(!forwarded(0x4fed3,stack))return true;r.y0=get(Space::y,r.r[4]+0x17);r.a=I(r.y0)*unit;forwarded(0x4fed9,stack);return true;
  case 0x4fbac:
   systemValue(0x4fbad);if(clock(0x1c2))put(Space::x,r.r[1]-2,wave_cache::transfer(r.a));return true;
  case 0x504b5:
   systemValue(0x504b6);put(Space::x,r.r[1]+0x2a,wave_cache::transfer(r.a));forwarded(0x504b8,stack);return true;
  case 0x5048f:
   systemValue(0x50490);if(!r.a)partValue(0x50492);r.x0=0x7f0000;if(!r.a)r.a=I(r.x0)*unit;if(r.a<=I(0x10000)*unit)r.a=0;volumeNotify();put(Space::x,r.r[1]+0x28,wave_cache::transfer(r.a));forwarded(0x504b8,stack);return true;
  case 0x5059e:
   systemValue(0x505a0);r.a=I(0x51f68)*unit+I(r.y0)*256;r.x0=0x51f79;r.r[2]=bits(wave_cache::transfer(r.a));if(r.a>I(r.x0)*unit)return true;r.x0=get(Space::y,r.r[2]);put(Space::x,r.r[1]+0x2e,r.x0);forwarded(0x504b8,stack);return true;
  case 0x504dd:
   systemValue(0x504de);if(!r.a){r.x0=0;put(Space::y,r.r[4]+0x2b,r.x0);return true;}
   r.x0=0x400000;if(!r.a)r.a=I(r.x0)*unit;if(r.a<=I(0x10000)*unit)r.a=0;if(!clock(0x1b4))return true;r.a=I(stored(bits(wave_cache::transfer(r.a))|1u))*unit;put(Space::y,r.r[4]+0x2b,wave_cache::transfer(r.a));return true;
  case 0x5048b:
   systemValue(0x5048d);put(Space::y,r.r[4]+0x2a,wave_cache::transfer(r.a));return true;
  case 0x52f16:{
   r.a=I(0x48469)*unit+I(r.y0)*256;r.x0=0x48479;if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;
   r.r[0]=bits(wave_cache::transfer(r.a));r.r[1]=bits(get(Space::x,r.r[0]));put(Space::y,0x48468,stored(r.r[1]));if(status()!=Status::applied)return true;
   const auto sent=canonical_midi_dump::process(0x5244b,r,read,writes);
   if(!sent){using S=canonical_midi_dump::Status;issue=sent.status==S::missingWord?Status::missingWord:sent.status==S::capacity?Status::capacity:sent.status==S::invalidAddress?Status::invalidAddress:Status::unsupportedCallback;}return true;
  }
  case 0x52dbf:case 0x52dd6:{
   r.b=I(get(Space::x,0x48354))*unit;put(Space::y,0xe,wave_cache::transfer(r.a));if(!r.b||status()!=Status::applied)return true;
   r.b=I(get(Space::x,r.r[1]+0x113))*unit;
   if(r.b){r.a=I(get(Space::y,r.r[4]+0x114))*unit;if(r.a){
    if(entry==0x52dbf){r.b=I(-0x500000)*unit;r.y1=r.y0=0;if(!send())return true;r.b=I(-0x500000)*unit;r.y1=0x200000;r.y0=get(Space::y,0xe);send();return true;}
    r.b=I(-0x400000)*unit;r.y1=-0x10000;if(!send())return true;
   }}
   if(entry==0x52dd6)forwarded(0x535f1,stack);return true;
  }
  case 0x52ef9:
   systemValue(0x52efb);r.x1=get(Space::x,r.r[1]+0x116);notify();if(status()!=Status::applied||r.a>=I(0x100000)*unit)return true;
   r.x0=get(Space::x,r.r[1]+0x116);if(r.a==I(r.x0)*unit)return true;put(Space::x,r.r[1]+0x116,wave_cache::transfer(r.a));forwarded(0x535f1,stack);return true;
  case 0x536c0:case 0x536c7:
   systemValue(entry==0x536c0?0x536c2:0x536c9);r.x1=get(entry==0x536c0?Space::x:Space::y,(entry==0x536c0?r.r[1]:r.r[4])+0x11a);notify();put(entry==0x536c0?Space::x:Space::y,(entry==0x536c0?r.r[1]:r.r[4])+0x11a,wave_cache::transfer(r.a));return true;
  case 0x52f0a:
   systemValue(0x52f0c);put(Space::y,r.r[4]+0x113,wave_cache::transfer(r.a));r.b=I(get(Space::x,0x48354))*unit;if(r.b)r.a=r.b;put(Space::y,r.r[4]+0x116,wave_cache::transfer(r.a));if(!r.a)forwarded(0x535f1,stack);else put(Space::x,r.r[1]+0x115,wave_cache::transfer(r.a));return true;
  case 0x52d85:
   r.x0=get(Space::x,r.r[1]+0x113);if(!r.a)notify();put(Space::x,r.r[1]+0x113,wave_cache::transfer(r.a));return true;
  case 0x536d0:
   systemValue(0x536d2);r.y0=wave_cache::transfer(r.a);put(Space::y,0x34,stored(r.r[1]));if(!clock(0x24c))return true;
   r.a=I(stored(bits(get(Space::x,r.r[1]+0xa))&~0x20000u))*unit;r.b=I(r.y0)*unit;if(r.b)r.a=I(stored(bits(wave_cache::transfer(r.a))|0x20000u))*unit;put(Space::x,r.r[1]+0xa,wave_cache::transfer(r.a));return true;
  default:return false;
  }
 }
 void callback(unsigned limit,Result& result)noexcept {
  const bool first=cursor.stage==Stage::firstCatalog;
  r.r[2]=bits(get(Space::y,0x48479));r.r[1]=bits(get(Space::y,0x482e6));
  // Actual P1D6 with its known linear R4 entry context.
  if(r.m[4]!=0xffffffu){issue=Status::unsupportedAddressing;return;}
  r.n[4]=0x169;r.r[4]=r.r[1]+r.n[4];r.b=I(r.r[1])*0x1000000;
  if(r.b<I(0x4000)*0x1000000)r.r[4]=r.r[1];
  r.y0=get(Space::x,r.r[2]);move(2,1);move(2,1);put(Space::y,0x48479,stored(r.r[2]));
  move(2,-1);r.r[0]=bits(get(Space::x,r.r[2]));move(2,-1);r.x0=0x52f89;r.b=I(r.r[0])*0x1000000;
  if(status()!=Status::applied)return;
  if(r.b==I(r.x0)*0x1000000){cursor.stage=first?Stage::secondSetup:Stage::lastPrototype;return;}
  if(cursor.callbacks>=limit){issue=Status::budgetExceeded;return;}
  r.a=I(r.y0)*0x1000000;r.x0=r.y0;result.callback=r.r[0];
  // The actual direct call stack at52F87 includes both original BSR/JSR
  // return PCs, ahead of the caller-supplied52F34 entry stack.
  auto stack=entryStack;if(stack.size>61){issue=Status::invalidInput;return;}
  for(unsigned i=stack.size;i>0;--i)stack.top[i+1]=stack.top[i-1];
  stack.top[0]=0x52f88;stack.top[1]=first?0x52f3f:0x52f44;stack.size+=2;
  // These are actual RTS bodies handled internally by CB4 as well.
  if(r.r[0]!=0x101&&r.r[0]!=0x519b0&&r.r[0]!=0x519b1){
   canonical_receiver_services::ReceiverCalls calls{&stack,loopAddress};
   if(!system(r.r[0],stack)&&!calls(r.r[0],r,read,writes)){issue=Status::unsupportedCallback;return;}
   if(status()!=Status::applied)return;
  }
  ++cursor.callbacks;
 }
};
} // namespace detail
// The forced Single loader replays a subset of the same default receivers.
// The caller has already selected the table value and reached the receiver.
// No value means this system owner does not implement the selected entry.
template<class Read,class Writes>
std::optional<Status> systemReceiver(unsigned entry,Registers& registers,const Read& read,Writes& writes,
                                    const ReturnStack& actualStack,unsigned actualLoopAddress)noexcept {
 if(!actualStack.valid()||!actualStack.size||actualLoopAddress>0xffffffu)return Status::invalidInput;
 auto next=registers;auto pending=writes;
 Cursor unused;
 detail::Machine<Read,Writes> machine{read,pending,next,unused,actualStack,actualLoopAddress};
 if(!machine.system(entry,actualStack))return std::nullopt;
 const auto status=machine.status();
 if(status==Status::applied){registers=next;writes=pending;}
 return status;
}
// Native P52F34, split only at actual prototype/setup/callback boundaries.
// Caller publishes each successful journal before the next step, against the
// SAME canonical RAM. This keeps every receiver/queue event ordered and each
// fallible stage atomic, without an oversized whole-boot stack transaction.
// Input stack/LA are the actual52F34 entry context. No hardware responses,
// firmware instructions, preset defaults or successful unknown calls are used.
template<class Read,class Writes>Status step(Cursor& cursor,Registers& registers,const Read& read,Writes& writes,Result& result,
        const ReturnStack& actualEntryStack,std::optional<unsigned> actualLoopAddress,unsigned callbackLimit=1024)noexcept {
 if(!actualEntryStack.valid()||(actualLoopAddress&&*actualLoopAddress>0xffffffu)||!callbackLimit||unsigned(cursor.stage)>unsigned(Stage::complete))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto pending=writes;auto q=registers;auto next=cursor;Result returned;
 detail::Machine<Read,Writes> machine{read,pending,q,next,actualEntryStack,actualLoopAddress};
 switch(next.stage){
 case Stage::firstPrototype:machine.prototype();next.stage=Stage::firstSetup;break;
 case Stage::firstSetup:machine.setup(true);break;
 case Stage::firstCatalog:case Stage::secondCatalog:machine.callback(callbackLimit,returned);break;
 case Stage::secondSetup:machine.setup(false);break;
 case Stage::lastPrototype:machine.prototype();next.stage=Stage::complete;break;
 case Stage::complete:return Status::invalidInput;
 }
 if(machine.status()!=Status::applied)return machine.status();
 returned.complete=next.stage==Stage::complete;cursor=next;registers=q;writes=pending;result=returned;return Status::applied;
}
} // namespace virion::ti2::canonical_boot_defaults

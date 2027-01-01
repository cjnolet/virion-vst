#pragma once
#include "ti2_canonical_held_note.hpp"
#include "ti2_canonical_midi_output.hpp"
#include <utility>

namespace virion::ti2::midi_router {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Registers=canonical_registers::State;using Journal=program_context::Journal;
constexpr I unit=I{1}<<24;
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedAddressing,downstreamRejected,budgetExceeded};
enum class Entry:unsigned {queued52CAD=0x52cad,mirror5231D=0x5231d};
struct State {Registers registers{};std::optional<Word> transmitControl{};};
namespace detail {
inline bool valid(const Registers& r)noexcept {
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.n[i]>0xffffffu||r.m[i]>0xffffffu)return false;
 for(auto v:{r.x0,r.x1,r.y0,r.y1})if(!wave_cache::word(v))return false;
 return r.a>=-(I{1}<<55)&&r.a<(I{1}<<55)&&r.b>=-(I{1}<<55)&&r.b<(I{1}<<55);
}
template<class Read,class Calls>class Router final {
public:
 Router(const Read& read,Calls& calls,Journal& writes,State& state)noexcept:read_(read),calls_(calls),writes_(writes),state_(state),q(state.registers){}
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
 bool call(unsigned entry)noexcept {
  if(status!=Status::applied)return false;
  const auto read=[&](Space area,unsigned at)->std::optional<Word>{const auto v=get(area,at);return status==Status::applied?std::optional<Word>{v}:std::nullopt;};
  if(entry>0xbffffu){status=Status::invalidAddress;return false;}
  if(!calls_(entry,state_,read,writes_)){if(status==Status::applied)status=Status::downstreamRejected;return false;}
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
  q.r[5]=arpeggiator::bits(x(q.r[2]));if(!messagePrograms())return false;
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
   if(!call(q.r[5]))return false;q.a=I(x(0x54137))*unit;q.r[1]=arpeggiator::bits(x(0x54132));if(q.a)return status==Status::applied;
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
  q.x0=0;put(0x54137,0);put(0x482e6,arpeggiator::store(q.r[1]));if(!call(q.r[2]))return false;
  q.b=I(x(0x54137))*unit;q.r[1]=arpeggiator::bits(x(0x482e6));
  if(!q.b){
   if(!selectPartProgram())return false;
   while(status==Status::applied){
    if(!spend()||!nextProgram())return false;q.x1=x(0x54136);
    if(!q.a){if(!restorePart())return false;break;}
    q.b=I(x(q.r[1]+2))*unit;if(q.b!=I(q.x1)*unit)continue;
    if(!restorePart())return false;q.r[2]=arpeggiator::bits(x(0x482c3));q.y0=x(0x482bc);q.a=I(q.y0)*unit;q.y1=x(0x482bb);
    put(1,arpeggiator::store(q.r[1]));if(!writes_.stage(wave_cache::key(Space::y,1),arpeggiator::store(q.r[4]))){status=Status::capacity;return false;}
    if(!call(q.r[2]))return false;q.r[1]=arpeggiator::bits(x(0x54132));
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
  q.m[6]=q.m[0];q.a=I(arpeggiator::store(q.m[6]))*unit;if(!receive())return false;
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
   q.a=I(q.y0)*unit;q.y1=x(0x482bb);if(!call(q.r[2]))return false;
  }
  return false;
 }
private:
 const Read& read_;Calls& calls_;Journal& writes_;State& state_;Registers& q;unsigned remaining_=0;
};
} // namespace detail
// Native P52CAD,5231D,54FA5,54F3C and5605B routing composition. Calls supplies
// the actual indirect R5 message or R2 part handler; it must be an allocation-free value policy and stage into this
// same journal. Missing downstream processing rejects; it is never a no-op.
// Entry B is the actual signed24 protocol status with zero fractional word.
// Flags/stack and unqualified downstream register effects remain caller-owned.
template<class Read,class Calls>Status process(Entry entry,State& state,const Read& read,Journal& writes,
                                               Calls& calls,unsigned retainedVisitBudget)noexcept {
 if(entry!=Entry::queued52CAD&&entry!=Entry::mirror5231D)return Status::invalidInput;
 if(!detail::valid(state.registers)||state.registers.b%unit||(state.transmitControl&&!wave_cache::word(*state.transmitControl)))return Status::invalidInput;
 for(unsigned r:{0u,1u,4u})if((state.registers.m[r]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
 auto next=state;auto pending=writes;auto downstream=calls;detail::Router<Read,Calls> router(read,downstream,pending,next);
 if(!(entry==Entry::queued52CAD?router.run(retainedVisitBudget):router.runMirror(retainedVisitBudget)))return router.status;
 state=next;writes=pending;calls=std::move(downstream);return Status::applied;
}
template<class Read,class Calls>Status process(State& state,const Read& read,Journal& writes,Calls& calls,unsigned retainedVisitBudget)noexcept {
 return process(Entry::queued52CAD,state,read,writes,calls,retainedVisitBudget);
}
} // namespace virion::ti2::midi_router

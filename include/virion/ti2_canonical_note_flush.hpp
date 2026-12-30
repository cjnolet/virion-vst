#pragma once
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::note_flush {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;
enum class Status {applied,missingWord,invalidRegister,invalidAddress,unsupportedAddressMode,capacity,receiver};
struct Registers {
 unsigned r1=0,r4=0;std::optional<unsigned> r2;unsigned r5=0,n5=0;
 Word y1=0,y0=0;
 // Actual M5 is a required machine input. P51AA9 changes N5, never M5.
 unsigned m5=0;
 std::optional<unsigned> m4{};unsigned n4=0;
 // Actual callback context, unknown until supplied by the executing caller.
 std::optional<Word> r3{},r6{},m0{},m1{},m6{};
};
// Exact P51AA9..51ACC. The16 hardware-loop iterations are distinct from the
// callback-reloaded absolute record cursor. A callback can redirect that cursor
// and change L3/X0 before the original epilogue restores them.
// Callback(Registers&, actualDescriptor, forwardingRead, pendingJournal)->bool
// is the actual synchronous CB4 continuation, never another queue owner.
template<class Read,class Callback>
Status process(Registers& registers,const Read& original,Journal& writes,Callback&& callback)noexcept {
 if(registers.r1>0xffffff||registers.r4>0xffffff||(registers.r2&&*registers.r2>0xffffff)||registers.m5>0xffffff||(registers.m4&&*registers.m4>0xffffff)||!wave_cache::word(registers.y1)||!wave_cache::word(registers.y0))return Status::invalidRegister;
 for(const auto* value:{&registers.r3,&registers.r6,&registers.m0,&registers.m1,&registers.m6})if(*value&&!wave_cache::word(**value))return Status::invalidRegister;
 auto pending=writes;auto r=registers;Status status=Status::applied;
 const auto get=[&](Space area,unsigned at)->std::optional<Word>{
  if(status!=Status::applied)return {};
  if(at>0xbffff){status=Status::invalidAddress;return {};}
  auto value=pending.latest(wave_cache::key(area,at));if(!value)value=original(area,at);
  if(!value||!wave_cache::word(*value)){status=Status::missingWord;return {};}return value;
 };
 const auto put=[&](Space area,unsigned at,Word value){
  if(status!=Status::applied)return false;
  if(at>0xbffff){status=Status::invalidAddress;return false;}
  if(!wave_cache::word(value)){status=Status::invalidRegister;return false;}
  if(!pending.stage(wave_cache::key(area,at),value)){status=Status::capacity;return false;}return true;
 };
 const auto move=[&](int delta){
  const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r5,delta<0?-delta:delta,r.m5,
      delta<0?dsp_lab::runtime::AddressDirection::subtract:dsp_lab::runtime::AddressDirection::add);
  if(!next){status=Status::unsupportedAddressMode;return;}r.r5=*next;
 };
 const auto mapPart=[&](){
  r.n4=0x169;
  if(r.r1<0x4000){r.r4=r.r1;return true;}
  if(!r.m4){status=Status::missingWord;return false;}
  const auto mapped=dsp_lab::runtime::advanceDsp56300Address24(r.r1,0x169,*r.m4,dsp_lab::runtime::AddressDirection::add);
  if(!mapped){status=Status::unsupportedAddressMode;return false;}r.r4=*mapped;return true;
 };
 const auto registerWord=[](unsigned bits){return Word(dsp_lab::sign_extend(bits&0xffffffu,24));};
 r.r5=0x49951;r.n5=2;
 if(!put(Space::x,0,registerWord(r.r1))||!put(Space::x,3,r.y1)||!put(Space::y,3,r.y0))return status;
 for(unsigned iteration=0;iteration<16;++iteration){
  const auto active=get(Space::x,r.r5);if(!active)return status;move(2);
  const auto owner=get(Space::x,r.r5);if(!owner)return status;move(1);
  if(*active){
   const auto part=get(Space::x,0);if(!part)return status;
   if(*owner==*part){
    if(!mapPart())return status;
    const auto descriptor=get(Space::x,r.r5);if(!descriptor)return status;r.r2=unsigned(*descriptor)&0xffffffu;move(2);
    const auto target=get(Space::x,r.r5);if(!target)return status;r.y0=*target;move(-1);
    if(!put(Space::x,r.r5,*target))return status;move(-2);move(-2);
    if(!put(Space::x,r.r5,0))return status;move(1);
    if(!put(Space::y,0x481a2,registerWord(r.r5)))return status;
    if(!callback(r,*r.r2,get,pending))return Status::receiver;
    const auto cursor=get(Space::y,0x481a2);if(!cursor)return status;r.r5=unsigned(*cursor)&0xffffffu;r.n5=2;
    move(2);
   }
  }
  move(2);move(2);
 }
 const auto part=get(Space::x,0),pitch=get(Space::x,3),velocity=get(Space::y,3);if(!part||!pitch||!velocity)return status;
 r.r1=unsigned(*part)&0xffffffu;if(!mapPart())return status;r.y1=*pitch;r.y0=*velocity;
 if(status!=Status::applied)return status;registers=r;writes=pending;return Status::applied;
}
} // namespace virion::ti2::note_flush

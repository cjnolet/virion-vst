#pragma once
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_integer.hpp>

namespace virion::ti2::canonical_source_init {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;
using I=std::int64_t;
enum class Status {applied,missingWord,invalidAddress,capacity,unsupportedEntry};
struct ClockResult {unsigned r1=0,r4=0,r2=0,n1=0x10,n2=3;std::optional<unsigned> r0{};Word y1=0,y0=0;};
inline unsigned bits(Word value)noexcept{return program_context::bits(value);}
inline Word wrap(I value)noexcept{return Word(dsp_lab::sign_extend(std::uint64_t(value)&0xffffffu,24));}
inline Word transfer(I value)noexcept{return dsp_lab::runtime::floorShiftClampI64x2<24,24>({value,0})[0];}
// Exact P56119/P56125: the input is the actual program R1. P257 resolves its
// part through X(R1+3E), and P24C selects the final program. The ratio table and
// tempo pair are read from the current canonical epoch, never an immutable
// resource copy. No host musical time or second phase history is introduced.
template<class Read> Status alignClock(unsigned program,Word y1,Word y0,const Read& original,Journal& output,ClockResult& result)noexcept {
 if(program>0xbffff-0x3e||!wave_cache::word(y1)||!wave_cache::word(y0))return Status::invalidAddress;
 auto pending=output;Status status=Status::applied;
 const auto get=[&](Space space,unsigned at)->std::optional<Word>{
  if(at>0xbffff){status=Status::invalidAddress;return {};}
  if(auto value=pending.latest(wave_cache::key(space,at)))return value;
  auto value=original(space,at);if(!value||!wave_cache::word(*value)){status=Status::missingWord;return {};}return value;
 };
 const auto put=[&](Space space,unsigned at,Word value){
  if(at>0xbffff){status=Status::invalidAddress;return false;}
  if(!pending.stage(wave_cache::key(space,at),value)){status=Status::capacity;return false;}return true;
 };
 const auto pointer=get(Space::x,program+0x3e);if(!pointer)return status;const unsigned part=bits(*pointer),partY=program_context::partY(part);
 if(part<0x24||part>0xbffff-0x126||partY>0xbffff-0x10)return Status::invalidAddress;
 if(!put(Space::x,0,Word(part))||!put(Space::y,0,Word(partY))||!put(Space::x,0,Word(part)))return status;
 ClockResult next;next.r1=part;next.r4=partY;next.y1=y1;next.y0=y0;
 for(unsigned lane=0;lane<3;++lane){
  const unsigned base=part+8*lane,baseY=program_context::partY(base);next.r1=base;next.r4=baseY;next.r2=0x56148;
  const auto divisor=get(Space::y,baseY-0x24);if(!divisor)return status;if(!*divisor)continue;
  bool found=false;Word high=0,low=0;
  for(unsigned row=0x56148;row<=0xbffff-2;row+=3){
   const auto candidate=get(Space::x,row);if(!candidate)return status;
   if(*candidate!=*divisor)continue;
   const auto hi=get(Space::x,row+1),lo=get(Space::x,row+2);if(!hi||!lo)return status;high=*hi;low=*lo;next.r2=row+1;found=true;break;
  }
  if(!found)return Status::invalidAddress;
  const auto tempoHi=get(Space::x,0x53eb7),tempoLo=get(Space::x,0x53eb8);if(!tempoHi||!tempoLo)return status;
  const auto u=[](Word value){return I(bits(value));};
  auto accumulator=2*u(low)*u(*tempoLo);
  accumulator=dsp_lab::runtime::detail::floorShiftI64<24>(accumulator)+2*I(high)*u(*tempoLo);
  accumulator+=2*I(*tempoHi)*u(low);
  accumulator=dsp_lab::runtime::detail::floorShiftI64<24>(accumulator)+2*I(high)*I(*tempoHi);
  const auto fraction=unsigned(accumulator)&0xffffffu;
  next.r0=base-0x22;next.y1=*tempoHi;next.y0=*divisor;
  if(!put(Space::x,base-0x21,wrap(I(fraction)+0x800000))||
     !put(Space::x,base-0x24,transfer(I(*divisor)*0x1000000-2*I(*divisor)*(fraction>>1))))return status;
 }
 const auto read=[&](Space space,unsigned at){return get(space,at);};program_context::Selection selected;
 const auto selectedStatus=program_context::select24C(part,read,pending,selected);
 if(selectedStatus!=program_context::Status::applied)return selectedStatus==program_context::Status::capacity?Status::capacity:selectedStatus==program_context::Status::invalidAddress?Status::invalidAddress:Status::missingWord;
 if(selected.rawDescriptor&&selected.rawDescriptor!=0x1f38)next.r2=0x1f38;
 next.r1=selected.r1;output=pending;result=next;return Status::applied;
}
// Structural adapter for the canonical note owner's mutable Call. Its logical
// part identity is unchanged; program and Y1/Y0 are the actual returned words.
struct ClockOwner {
 template<class Call,class Read>bool operator()(Call& call,const Read& read,Journal& writes)const noexcept {
  if(call.entry!=0x56119)return false;ClockResult returned;
  if(alignClock(call.program,call.pitch,call.velocity,read,writes,returned)!=Status::applied)return false;
  call.program=returned.r1;call.pitch=returned.y1;call.velocity=returned.y0;return true;
 }
};
} // namespace virion::ti2::canonical_source_init

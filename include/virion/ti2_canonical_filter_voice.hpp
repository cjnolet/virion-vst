#pragma once
#include "ti2_program_context.hpp"
#include "ti2_filter.hpp"
#include "ti2_canonical_registers.hpp"
#include "ti2_fx_oscillator.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>

namespace virion::ti2::canonical_filter {
using Word=program_context::Word;using Space=program_context::Space;
using Journal=program_context::Journal;using I=std::int64_t;
constexpr I unit=I{1}<<24;
enum class Status {applied,missingWord,invalidAddress,capacity,invalidCount,unsupportedInstruction,unsupportedEntry};
// Actual original register words. Only the documented registers are outputs;
// condition-code flags are not supplied by this component boundary.
using Registers=canonical_registers::State;
namespace detail {
inline Word transfer(I a)noexcept{return dsp_lab::runtime::floorShiftClampI64x2<24,24>({a,0})[0];}
inline I wrap(I a)noexcept{return fx_oscillator::wrap56(a);}
inline I shifted(I a,unsigned n)noexcept{return dsp_lab::sign_extend((std::uint64_t(a)<<n)&0xffffffffffffffULL,56);}
template<class Read,class Advance,class WriteJournal=Journal>struct Visit {
 const Read& original;const Advance& advance;WriteJournal& writes;Registers& q;Status status=Status::applied;
 std::optional<Word> read(Space s,unsigned at)noexcept{
  if(status!=Status::applied)return {};if(at>0xbffff){status=Status::invalidAddress;return {};}
  if(auto value=writes.latest(wave_cache::key(s,at)))return value;
  const auto value=original(s,at);if(!value||!wave_cache::word(*value)){status=Status::missingWord;return {};}return value;
 }
 Word get(Space s,unsigned at)noexcept{auto value=read(s,at);return value?*value:0;}
 bool put(Space s,unsigned at,Word value)noexcept{
  if(status!=Status::applied)return false;if(at>0xbffff||!wave_cache::word(value)){status=Status::invalidAddress;return false;}
  if(!writes.stage(wave_cache::key(s,at),value)){status=Status::capacity;return false;}return true;
 }
 unsigned offset(unsigned which,int displacement)noexcept{
  if(status!=Status::applied)return 0;const auto next=advance(q.r[which],displacement,q.m[which]);
  if(!next||*next>0xffffffu){status=Status::invalidAddress;return 0;}return *next;
 }
 Word getAt(Space space,unsigned which,int displacement)noexcept{return get(space,offset(which,displacement));}
 bool putAt(Space space,unsigned which,int displacement,Word value)noexcept{return put(space,offset(which,displacement),value);}
 bool move(unsigned which,int displacement)noexcept{
  if(status!=Status::applied)return false;
  const auto next=advance(q.r[which],displacement,q.m[which]);
  if(!next||*next>0xffffffu){status=Status::invalidAddress;return false;}q.r[which]=*next;return true;
 }
 bool valid()noexcept{
  for(unsigned i=0;i<8;++i)if(q.r[i]>0xffffffu||q.m[i]>0xffffffu||q.n[i]>0xffffffu){status=Status::invalidAddress;return false;}
  for(auto w:{q.x0,q.x1,q.y0,q.y1})if(!wave_cache::word(w)){status=Status::invalidAddress;return false;}
  if(q.a<-(I{1}<<55)||q.a>=(I{1}<<55)||q.b<-(I{1}<<55)||q.b>=(I{1}<<55)){status=Status::invalidAddress;return false;}return true;
 }
 // P1A8/P1AA live interpolation. The original scratch store and R4
 // postincrement/restore are observable, including mutable table neighborhoods.
 bool interpolate()noexcept{
  if(!put(Space::y,0x4847a,Word(q.r[4])))return false;
  q.r[4]=program_context::bits(transfer(q.a));q.x1=Word((std::uint64_t(q.a)&0xffffffu)>>1);
  q.x0=get(Space::y,q.r[4]);if(!move(4,1))return false;
  q.a=I(q.x0)*unit-2*I(q.x1)*q.x0;q.x0=get(Space::y,q.r[4]);q.a+=2*I(q.x1)*q.x0;
  q.r[4]=program_context::bits(get(Space::y,0x4847a));return status==Status::applied;
 }
 // P143 uses current Y5BA8A ordinates and the caller's actual M6. The
 // final shift uses the low six bits of the actual signed register word.
 bool exponential()noexcept{
  q.x1=0x555555;q.x0=transfer(q.a);q.b=I(0x2aaaab)*unit+2*I(q.x1)*q.x0;q.x1=0x20;
  q.b=dsp_lab::runtime::detail::floorShiftI64<18>(q.b);
  q.a=I(0x5ba8a)*unit;q.x0=Word(std::uint64_t(q.b)&0xffffffu);q.a+=2*I(q.x1)*program_context::bits(q.x0);q.x1=0x1f;
  q.r[6]=program_context::bits(transfer(q.a));const auto fraction=Word((std::uint64_t(q.a)&0xffffffu)>>1);
  q.b=-I(Word(dsp_lab::sign_extend((std::uint64_t(q.b)>>24)&0xffffffu,24)))*unit+I(q.x1)*unit;
  q.x0=get(Space::y,q.r[6]);if(!move(6,1))return false;q.a=I(q.x0)*unit;q.x1=fraction;
  q.a-=2*I(q.x1)*q.x0;q.x0=get(Space::y,q.r[6]);q.a+=2*I(q.x1)*q.x0;q.x1=transfer(q.b);
  const auto shift=program_context::bits(q.x1)&63u;q.a=shift>=56?(q.a<0?-1:0):filterFloor(q.a,I{1}<<shift);
  return status==Status::applied;
 }
 // P A3E/A4B marshal the original ten-word expanded state into/out of
 // L10..13/Y14/Y15. No second physical history owner is introduced.
 bool marshal(bool load)noexcept{
  q.r[5]=0x10;
  if(load){if(!put(Space::y,0x46acf,Word(q.r[2])))return false;}
  else q.r[2]=program_context::bits(get(Space::y,0x46acf));
  for(unsigned row=0;row<4;++row){
   if(load){q.x1=get(Space::x,q.r[2]);if(!move(2,1))return false;q.x0=get(Space::x,q.r[2]);if(!move(2,1))return false;
    if(!put(Space::x,q.r[5],q.x1)||!put(Space::y,q.r[5],q.x0)||!move(5,1))return false;
   }else{q.x1=get(Space::x,q.r[5]);q.x0=get(Space::y,q.r[5]);if(!move(5,1)||!put(Space::x,q.r[2],q.x1)||!move(2,1)||!put(Space::x,q.r[2],q.x0)||!move(2,1))return false;}
  }
  if(load){q.x1=get(Space::x,q.r[2]);if(!move(2,1))return false;q.x0=get(Space::x,q.r[2]);if(!move(2,1)||!put(Space::y,q.r[5],q.x1)||!move(5,1)||!put(Space::y,q.r[5],q.x0)||!move(5,1))return false;}
  else{q.x1=get(Space::y,q.r[5]);if(!move(5,1))return false;q.x0=get(Space::y,q.r[5]);if(!move(5,1)||!put(Space::x,q.r[2],q.x1)||!move(2,1)||!put(Space::x,q.r[2],q.x0)||!move(2,1))return false;}
  return status==Status::applied;
 }
 bool moogControls()noexcept{
  q.a=shifted(I(getAt(Space::y,4,0x26))*unit,1)-I(0x800000)*unit;if(q.a<0)q.a=0;
  q.x0=-0x800000;q.y0=transfer(q.a);q.r[5]=q.r[6];q.m[5]=q.m[6];q.m[6]=q.m[0];
  q.a=I(0x120000)*unit;q.x0=0x60000;q.a+=2*I(q.y0)*q.x0;q.y1=transfer(q.a);
  q.a-=I(q.x0)*unit;q.x0=0x3c0000;q.a-=I(q.x0)*unit;q.x0=get(Space::y,0x17);q.a+=I(q.x0)*unit;
  if(!exponential()||!put(Space::y,0x3d,transfer(q.a)))return false;
  q.a=I(get(Space::y,0x17))*unit-I(q.y1)*unit;if(!exponential()||!put(Space::y,0x3e,transfer(q.a)))return false;
  q.a=I(get(Space::y,0x17))*unit-I(0x180000)*unit+2*I(q.y1)*unit-2*I(0x120000)*unit;
  if(!exponential()||!put(Space::y,0x35,transfer(q.a)))return false;
  q.r[6]=q.r[5];q.m[6]=q.m[5];q.m[5]=q.m[0];
  q.b=shifted(I(get(Space::y,0x46ac9)-0x100)*unit,10)-I(0x28000)*unit;
  q.a=I(get(Space::y,0x17))*unit;q.y0=0x34b4b5;q.x0=transfer(q.b);q.a-=2*I(q.y0)*q.x0;q.x0=0x3c0000;q.a+=2*I(q.y0)*q.x0;
  q.x0=get(Space::y,0x46acb);if(q.a>I(q.x0)*unit)q.a=I(q.x0)*unit;
  q.y0=0x10;q.x0=transfer(q.a);q.a=I(0x5a7e2)*unit+2*I(q.y0)*q.x0;
  if(!interpolate()||!put(Space::y,0x34,transfer(q.a)))return false;
  q.a=I(0x5a7fb)*unit;q.y1=0x10;q.x0=transfer(q.b);q.a+=2*I(q.x0)*q.y1;
  q.r[5]=program_context::bits(transfer(q.a));q.x1=Word((std::uint64_t(q.a)&0xffffffu)>>1);
  const auto coordinate=q.x0;q.x0=get(Space::y,q.r[5]);if(!move(5,1))return false;
  q.a=I(coordinate)*unit+I(q.x0)*unit-2*I(q.x1)*q.x0;q.x0=get(Space::y,q.r[5]);q.a+=2*I(q.x1)*q.x0;
  q.y1=0x555555;q.b=I(0x2aaaab)*unit;q.x0=transfer(q.a);q.b+=2*I(q.x0)*q.y1;q.x1=0x20;q.x0=get(Space::y,0x17);
  if(q.b>=I(0x800000)*unit||q.b< -I(0x800000)*unit)q.b=I(q.x0)*unit;
  q.b=dsp_lab::runtime::detail::floorShiftI64<19>(q.b);
  q.a=I(0x5ba8a)*unit;q.x0=Word(std::uint64_t(q.b)&0xffffffu);q.a+=2*I(q.x1)*program_context::bits(q.x0);q.y0=0xf;
  q.r[5]=program_context::bits(transfer(q.a));const auto fraction=Word((std::uint64_t(q.a)&0xffffffu)>>1);
  q.b=-I(Word(dsp_lab::sign_extend((std::uint64_t(q.b)>>24)&0xffffffu,24)))*unit+I(q.y0)*unit;
  q.x0=get(Space::y,q.r[5]);if(!move(5,1))return false;q.a=I(q.x0)*unit;q.x1=fraction;
  q.a-=2*I(q.x1)*q.x0;q.x0=get(Space::y,q.r[5]);q.a+=2*I(q.x1)*q.x0;q.y0=transfer(q.b);
  const auto shift=program_context::bits(q.y0)&63u;q.a=shift>=56?(q.a<0?-1:0):filterFloor(q.a,I{1}<<shift);
  q.y0=transfer(q.a);q.a=I(get(Space::y,0x17)-q.y0)*unit;q.y1=transfer(q.a);
  q.x0=get(Space::y,0x35);q.b=2*I(q.y0)*q.x0;q.x0=get(Space::y,0x34);q.a=2*I(q.y0)*q.x0;q.x1=get(Space::y,0x3e);
  if(!put(Space::y,0x3a,transfer(q.b)))return false;q.b=2*I(q.x1)*q.y0;
  return put(Space::y,0x3b,transfer(q.a))&&put(Space::y,0x3c,transfer(q.b));
 }
 bool firstControls(bool classic)noexcept{
  q.y0=getAt(Space::x,0,0x2f);q.r[2]=program_context::bits(get(Space::y,2));q.n[2]=0x13;
  q.x0=get(Space::y,8);q.y1=getAt(Space::x,1,0x18);q.b=2*I(q.x0)*q.y1;if(!move(2,0x13))return false;
  q.a=I(getAt(Space::x,1,0x14))*unit;q.x0=get(Space::x,q.r[2]);if(!move(2,1))return false;q.y1=transfer(q.b);
  q.b=2*I(q.x0)*q.y1;q.x0=get(Space::y,q.r[2]);if(!move(2,1))return false;q.b+=I(q.x0)*unit;
  q.x0=getAt(Space::x,1,-0xa);q.x1=getAt(Space::y,4,0x14);q.b+=4*I(q.x1)*q.x0;q.a+=q.b;q.x0=get(Space::y,0xc);
  q.y1=getAt(Space::x,1,0x1a);q.a+=2*I(q.x0)*q.y1;q.y1=0x44a000;q.x0=get(Space::x,0x484b7);
  q.b=shifted(2*I(q.x0)*q.y1,1);q.a+=q.b;q.y1=0x1e00;if(q.a<0)q.a=0;
  q.x0=transfer(q.a);q.a=I(0x100)*unit+2*I(q.x0)*q.y1;q.x1=get(Space::y,0xb);q.b=I(getAt(Space::x,1,0x1b))*unit;
  q.x0=getAt(Space::x,1,0x1c);if(!put(Space::y,0x46ac9,transfer(q.a)))return false;q.b+=2*I(q.y0)*q.x0;
  q.x0=getAt(Space::x,1,0x1d);q.b+=2*I(q.x1)*q.x0;q.x0=0xac5;q.y1=0x500000;if(q.b<0)q.b=0;
  q.a=I(getAt(Space::x,1,0x20))*unit;q.x0=transfer(q.b);
  if(classic&&transfer(q.a)==0xac5)q.b=2*I(q.x0)*q.y1;
  return put(Space::y,0x46acb,transfer(q.b));
 }
 bool moog()noexcept{return firstControls(false)&&marshal(true)&&tap()&&moogControls()&&core();}
 // P50179/P50184. R6 is advanced under its actual M6, including the final
 // advance: a linear pointer need not return to its initial source address.
 bool exchange(unsigned count)noexcept{
  q.n[0]=count;
  for(unsigned i=0;i<count;++i){q.x1=get(Space::x,q.r[6]);q.x0=get(Space::y,q.r[6]);
   if(!put(Space::x,q.r[6],q.x0)||!put(Space::y,q.r[6],q.x1)||!move(6,1))return false;
  }return status==Status::applied;
 }
 bool tap()noexcept{
  // P5013A consumes actual immutable code templates but writes mutable sites.
  // They are in external P/X/Y shared RAM, so journal keys retain that alias.
  q.a=I(getAt(Space::x,1,0x20))*unit;
  q.x1=get(Space::x,0x50177);q.x0=0;
  if(transfer(q.a)==0x50201){const auto count=get(Space::y,0x4856c);if(status!=Status::applied)return false;if(count<1||count>512){status=Status::invalidCount;return false;}if(!exchange(unsigned(count)))return false;q.x1=get(Space::x,0x50178);q.x0=0;}
  q.a=I(getAt(Space::y,4,0x1d))*unit-I(0x40000)*unit;
  const auto selector=q.a==0?0:q.a==I(0x10000)*unit?1:q.a==I(0x20000)*unit?2:q.a>=I(0x30000)*unit?3:0;
  constexpr unsigned sites[]{0x500b0,0x500b4,0x500b8,0x500bd};
  for(unsigned i=0;i<4;++i)if(!put(Space::x,sites[i],i==unsigned(selector)?q.x1:0))return false;
  return status==Status::applied;
 }
 bool output(unsigned site)noexcept{
  const auto instruction=read(Space::x,site);if(!instruction)return false;
  const auto opcode=program_context::bits(*instruction);if(!opcode)return true;
  if(opcode!=0x565a00&&opcode!=0x5e5a00){status=Status::unsupportedInstruction;return false;}
  return put(opcode==0x565a00?Space::x:Space::y,q.r[2],transfer(q.a))&&move(2,1);
 }
 // P50088..500BF, two substeps per authored source word. Every parallel
 // transfer uses the preceding accumulator and every ASL15 wraps signed56.
 bool core()noexcept{
  const auto count=get(Space::y,0x4856c);if(status!=Status::applied)return false;if(count<1||count>512){status=Status::invalidCount;return false;}
  q.a=I(get(Space::y,0x4a))*unit;q.b=I(get(Space::y,0x4b))*unit;
  q.a=wrap(q.a+q.b);q.x0=get(Space::y,0x14);
  q.b=wrap(q.a+dsp_lab::runtime::detail::floorShiftI64<1>(q.b));
  if(!put(Space::y,0x4a,Word(dsp_lab::sign_extend((std::uint64_t(q.a)>>24)&0xffffffu,24)))||
     !put(Space::y,0x4b,Word(dsp_lab::sign_extend((std::uint64_t(q.b)>>24)&0xffffffu,24))))return false;
  q.a=dsp_lab::runtime::detail::floorShiftI64<14>(q.a)+I(q.x0)*unit;
  q.b=I(get(Space::y,q.r[6]))*unit;q.x1=get(Space::y,0x10);q.b+=I(q.x1)*unit;
  q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);q.n[0]=unsigned(count);q.r[2]=q.r[6];q.x0=transfer(q.b);q.x1=get(Space::y,0x3a);
  for(unsigned row=0;row<unsigned(count);++row){
   for(unsigned sub=0;sub<2;++sub){
    const auto previous=q.a;q.a=2*I(q.x1)*q.x0;q.x0=transfer(previous);
    q.x1=get(Space::y,0x3b);q.a-=2*I(q.x1)*q.x0;q.x1=get(Space::y,0x11);
    q.a+=2*I(q.y1)*q.x1;if(!put(Space::y,0x14,q.x0))return false;q.x1=get(Space::y,0x3d);
    q.x0=transfer(q.a);q.a=2*I(q.x1)*q.x0;if(!put(Space::y,0x11,q.x0))return false;
    q.a=shifted(q.a,15);q.x0=transfer(q.a);q.a=2*I(q.x0)*unit;
    if(sub) {q.b=I(get(Space::y,q.r[6]))*unit;if(!move(6,1))return false;}
    q.x1=get(Space::y,0x3c);
    if(q.x0>0)q.a-=2*I(q.x0)*q.x0;
    else if(q.x0<0)q.a+=2*I(q.x0)*q.x0;
    q.x0=get(Space::y,0x12);if(sub&&!output(0x500b0))return false;
    const auto shaped=transfer(q.a);q.a=2*I(q.x0)*q.y1;q.x0=shaped;q.a+=2*I(q.x1)*q.x0;q.x1=get(Space::y,0x13);
    if(sub&&!output(0x500b4))return false;
    const auto stage2=transfer(q.a);q.a=2*I(q.y1)*q.x1;q.x0=stage2;
    q.a+=2*I(q.y0)*q.x0;if(!put(Space::y,0x12,q.x0))return false;q.x1=get(Space::y,0x14);
    if(sub&&!output(0x500b8))return false;
    const auto stage3=transfer(q.a);q.a=2*I(q.y1)*q.x1;q.x0=stage3;
    q.a+=2*I(q.y0)*q.x0;
    if(sub){
     q.x1=get(Space::y,q.r[6]);const auto prior=q.b;q.b+=I(q.x1)*unit;
     if(!put(Space::y,0x10,transfer(prior)))return false;q.b=dsp_lab::runtime::detail::floorShiftI64<1>(q.b);
     if(!put(Space::y,0x13,q.x0)||!output(0x500bd))return false;
     q.x1=get(Space::y,0x3a);q.x0=transfer(q.b);
    }else{
     if(!put(Space::y,0x13,q.x0))return false;
     q.x0=get(Space::y,q.r[6]);q.x1=get(Space::y,0x3a);
    }
   }
  }
  if(!put(Space::y,0x14,transfer(q.a)))return false;
  // P500C1..500CB post-routing is separate from the nonlinear recurrence.
  q.a=I(getAt(Space::x,1,0x20))*unit;
  if(transfer(q.a)==0x50201&&!exchange(unsigned(count)))return false;
  q.a=I(getAt(Space::y,4,0x1d))*unit-I(0x40000)*unit;
  if(q.a==0){
   q.x0=get(Space::y,0x3e);q.y0=0x5a7efa;q.a=2*I(q.y0)*q.x0;
   const auto pairs=get(Space::y,0x4856e);if(status!=Status::applied)return false;if(pairs<1||pairs>512){status=Status::invalidCount;return false;}q.n[0]=unsigned(pairs);q.y0=transfer(q.a);
   for(unsigned row=0;row<unsigned(pairs);++row){
    q.x0=get(Space::x,q.r[6]);if(!move(6,1))return false;const auto first=q.x0;
    q.x0=get(Space::x,q.r[6]);if(!move(6,-1))return false;
    q.a=2*I(q.y0)*first;q.b=2*I(q.y0)*q.x0;
    if(!put(Space::x,q.r[6],transfer(q.a))||!move(6,1)||!put(Space::x,q.r[6],transfer(q.b))||!move(6,1))return false;
   }
  }
  return status==Status::applied;
 }
};
} // namespace detail
// Exact P5013A selector and its optional P50179 source exchange. The caller
// supplies a maintained raw-register AGU policy; no modulo assumption is made.
template<class Read,class Advance>Status selectMoogTap(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::Visit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.tap())return v.status;output=pending;registers=next;return Status::applied;
}
// P50073..500CB starts with actual computed Y0/Y1 and Y3A..3E coefficients.
// Full P4FFD2 coefficient and state marshaling composition is upstream.
template<class Read,class Advance>Status processMoogCore(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::Visit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.core())return v.status;output=pending;registers=next;return Status::applied;
}
// Full P4FFD2 with actual A3E loading, current coefficient tables, selector,
// shared RNG/nonlinear history and post-routing. A4B writeback remains an
// explicit caller visit, matching the original filter-call boundary.
template<class Read,class Advance>Status processMoog(Registers& registers,const Read& read,Journal& output,const Advance& advance)noexcept{
 auto pending=output;auto next=registers;detail::Visit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.moog())return v.status;output=pending;registers=next;return Status::applied;
}
template<class Read,class Advance>Status marshalState(Registers& registers,const Read& read,Journal& output,const Advance& advance,bool load)noexcept{
 auto pending=output;auto next=registers;detail::Visit<Read,Advance> v{read,advance,pending,next};
 if(!v.valid()||!v.marshal(load))return v.status;output=pending;registers=next;return Status::applied;
}
} // namespace virion::ti2::canonical_filter

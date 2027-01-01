#pragma once
#include <virion/ti2_canonical_global_reset.hpp>
#include <virion/ti2_canonical_midi_router.hpp>
#include <virion/ti2_canonical_midi_controls.hpp>
#include <virion/ti2_canonical_program_lifecycle.hpp>
namespace reset_reference {
namespace c=virion::ti2::canonical_global_reset;
namespace v=virion::ti2;
template<class Read,class Program>struct Terminals {
 const Read*read;const Program*program;unsigned calls=0;
 template<class Forward>bool operator()(unsigned entry,v::midi_router::State&state,const Forward&,c::Journal&writes)noexcept {
  ++calls;switch(entry){case 0x519ba:case 0x519ce:case 0x519d6:case 0x519d9:return v::canonical_midi_controls::process(v::canonical_midi_controls::Entry(entry),state.registers,*read,*program,writes)==v::canonical_midi_controls::Status::applied;default:return false;}
 }
};
template<class Read,class Program>struct Dependencies {
 const Read*read;const Program*program;unsigned callbacks=0,mirrors=0,panics=0,allStops=0;std::optional<c::Word>transmitControl=0x40;
 template<class Forward>c::Status operator()(unsigned entry,c::Registers&r,const Forward&,c::Journal&writes)noexcept {
  if(entry==0x5231d){v::midi_router::State state{r,transmitControl};Terminals<Read,Program> terminals{read,program};const auto status=v::midi_router::process(v::midi_router::Entry::mirror5231D,state,*read,writes,terminals,4096);if(status!=v::midi_router::Status::applied)return status==v::midi_router::Status::capacity?c::Status::capacity:status==v::midi_router::Status::missingWord?c::Status::missingWord:c::Status::unsupportedCall;r=state.registers;transmitControl=state.transmitControl;callbacks+=terminals.calls;++mirrors;return c::Status::applied;}
  if(entry==0x5362b||entry==0x5360a){
   const auto first=entry==0x5362b?v::canonical_key_reset::Entry::all536E1:v::canonical_key_reset::Entry::allStop5360A;
   if(v::canonical_key_reset::process(first,r,*read,writes)!=v::canonical_key_reset::Status::applied)return c::Status::unsupportedCall;
   if(entry==0x5360a){++allStops;return c::Status::applied;}
   if(v::canonical_key_reset::process(v::canonical_key_reset::Entry::clear5332B,r,*read,writes)!=v::canonical_key_reset::Status::applied)return c::Status::unsupportedCall;
   if(!v::canonical_program_lifecycle::process(v::canonical_program_lifecycle::Entry::stopAll543B2,r,*read,writes))return c::Status::unsupportedCall;
   ++panics;return c::Status::applied;
  }
  if(entry==0x52430){v::midi_output::Context context;context.m0=v::arpeggiator::store(r.m[0]);context.m1=v::arpeggiator::store(r.m[1]);context.transmitControl=transmitControl;v::midi_output::Result out;const auto status=v::midi_output::send(v::wave_cache::transfer(r.b),r.y1,r.y0,context,*read,writes,out);if(status!=v::note_owner::Status::applied)return c::Status::unsupportedCall;r.r[0]=out.r0;r.m[0]=v::arpeggiator::bits(*out.context.m0);r.a=c::I(out.a1)*0x1000000;r.b=c::I(out.b1)*0x1000000;r.x1=out.b1;r.y1=out.y1;r.y0=out.y0;transmitControl=out.context.transmitControl;return c::Status::applied;}
  return c::Status::unsupportedCall;
 }
};
}

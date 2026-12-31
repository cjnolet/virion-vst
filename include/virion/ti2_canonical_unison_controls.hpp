#pragma once
#include "ti2_canonical_clock.hpp"

namespace virion::ti2::canonical_unison_controls {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;
using Registers=canonical_registers::State;using Status=canonical_clock::Status;
inline constexpr std::array<unsigned,4> targets{{0x5368f,0x4fba4,0x50500,0x4f6d3}};
inline constexpr bool supports(unsigned entry)noexcept{for(auto target:targets)if(entry==target)return true;return false;}
// Actual raw504..507 full-State setters. Allocation, note fanout and per-voice
// unison evolution have separate owners. No part, curve or scratch is inferred.
template<class Read,class Journal>Status process(unsigned entry,Registers& registers,const Read& read,Journal& writes)noexcept{
 if(!supports(entry))return Status::unsupportedCall;auto next=registers;auto pending=writes;
 const auto admitted=canonical_clock::process(0x101,next,read,pending);if(admitted!=Status::applied)return admitted;
 using namespace canonical_clock::detail;IO<Read,Journal> io{read,pending};
 const auto primitive=[&](unsigned target){return execute(target,next,io,canonical_clock::RejectCalls{});};
 int offset=0;
 switch(entry){
 case 0x5368f:next.x0=0x50000;if(next.a>I(next.x0)*unit)next.a=I(next.x0)*unit;offset=0x117;break;
 case 0x4fba4:next.a=wrap(I(0x46a7f)*unit+16*I(next.y0));if(!primitive(0x1a8))return io.status;next.a=half(next.a);offset=-8;break;
 case 0x50500:if(!primitive(0x1b9))return io.status;offset=0x2d;break;
 case 0x4f6d3:next.x0=0x400000;next.a=shift(wrap(next.a-I(next.x0)*unit),1);offset=-0x28;break;
 default:return Status::unsupportedCall;
 }
 const auto at=dsp_lab::runtime::advanceDsp56300Address24(next.r[4],offset,next.m[4],dsp_lab::runtime::AddressDirection::add);if(!at)return Status::invalidAddress;
 io.put(Space::y,*at,transfer(next.a));if(io.status!=Status::applied)return io.status;
 registers=next;writes=pending;return Status::applied;
}
struct ReceiverCalls{template<class Read,class Journal>bool operator()(unsigned entry,Registers& registers,const Read& read,Journal& writes)const noexcept{return supports(entry)&&process(entry,registers,read,writes)==Status::applied;}};
} // namespace virion::ti2::canonical_unison_controls

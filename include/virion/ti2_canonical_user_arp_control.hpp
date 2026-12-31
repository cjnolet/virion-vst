#pragma once
#include "ti2_canonical_clock.hpp"

namespace virion::ti2::canonical_user_arp_control {
using Word=canonical_clock::Word;using I=canonical_clock::I;
using Space=canonical_clock::Space;using Registers=canonical_registers::State;
using Status=canonical_clock::Status;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x51914||entry==0x51915;}
// The shared user-pattern receiver marks the current pattern dirty only when
// its retained high byte is clear. Pattern storage/clock execution have their
// own owners; this callback does not synthesize either from the edited byte.
template<class Read,class Journal>Status process(unsigned entry,Registers& registers,const Read& read,Journal& writes)noexcept{
 if(!supports(entry))return Status::unsupportedCall;
 auto next=registers;auto pending=writes;
 // Reuse the full carrier admission of the authenticated literal RTS owner.
 const auto admitted=canonical_clock::process(0x101,next,read,pending);
 if(admitted!=Status::applied)return admitted;
 const auto address=dsp_lab::runtime::advanceDsp56300Address24(next.r[1],0x9f,next.m[1],dsp_lab::runtime::AddressDirection::add);
 if(!address)return Status::invalidAddress;
 canonical_clock::detail::IO<Read,Journal> io{read,pending};
 const auto value=io.get(Space::x,*address);
 next.b=I(canonical_clock::detail::raw(unsigned(value)&0xff0000u))*0x1000000;
 next.y0=0;
 if(!next.b){next.y0=2;io.put(Space::x,*address,2);}
 if(io.status!=Status::applied)return io.status;
 registers=next;writes=pending;return Status::applied;
}
struct ReceiverCalls {
 template<class Read,class Journal>bool operator()(unsigned entry,Registers& registers,const Read& read,Journal& writes)const noexcept{
  return supports(entry)&&process(entry,registers,read,writes)==Status::applied;
 }
};
} // namespace virion::ti2::canonical_user_arp_control

#pragma once
#include <virion/ti2_canonical_clock.hpp>
namespace virion::ti2::canonical_system_values {
using Registers=canonical_registers::State;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_clock::Status;
enum class Entry:unsigned {value5197F=0x5197f,value50EEC=0x50eec,value50EF0=0x50ef0,input52226=0x52226,value52557=0x52557,clock53210=0x53210};
inline constexpr bool supports(unsigned entry)noexcept{return entry==0x5197f||entry==0x50eec||entry==0x50ef0||entry==0x52226||entry==0x52557||entry==0x53210;}
// These actual leaf receivers store a limited A transfer. They neither access
// SSH/LA nor infer a missing caller context; all represented registers remain
// unchanged. Address/space selection belongs to this TI2 owner, not a generic
// host parameter mapping. Register validation and ordered writes are atomic.
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes)noexcept {
 const unsigned target=unsigned(entry);if(!supports(target))return Status::unsupportedEntry;
 auto next=registers;auto pending=writes;const auto validated=canonical_clock::process(0x101,next,read,pending);if(validated!=Status::applied)return validated;
 canonical_clock::detail::IO<Read,Writes>io{read,pending};
 const Space space=target==0x52557||target==0x53210?Space::y:Space::x;
 const unsigned address=target==0x5197f?0x46ead:target==0x50eec?0x46d91:target==0x50ef0?0x46d92:target==0x52226?0x48298:target==0x52557?0x482ed:0x53eb2;
 io.put(space,address,wave_cache::transfer(next.a));if(io.status!=Status::applied)return io.status;
 registers=next;writes=pending;return Status::applied;
}
}

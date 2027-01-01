#pragma once
#include "ti2_canonical_resource_execution.hpp"
namespace virion::ti2::canonical_resource_irq_timing {
struct Trace {std::uint64_t instructions=0,cycles=0;bool known=false;};
// Concrete vector18/DB5 path annotations, including its actual RTI. Memory is
// the same stable transaction used by the native handler. No firmware decoder
// or resource-execution modification is required. Handler execution remains
// mandatory; this trace cannot stand in for it.
template<class Read,class Writes>Trace trace(const Read&read,const Writes&writes)noexcept {
 using namespace canonical_resource_execution;
 const auto get=[&](Space s,unsigned a)->std::optional<Word>{const auto k=canonical_bus::key(s,a);if(!k)return {};auto v=writes.latest(*k);if(!v)v=read(s,a);return v&&wave_cache::word(*v)?v:std::nullopt;};
 const auto head=get(Space::x,0x53b0c),modifier=get(Space::y,0x4c);if(!head||!modifier)return {};
 auto at=unsigned(*head)&0xffffffu;const auto m=unsigned(*modifier)&0xffffffu;
 Trace result{0,0,false};
 for(unsigned scan=0;scan<2048;++scan){
  if(!at){result.instructions+=18;result.cycles+=51;result.known=true;return result;}
  const auto length=get(Space::x,at);if(!length)return {};
  if(*length>=3){result.instructions+=26;result.cycles+=68;result.known=true;return result;}
  const auto linkAt=dsp_lab::runtime::advanceDsp56300Address24(at,1,m,dsp_lab::runtime::AddressDirection::add);if(!linkAt)return {};
  const auto link=get(Space::x,*linkAt);if(!link)return {};at=unsigned(*link)&0xffffffu;
  result.instructions+=9;result.cycles+=20;
 }
 return {};
}
}

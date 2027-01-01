#pragma once
#include <virion/ti2_canonical_frame_service.hpp>
#include <virion/ti2_canonical_midi_dump.hpp>
namespace virion::ti2::canonical_midi_echo {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_clock::Status;
enum class Entry:unsigned {on523EB=0x523eb,off523ED=0x523ed,first523F0=0x523f0,second523F4=0x523f4,channel52422=0x52422};
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;
 static constexpr I q=0x1000000;
 bool good()const noexcept{return io.status==Status::applied;}
 bool channel()noexcept {
  r.a=I(io.get(Space::x,0x482be))*q;const bool disabled=r.a<0;r.a=I(io.get(Space::y,0x48467))*q;if(disabled||!good())return good();
  const bool part=r.a==0;r.a=I(io.get(Space::y,0x48466))*q;
  const auto address=dsp_lab::runtime::advanceDsp56300Address24(r.r[1],0x116,r.m[1],dsp_lab::runtime::AddressDirection::add);if(!address){io.status=Status::invalidAddress;return false;}
  r.x1=io.get(Space::x,*address);if(part)r.a=I(r.x1)*q;r.x0=0xf0000;
  r.a=canonical_clock::detail::wrap(I((std::uint64_t(r.a)&0xff000000ffffffULL)|(std::uint64_t((std::uint64_t(r.a)>>24)&unsigned(r.x0))<<24)));
  r.b=canonical_clock::detail::wrap(r.b+r.a);if(!good())return false;
  io.status=canonical_frame_service::process(0x52430,r,io.original,io.writes);return good();
 }
 bool controller(bool second)noexcept {
  r.y1=io.get(Space::x,second?0x48139:0x48137);r.a=I(io.get(Space::y,0x481a8))*q;if(!good()||!r.a)return good();r.b=-I(0x500000)*q;r.y0=io.get(Space::y,0x482ea);if(!good())return false;
  const auto result=canonical_midi_dump::process(0x523ff,r,io.original,io.writes);using S=canonical_midi_dump::Status;
  if(!result)io.status=result.status==S::missingWord?Status::missingWord:result.status==S::capacity?Status::capacity:result.status==S::invalidAddress||result.status==S::unsupportedAddressing?Status::invalidAddress:Status::invalidInput;return good();
 }
 bool run(Entry entry)noexcept {switch(entry){case Entry::on523EB:r.b=-I(0x700000)*q;return channel();case Entry::off523ED:r.b=-I(0x800000)*q;r.y0=0;return channel();case Entry::channel52422:return channel();case Entry::first523F0:return controller(false);case Entry::second523F4:return controller(true);}io.status=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes)noexcept {
 auto next=registers;auto pending=writes;const auto valid=canonical_clock::process(0x101,next,read,pending);if(valid!=Status::applied)return valid;detail::Machine<Read,Writes> machine{next,{read,pending}};if(!machine.run(entry))return machine.io.status;registers=next;writes=pending;return Status::applied;
}
}

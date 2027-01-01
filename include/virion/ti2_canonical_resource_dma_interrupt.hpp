#pragma once
#include "ti2_canonical_resource_release.hpp"

namespace virion::ti2::canonical_resource_dma {
using namespace canonical_release;
// Actual P0DB5 channel0 completion interrupt, through RTI's register boundary.
// The caller delivers a real completion event. This entry does not invent DMA
// progress or an interrupt time; newly started DMA commands remain staged.
template<class Read,class WriteJournal=Journal>
Status interrupt0(Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto pending=writes;auto r=registers;Machine<Read,WriteJournal> m{read,pending,r};constexpr I q=0x1000000;
 m.put(0x5392c,m.word(r.r[6]));m.put(0x5392d,m.word(r.m[6]));r.r[6]=m.bits(m.x(0x53b0c));r.m[6]=m.bits(m.get(Space::y,0x4c));
 m.put(0x5392e,Word(dsp_lab::sign_extend((std::uint64_t(r.a)>>48)&0xffu,8)));
 m.put(0x5392f,m.word(unsigned(std::uint64_t(r.a)>>24)));m.put(0x53930,m.low(r.a));
 bool finished=false;
 for(unsigned scan=0;scan<2048&&m.status==Status::applied;++scan){
  r.a=I(m.word(r.r[6]))*q;m.put(0x53b0b,m.word(r.r[6]));const bool empty=r.a==0;r.a=I(m.take(6))*q;
  if(empty){finished=true;break;}
  r.a-=3*q;const bool shortBlock=r.a<0;const auto link=m.take(6);
  r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|m.bits(link),56);
  if(shortBlock){r.r[6]=m.bits(m.low(r.a));continue;}
  m.put(0xffffef,0x4d);m.put(0xffffee,m.word(r.r[6]));m.put(0xffffed,wave_cache::transfer(r.a));m.put(0xffffec,m.word(0xd802c1));m.put(0x53b0c,m.low(r.a));finished=true;break;
 }
 if(!finished&&m.status==Status::applied)return Status::invalidChain;
 r.r[6]=m.bits(m.x(0x5392c));r.m[6]=m.bits(m.x(0x5392d));
 const auto high=m.x(0x5392e),middle=m.x(0x5392f),low=m.x(0x53930);
 r.a=dsp_lab::sign_extend((std::uint64_t(unsigned(high)&0xffu)<<48)|(std::uint64_t(m.bits(middle))<<24)|m.bits(low),56);
 if(m.status!=Status::applied)return m.status;registers=r;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_resource_dma

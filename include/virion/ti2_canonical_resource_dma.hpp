#pragma once
#include "ti2_canonical_resource_dma_interrupt.hpp"
#include <dsp_lab/runtime_event_clock.hpp>

namespace virion::ti2::canonical_resource_dma {
using Clock=dsp_lab::runtime::FixedEventClock<unsigned,8>;
enum class TransferStatus {applied,unprepared,invalidInput,unsupportedCommand,activeTransfer,missingWord,invalidAddress,capacity,clock,interrupt};
// Actual resource-clear DMA0 mode only. Audio DMA channels and other control
// modes are separate owners. A default value is not a peripheral snapshot.
struct Channel0 {
 Word control=0,source=0,destination=0,counter=0;
 std::uint64_t completionAt=0;
 bool prepared=false,active=false,interruptPending=false;
 bool valid()const noexcept{return prepared&&wave_cache::word(control)&&wave_cache::word(source)&&wave_cache::word(destination)&&wave_cache::word(counter)&&(!active||((unsigned(control)&0xffffffu)==0xd802c1u&&!interruptPending))&&(active||!(unsigned(control)&0x800000u));}
 bool prepareActualDisabled(Word dcr,Word dsr,Word ddr,Word dco,bool actualInterruptPending)noexcept {
  if(!wave_cache::word(dcr)||!wave_cache::word(dsr)||!wave_cache::word(ddr)||!wave_cache::word(dco)||(unsigned(dcr)&0x800000u))return false;
  *this={dcr,dsr,ddr,dco,0,true,false,actualInterruptPending};return true;
 }
};
// Call at the actual DCR-write execution point, after the CPU's four ordered
// command stores are in writes. The provided clock is in retired DSP56300
// instruction units, matching the explicit OsTIrus peripheral model. No host
// frames, wall time, phase-return time or native CPU speed is substituted.
template<class Read,class WriteJournal,class EventClock=Clock>
TransferStatus arm(Channel0& channel,EventClock& clock,const Read& original,WriteJournal& writes)noexcept {
 if(!channel.prepared)return TransferStatus::unprepared;
 if(!channel.valid())return TransferStatus::invalidInput;
 if(channel.active)return TransferStatus::activeTransfer;
 if(channel.interruptPending||(unsigned(channel.control)&0x800000u))return TransferStatus::invalidInput;
 if(!clock.now())return TransferStatus::clock;
 auto pending=writes;auto events=clock;auto next=channel;
 const auto read=[&](Space area,unsigned at)->std::optional<Word>{const auto key=canonical_bus::key(area,at);if(!key)return {};auto value=pending.latest(*key);if(!value)value=original(area,at);return value&&wave_cache::word(*value)?value:std::nullopt;};
 const auto dsr=read(Space::x,0xffffef),ddr=read(Space::x,0xffffee),dco=read(Space::x,0xffffed),dcr=read(Space::x,0xffffec);
 if(!dsr||!ddr||!dco||!dcr)return TransferStatus::missingWord;
 if((unsigned(*dcr)&0xffffffu)!=0xd802c1u||(unsigned(*dsr)&0xffffffu)!=0x4du)return TransferStatus::unsupportedCommand;
 const unsigned destination=unsigned(*ddr)&0xffffffu,words=(unsigned(*dco)&0xffffffu)+1u;
 if(destination>0xbffffu||words>0xc0000u-destination)return TransferStatus::invalidAddress;
 const auto value=read(Space::y,0x4d);if(!value)return TransferStatus::missingWord;
 // In this original peripheral model DE performs the fixed-Y fill immediately;
 // completion/DE-clear/interrupt occur after exactly two instruction units per
 // word. Pending CPU-visible DDR advances at arming, while DCO is retained.
 const auto duration=std::uint64_t(words)*2u;
 if(!events.scheduleAfter(duration,0x18u))return TransferStatus::clock;
 for(unsigned i=0;i<words;++i)if(!pending.stage(wave_cache::key(Space::x,destination+i),*value))return TransferStatus::capacity;
 const auto post=Word(dsp_lab::sign_extend(destination+words,24));
 if(!pending.stage(*canonical_bus::key(Space::x,0xffffee),post))return TransferStatus::capacity;
 next.control=*dcr;next.source=*dsr;next.destination=post;next.counter=*dco;next.active=true;next.completionAt=*events.now()+duration;
 channel=next;clock=events;writes=pending;return TransferStatus::applied;
}
// Invoke only from the shared clock's event visitor at this event's actual
// timestamp. Interrupt delivery remains gated by the executing CPU context.
template<class Event,class WriteJournal>
TransferStatus complete(const Event& event,Channel0& channel,WriteJournal& writes)noexcept {
 if(!channel.prepared)return TransferStatus::unprepared;
 if(!channel.valid())return TransferStatus::invalidInput;
 if(!channel.active||event.token!=0x18u||event.at!=channel.completionAt)return TransferStatus::invalidInput;
 const auto control=Word(dsp_lab::sign_extend((unsigned(channel.control)&0xffffffu)&~0x800000u,24));
 auto pending=writes;if(!pending.stage(*canonical_bus::key(Space::x,0xffffec),control))return TransferStatus::capacity;
 auto next=channel;next.active=false;next.interruptPending=(unsigned(channel.control)&0x400000u)!=0;next.control=control;
 channel=next;writes=pending;return TransferStatus::applied;
}
// The caller supplies the actual interrupt delivery point and CPU register
// context. This does not advance clocks or automatically arm commands emitted
// by the ISR; those must be consumed at their real DCR-write point through arm.
template<class Read,class WriteJournal>
TransferStatus dispatchInterrupt(Channel0& channel,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(!channel.prepared)return TransferStatus::unprepared;
 if(!channel.valid())return TransferStatus::invalidInput;
 if(!channel.interruptPending)return TransferStatus::invalidInput;
 auto pending=writes;auto r=registers;
 if(interrupt0(r,read,pending)!=Status::applied)return TransferStatus::interrupt;
 auto next=channel;next.interruptPending=false;channel=next;registers=r;writes=pending;return TransferStatus::applied;
}
} // namespace virion::ti2::canonical_resource_dma

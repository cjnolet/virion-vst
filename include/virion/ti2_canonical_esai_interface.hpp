#pragma once
#include "ti2_canonical_bus.hpp"
#include <array>
#include <cstdint>

namespace virion::ti2::canonical_esai_interface {
using Word=wave_cache::Word;
enum class Bank {x,y};
enum class Status {applied,unprepared,invalidInput,blockedInput,blockedOutput,unknownData,unknownDMA};
template<unsigned Words>struct Frame {
 std::array<std::array<Word,Words>,32> slots{};unsigned count=0;std::uint32_t known=0;
 bool valid()const noexcept{if(count>32)return false;for(unsigned i=0;i<32;++i)if(known&(std::uint32_t(1)<<i))for(auto word:slots[i])if(!wave_cache::word(word))return false;return true;}
 bool complete(unsigned size)const noexcept{if(size>32)return false;const auto mask=size==32?0xffffffffu:(std::uint32_t(1)<<size)-1u;return (known&mask)==mask;}
};
using TxFrame=Frame<6>;using RxFrame=Frame<4>;
struct DMA {
 std::array<Word,6> control{};bool prepared=false;
 bool valid()const noexcept{if(!prepared)return false;for(auto value:control)if(!wave_cache::word(value))return false;return true;}
 bool hasRequest(unsigned source)const noexcept{for(auto value:control){const auto bits=unsigned(value)&0xffffffu;if((bits&0x800000u)&&((bits>>19)&7u)!=3u&&((bits>>11)&31u)==source)return true;}return false;}
};
struct OutputCapacity {bool prepared=false,available=false;};
struct Snapshot {
 Bank bank=Bank::x;Word tcr=0,rcr=0,tccr=0,rccr=0,status=0,tsma=0,tsmb=0,rsma=0,rsmb=0;
 std::array<Word,6> tx{};std::array<Word,4> rx{};TxFrame txFrame{};RxFrame rxFrame{};
 unsigned txSlot=0,rxSlot=0,writtenTX=0,unreadRX=0;std::uint32_t txFrames=0,rxFrames=0,underrunSlots=0;
 bool tsrWritten=false,terminated=false,txSinkAttached=false,rxSourceAttached=false,prepared=false;
 bool valid()const noexcept {
  if(!prepared||(bank!=Bank::x&&bank!=Bank::y)||writtenTX>63||unreadRX>15||txSlot>31||rxSlot>31||!txFrame.valid()||!rxFrame.valid())return false;
  for(auto value:std::array<Word,9>{{tcr,rcr,tccr,rccr,status,tsma,tsmb,rsma,rsmb}})if(!wave_cache::word(value))return false;
  for(auto value:tx)if(!wave_cache::word(value))return false;for(auto value:rx)if(!wave_cache::word(value))return false;
  return txSlot<=((unsigned(tccr)&0x3e00u)>>9)&&rxSlot<=((unsigned(rccr)&0x3e00u)>>9);
 }
};
struct Effects {
 std::array<unsigned,2> requests{};unsigned requestCount=0;
 bool clockRestart=false,receiveFrameConsumed=false,transmitFramePublished=false;
 TxFrame frame{};
};
struct Result {Status status=Status::unprepared;Effects effects{};};

// Native ESAI X/Y register, slot and frame semantics. Requests are emitted in
// original order and still require the real shared arbiter/handler owners.
// Complete DMA control facts authenticate the no-trigger path; an enabled DMA
// listener is never replaced with a successful empty callback. Its concrete
// synchronous service must be joined at the original trigger point first.
class Interface {
 Snapshot state_{};
 static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 static Word word(unsigned value)noexcept{return Word(dsp_lab::sign_extend(value&0xffffffu,24));}
 static bool active(unsigned slot,Word a,Word b)noexcept{return slot<16?(bits(a)&(1u<<slot)):(bits(b)&(1u<<(slot-16)));}
 static unsigned txEnabled(const Snapshot&s)noexcept{return bits(s.tcr)&63u;}
 static unsigned rxEnabled(const Snapshot&s)noexcept{return bits(s.rcr)&15u;}
 static unsigned base(const Snapshot&s)noexcept{return s.bank==Bank::x?0x30u:0x70u;}
 static unsigned dmaSource(const Snapshot&s,bool tx)noexcept{return s.bank==Bank::x?(tx?12u:11u):(tx?22u:21u);}
 static Status noDMA(const Snapshot&s,const DMA&dma,bool tx)noexcept{if(!dma.valid())return Status::unknownDMA;return dma.hasRequest(dmaSource(s,tx))?Status::unknownDMA:Status::applied;}
 static void request(Effects&e,unsigned vector)noexcept{e.requests[e.requestCount++]=vector;}
 static Status transmit(Snapshot&s,Effects&e,const DMA&dma,OutputCapacity output)noexcept {
  const auto enabled=txEnabled(s);if(!enabled)return Status::applied;
  const bool slotActive=active(s.txSlot,s.tsma,s.tsmb);unsigned flags=bits(s.status);
  if(slotActive){
   const auto dmaStatus=noDMA(s,dma,true);if(dmaStatus!=Status::applied)return dmaStatus;
   s.txFrame.slots[s.txSlot]=s.tsrWritten?std::array<Word,6>{}:s.tx;s.txFrame.known|=std::uint32_t(1)<<s.txSlot;s.tsrWritten=false;
   const auto slotBit=std::uint32_t(1)<<s.txSlot;
   if((s.writtenTX&enabled)!=enabled){s.underrunSlots|=slotBit;flags|=0x4000u;}else s.underrunSlots&=~slotBit;
   flags|=0x8000u;flags|=(s.txSlot&1u)?0x20000u:0x10000u;flags&=~((s.txSlot&1u)?0x10000u:0x20000u);s.writtenTX=0;
  }
  flags=s.txSlot?flags&~0x2000u:flags|0x2000u;
  if(++s.txSlot>((bits(s.tccr)&0x3e00u)>>9)){
   const auto size=((bits(s.tccr)&0x3e00u)>>9)+1;s.txFrame.count=size;
   if(!s.terminated&&s.txSinkAttached){
    if(!output.prepared||!output.available)return Status::blockedOutput;
    if(!s.txFrame.complete(size))return Status::unknownData;
    e.transmitFramePublished=true;e.frame=s.txFrame;
   }
   s.txFrame.count=0;s.txSlot=0;++s.txFrames;
   if(bits(s.tcr)&0x800000u)request(e,base(s)+14);
  }
  if(slotActive){
   if((flags&0x4000u)&&(bits(s.tcr)&0x100000u)){request(e,base(s)+12);flags&=~0x4000u;}
   else if((flags&0x10000u)&&(bits(s.tcr)&0x200000u))request(e,base(s)+10);
   else if(bits(s.tcr)&0x400000u)request(e,base(s)+8);
  }
  s.status=word(flags);return Status::applied;
 }
 static Status receive(Snapshot&s,Effects&e,const DMA&dma,const RxFrame*input)noexcept {
  const auto enabled=rxEnabled(s);if(!enabled)return Status::applied;
  const bool slotActive=active(s.rxSlot,s.rsma,s.rsmb);unsigned flags=bits(s.status);
  if(slotActive){
   const auto dmaStatus=noDMA(s,dma,false);if(dmaStatus!=Status::applied)return dmaStatus;
   if(s.unreadRX)flags|=0x80u;
   if(!s.rxSlot&&!s.terminated&&s.rxSourceAttached){if(!input)return Status::blockedInput;if(!input->valid()||!input->complete(input->count))return Status::unknownData;s.rxFrame=*input;e.receiveFrameConsumed=true;}
   if(s.rxSlot<s.rxFrame.count){if(!(s.rxFrame.known&(std::uint32_t(1)<<s.rxSlot)))return Status::unknownData;s.rx=s.rxFrame.slots[s.rxSlot];}
   s.unreadRX=enabled;flags|=0x100u;flags|=(s.rxSlot&1u)?0x400u:0x200u;flags&=~((s.rxSlot&1u)?0x200u:0x400u);
  }
  flags=s.rxSlot?flags&~0x40u:flags|0x40u;
  if(slotActive){
   if((flags&0x80u)&&(bits(s.rcr)&0x100000u)){request(e,base(s)+4);flags&=~0x80u;}
   else if((flags&0x200u)&&(bits(s.rcr)&0x200000u))request(e,base(s)+2);
   else if(bits(s.rcr)&0x400000u)request(e,base(s));
  }
  if(++s.rxSlot>((bits(s.rccr)&0x3e00u)>>9)){s.rxSlot=0;++s.rxFrames;if((bits(s.rcr)&0x800000u)&&(bits(s.rcr)&0x300u)&&(bits(s.rccr)&0x3e00u))request(e,base(s)+6);}
  s.status=word(flags);return Status::applied;
 }
public:
 Status prepareActual(const Snapshot&actual)noexcept{if(!actual.valid())return Status::invalidInput;state_=actual;return Status::applied;}
 // Source-defined Esai::reset, with separately authenticated Audio attachment
 // and termination facts. Frame storage is not invented as zero after clear.
 Status prepareActualReset(Bank bank,bool terminated,bool txSinkAttached,bool rxSourceAttached)noexcept{if(bank!=Bank::x&&bank!=Bank::y)return Status::invalidInput;Snapshot next;next.bank=bank;next.terminated=terminated;next.txSinkAttached=txSinkAttached;next.rxSourceAttached=rxSourceAttached;next.tsma=next.tsmb=next.rsma=next.rsmb=0xffff;next.prepared=true;state_=next;return Status::applied;}
 Result transmitTick(const DMA&dma,OutputCapacity output)noexcept{if(!state_.prepared)return {};auto next=state_;Effects effects;const auto status=transmit(next,effects,dma,output);if(status!=Status::applied)return {status};state_=next;return {status,effects};}
 Result receiveTick(const DMA&dma,const RxFrame*input)noexcept{if(!state_.prepared)return {};auto next=state_;Effects effects;const auto status=receive(next,effects,dma,input);if(status!=Status::applied)return {status};state_=next;return {status,effects};}
 Result writeTCR(Word value,bool actualClockEnabled,const DMA&dma,OutputCapacity output)noexcept{
  if(!state_.prepared)return {};if(!wave_cache::word(value))return {Status::invalidInput};auto next=state_;Effects effects;next.status=word(bits(next.status)&~0x4000u);const auto previous=txEnabled(next);next.tcr=value;
  if(previous!=txEnabled(next)){effects.clockRestart=true;if(!previous){next.txSlot=0;next.txFrame.count=0;next.underrunSlots=0;if(actualClockEnabled){const auto status=transmit(next,effects,dma,output);if(status!=Status::applied)return {status};}}}
  state_=next;return {Status::applied,effects};
 }
 Result writeRCR(Word value)noexcept{if(!state_.prepared)return {};if(!wave_cache::word(value))return {Status::invalidInput};Effects effects;const auto previous=rxEnabled(state_);state_.rcr=value;if(previous!=rxEnabled(state_)){effects.clockRestart=true;if(!previous){state_.rxSlot=0;state_.rxFrame.count=0;}}return {Status::applied,effects};}
 Status writeTCCR(Word value)noexcept{if(!state_.prepared)return Status::unprepared;if(!wave_cache::word(value))return Status::invalidInput;if((bits(value)&0x3e00u)!=(bits(state_.tccr)&0x3e00u))state_.txSlot=0;state_.tccr=value;return Status::applied;}
 Status writeRCCR(Word value)noexcept{if(!state_.prepared)return Status::unprepared;if(!wave_cache::word(value))return Status::invalidInput;if((bits(value)&0x3e00u)!=(bits(state_.rccr)&0x3e00u))state_.rxSlot=0;state_.rccr=value;return Status::applied;}
 Status writeTX(unsigned index,Word value)noexcept{if(!state_.prepared)return Status::unprepared;if(index>=6||!wave_cache::word(value))return Status::invalidInput;state_.tx[index]=value;state_.writtenTX|=1u<<index;if(state_.writtenTX==txEnabled(state_))state_.status=word(bits(state_.status)&~0x3c000u);return Status::applied;}
 Status writeTSR()noexcept{if(!state_.prepared)return Status::unprepared;state_.tsrWritten=true;state_.writtenTX=txEnabled(state_);state_.status=word(bits(state_.status)&~0x3c000u);return Status::applied;}
 std::optional<Word> readRX(unsigned index)noexcept{if(!state_.prepared||index>=4)return {};if(!(rxEnabled(state_)&(1u<<index)))return 0;state_.unreadRX&=~(1u<<index);if(!state_.unreadRX)state_.status=word(bits(state_.status)&~0x780u);return state_.rx[index];}
 Status writeStatus(Word value)noexcept{if(!state_.prepared)return Status::unprepared;if(!wave_cache::word(value))return Status::invalidInput;state_.status=value;return Status::applied;}
 Status slotMasks(Word txA,Word txB,Word rxA,Word rxB)noexcept{if(!state_.prepared)return Status::unprepared;for(auto value:std::array<Word,4>{{txA,txB,rxA,rxB}})if(!wave_cache::word(value))return Status::invalidInput;state_.tsma=txA;state_.tsmb=txB;state_.rsma=rxA;state_.rsmb=rxB;return Status::applied;}
 const Snapshot&snapshot()const noexcept{return state_;}
};
}

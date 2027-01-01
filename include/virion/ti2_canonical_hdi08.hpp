#pragma once

#include "ti2_canonical_esai_interface.hpp"
#include <dsp_lab/runtime_fixed_fifo.hpp>
#include <limits>

namespace virion::ti2::canonical_hdi08 {
using canonical_bus::Space;
using canonical_bus::Word;
using DMA=canonical_esai_interface::DMA;

inline constexpr unsigned hcr=0xffffc2, hsr=0xffffc3, hpcr=0xffffc4;
inline constexpr unsigned horx=0xffffc6, hotx=0xffffc7, hddr=0xffffc8, hdr=0xffffc9;
inline constexpr unsigned rxVector=0x60, txVector=0x62, rxDmaRequest=16, txDmaRequest=17;
inline constexpr unsigned rxPeriod=200, idleDelay=16384;
inline constexpr std::size_t queueCapacity=8192;

enum class Status {applied,unprepared,invalidAddress,invalidInput,capacity,blocked,unknownDMA,clockOverflow};
enum class RxRead {pop,bitTest};

struct Snapshot {
    Word control=0, status=0, portControl=0, direction=0, data=0;
    std::optional<unsigned> pendingHostFlags{};
    std::uint64_t lastReceiveAt=0;
    std::uint32_t pendingTransmit=0;
    bool waitingForReceive=false, prepared=false;
};

struct Access {
    Status status=Status::unprepared;
    std::optional<Word> value{};
    std::optional<std::uint64_t> wakeAt{};
    bool hostStateChanged=false, receivePopped=false, transmitWritten=false;
    std::optional<Word> pinsWritten{};
};

struct Tick {
    Status status=Status::unprepared;
    std::uint64_t nextVisitAt=0;
    std::optional<unsigned> vector{};
};

// Stock TI2/OsTIrus X-port behaviour with the original 200-instruction RX
// period and always-empty TX policy. One owner serializes calls. Effects
// describe successful operations; the board owns deadline minimization, IRQ
// arbitration, the OS rings, and delivery of host/pin notifications.
class Port final {
    static constexpr unsigned receiveFull=1, transmitEmpty=2, flagsMask=0x18;
    static constexpr unsigned rxEnable=1, txEnable=2, portEnable=0x40;
    Snapshot state_{};
    dsp_lab::runtime::FixedFifo<Word,queueCapacity> rx_, tx_;

    static Word word(std::uint32_t bits) noexcept {
        return Word(dsp_lab::sign_extend(bits&0xffffffu,24));
    }
    static unsigned flags(bool hf0,bool hf1) noexcept {
        return (hf0?8u:0u)|(hf1?16u:0u);
    }
    void storeHostFlags(unsigned value) noexcept {
        state_.status=word((unsigned(state_.status)&~flagsMask)|value);
    }
    static Tick deadline(std::uint64_t at,unsigned delay) noexcept {
        if(delay>std::numeric_limits<std::uint64_t>::max()-at)return {Status::clockOverflow};
        return {Status::applied,at+delay,{}};
    }

public:
    Status prepareActual(const Snapshot& actual,const Word* rx,std::size_t rxCount,
                         const Word* tx,std::size_t txCount) noexcept {
        if(!actual.prepared||(actual.pendingHostFlags&&(*actual.pendingHostFlags&~flagsMask))||
           (rxCount&&!rx)||(txCount&&!tx)||rxCount>queueCapacity||txCount>queueCapacity)
            return Status::invalidInput;
        for(const auto value:{actual.control,actual.status,actual.portControl,actual.direction,actual.data})
            if(!wave_cache::word(value))return Status::invalidInput;
        for(std::size_t i=0;i<rxCount;++i)if(!wave_cache::word(rx[i]))return Status::invalidInput;
        for(std::size_t i=0;i<txCount;++i)if(!wave_cache::word(tx[i]))return Status::invalidInput;
        rx_.prepare(rx,rxCount);
        tx_.prepare(tx,txCount);
        state_=actual;
        return Status::applied;
    }

    // Peripheral RESET leaves queued data, the pending host latch, and the
    // previous RX/TX service history intact, as well as the HDR role bits.
    Status resetRegisters() noexcept {
        if(!state_.prepared)return Status::unprepared;
        state_.control=state_.portControl=state_.direction=0;
        state_.status=transmitEmpty;
        return Status::applied;
    }

    const Snapshot& snapshot() const noexcept {return state_;}
    std::size_t rxCount() const noexcept {return rx_.size();}
    std::size_t txCount() const noexcept {return tx_.size();}
    bool needsHostFlagWait(bool hf0,bool hf1) const noexcept {
        return (unsigned(state_.status)&flagsMask)!=flags(hf0,hf1)&&!rx_.empty();
    }

    // The TI2 host delivers a flag change only after incompatible earlier RX
    // data drains. An equal flag request takes the original no-change path.
    Status setHostFlagsWhenReady(bool hf0,bool hf1) noexcept {
        if(!state_.prepared)return Status::unprepared;
        if((unsigned(state_.status)&flagsMask)==flags(hf0,hf1))return Status::applied;
        if(needsHostFlagWait(hf0,hf1))return Status::blocked;
        state_.pendingHostFlags.reset();
        storeHostFlags(flags(hf0,hf1));
        return Status::applied;
    }
    // A separately owned deferred host pulse may occupy one latch. If it
    // remains unread, keep the next edge pending at the producer.
    Status latchHostFlags(bool hf0,bool hf1) noexcept {
        if(!state_.prepared)return Status::unprepared;
        if(state_.pendingHostFlags)return Status::blocked;
        state_.pendingHostFlags=flags(hf0,hf1);
        return Status::applied;
    }

    Access enqueueRX(std::uint64_t at,const std::uint32_t* words,std::size_t count) noexcept {
        if(!state_.prepared)return {};
        if(count&&!words)return {Status::invalidInput};
        if(count>queueCapacity-rx_.size())return {Status::capacity};
        for(std::size_t i=0;i<count;++i)rx_.push(word(words[i]));
        return {Status::applied,{},at};
    }
    Access clearRX(std::uint64_t at) noexcept {
        if(!state_.prepared)return {};
        rx_.clear();
        return {Status::applied,{},at};
    }
    Access dequeueTX() noexcept {
        if(!state_.prepared)return {};
        Word value;
        if(!tx_.pop(value))return {Status::blocked};
        return {Status::applied,value};
    }

    Access read(Space space,unsigned address,std::uint64_t at,RxRead mode=RxRead::pop) noexcept {
        if(!state_.prepared)return {};
        if(space!=Space::x)return {Status::invalidAddress};
        switch(address){
        case hcr:return {Status::applied,state_.control};
        case hpcr:return {Status::applied,state_.portControl};
        case hddr:return {Status::applied,state_.direction};
        case hdr:return {Status::applied,state_.data};
        case hsr:{
            state_.status=word((unsigned(state_.status)&~receiveFull)|(rx_.empty()?0u:receiveFull));
            const bool changed=state_.pendingHostFlags.has_value();
            if(changed){
                storeHostFlags(*state_.pendingHostFlags);
                state_.pendingHostFlags.reset();
            }
            return {Status::applied,state_.status,{},changed};
        }
        case horx:{
            if(mode!=RxRead::pop&&mode!=RxRead::bitTest)return {Status::invalidInput};
            Word value=0;
            const bool present=mode==RxRead::pop?rx_.pop(value):rx_.peek(value);
            if(mode==RxRead::pop||!present)state_.waitingForReceive=false;
            return {Status::applied,value,at,false,present&&mode==RxRead::pop};
        }
        default:return {Status::invalidAddress};
        }
    }

    Access write(Space space,unsigned address,Word value,std::uint64_t at) noexcept {
        if(!state_.prepared)return {};
        if(space!=Space::x)return {Status::invalidAddress};
        if(!wave_cache::word(value))return {Status::invalidInput};
        switch(address){
        case hsr:return {Status::applied};
        case hpcr:
            state_.portControl=value;
            return {Status::applied,{},at};
        case hdr:
            state_.data=value;
            return {Status::applied,{},{},false,false,false,value};
        case hddr:
            state_.direction=value;
            return {Status::applied};
        case hcr:{
            const bool rising=!(unsigned(state_.control)&txEnable)&&(unsigned(value)&txEnable);
            if(rising&&(unsigned(state_.status)&transmitEmpty)){
                if(state_.pendingTransmit==std::numeric_limits<std::uint32_t>::max())return {Status::capacity};
                ++state_.pendingTransmit;
            }
            state_.control=value;
            return {Status::applied,{},at,true};
        }
        case hotx:
            if(state_.pendingTransmit==std::numeric_limits<std::uint32_t>::max()||!tx_.push(value))
                return {Status::capacity};
            ++state_.pendingTransmit;
            state_.status=word(unsigned(state_.status)&~transmitEmpty);
            return {Status::applied,{},at,false,false,true};
        default:return {Status::invalidAddress};
        }
    }

    // Let the board admit the event together with the other devices at the
    // same CPU boundary. This stages only registers, leaving the FIFOs in
    // place, and a failed board prelude cannot consume a pending TX request.
    template<class Admit>
    Tick execIf(std::uint64_t instructions,const DMA& actualDMA,const Admit& admit) noexcept {
        auto next=state_;
        const auto result=planTick(next,instructions,actualDMA);
        if(result.status!=Status::applied)return result;
        if(!admit(result))return {Status::blocked};
        state_=next;
        return result;
    }

    Tick exec(std::uint64_t instructions,const DMA& actualDMA) noexcept {
        return execIf(instructions,actualDMA,[](const Tick&)noexcept{return true;});
    }

private:
    Tick planTick(Snapshot& next,std::uint64_t instructions,const DMA& actualDMA)const noexcept {
        if(!next.prepared)return {};
        if(instructions<next.lastReceiveAt)return {Status::invalidInput};
        if(!(unsigned(next.portControl)&portEnable))return deadline(instructions,idleDelay);
        if(!next.waitingForReceive&&!rx_.empty()){
            if(!actualDMA.valid())return {Status::unknownDMA};
            const bool dma=actualDMA.hasRequest(rxDmaRequest);
            if((unsigned(next.control)&rxEnable)||dma){
                const auto elapsed=instructions-next.lastReceiveAt;
                if(elapsed<rxPeriod)return deadline(instructions,rxPeriod-unsigned(elapsed));
                if(dma)return {Status::unknownDMA};
                next.lastReceiveAt=instructions;
                next.waitingForReceive=true;
                return {Status::applied,instructions,rxVector};
            }
        }
        auto result=deadline(instructions,idleDelay);
        if(result.status!=Status::applied||!next.pendingTransmit)return result;
        if(!actualDMA.valid()||actualDMA.hasRequest(txDmaRequest))return {Status::unknownDMA};
        if(unsigned(next.control)&txEnable){
            --next.pendingTransmit;
            next.status=word(unsigned(next.status)|transmitEmpty);
            result.vector=txVector;
        }
        return result;
    }
};
} // namespace virion::ti2::canonical_hdi08

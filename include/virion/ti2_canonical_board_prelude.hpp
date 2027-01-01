#pragma once

#include "ti2_canonical_audio_peripherals.hpp"
#include "ti2_canonical_hdi08.hpp"
#include "ti2_canonical_resource_dma.hpp"
#include "ti2_canonical_timers.hpp"
#include <limits>

namespace virion::ti2::canonical_board_prelude {
namespace audio=canonical_audio_peripherals;
namespace hdi=canonical_hdi08;
namespace timers=canonical_timers;
namespace dma=canonical_resource_dma;
namespace irq=canonical_irq_arbitration;

template<std::size_t Capacity=64>
struct State {
    audio::State<Capacity> audio;
    hdi::Port host;
    std::optional<timers::Owner> timer;
    dma::Channel0 dma0;
    dma::Clock dmaClock;
};

enum class Status {applied,invalidInput,notScheduled,audio,host,timer,dma,arbitration,capacity,clockOverflow};
struct Result {
    Status status=Status::invalidInput;
    audio::Result audio;
    hdi::Tick host;
    std::optional<timers::Result> timer;
    std::uint64_t nextVisitAt=0;
    bool dmaCompleted=false;
    explicit operator bool() const noexcept {return status==Status::applied;}
};

// One admitted stock 56362 peripheral prelude in original order. A missing
// timer means the board has disabled timer service. A missing external delay
// means the board has no external callback. The caller supplies the complete
// DMA controls and owns any unsupported channel, pending CPU handler or
// resumed audio callback. Deadlines are absolute retired-instruction counts.
template<std::size_t Capacity,class Writes>
Result service(State<Capacity>& board,const audio::clock::Counters& counters,const irq::Context& context,
               const audio::Input& input,Writes& writes,std::optional<unsigned> externalDelay=std::nullopt)noexcept {
    Result result;
    const auto now=counters.instructions;
    const auto& controls=input.serialInput.dma;
    if(!counters.prepared||!board.host.snapshot().prepared||!controls.valid()||
       !board.dma0.valid()||controls.control[0]!=board.dma0.control||
       !board.dmaClock.now()||*board.dmaClock.now()>now)return result;
    for(unsigned i=1;i<controls.control.size();++i)if(unsigned(controls.control[i])&0x800000u){
        result.status=Status::dma;
        return result;
    }
    const auto scheduled=board.dmaClock.next();
    if(board.dmaClock.size()!=unsigned(board.dma0.active)||
       (scheduled&&(scheduled->token!=0x18||scheduled->at!=board.dma0.completionAt))){
        result.status=Status::dma;
        return result;
    }

    auto nextAudio=board.audio;
    result.audio=audio::service(nextAudio,counters,context,input);
    if(!result.audio){
        result.status=result.audio.status==audio::Status::notScheduled?Status::notScheduled:Status::audio;
        return result;
    }

    auto nextTimers=board.timer;
    auto nextDma=board.dma0;
    auto nextClock=board.dmaClock;
    dsp_lab::runtime::FixedWriteJournal<canonical_bus::Word,unsigned,1> dmaWrites;
    const auto emit=[&](unsigned vector)noexcept{
        const auto status=nextAudio.interrupts.publish(vector,irq::Publication::peripheralAfterPrelude,context);
        if(status==irq::Status::queued||status==irq::Status::coalesced)return true;
        result.status=status==irq::Status::capacity?Status::capacity:Status::arbitration;
        return false;
    };
    const auto admit=[&](const hdi::Tick& host)noexcept{
        result.host=host;
        if(host.vector&&!emit(*host.vector))return false;
        unsigned delay=std::min(result.audio.audioDelayInstructions,externalDelay.value_or(hdi::idleDelay));
        delay=unsigned(std::min<std::uint64_t>(delay,host.nextVisitAt-now));
        if(nextTimers){
            result.timer=nextTimers->service(now);
            if(!*result.timer){result.status=Status::timer;return false;}
            delay=std::min(delay,result.timer->delayInstructions);
            for(unsigned i=0;i<result.timer->eventCount;++i)if(!emit(result.timer->vectors[i]))return false;
        }
        const auto finish=[&](const auto& event,auto&)noexcept{
            if(dma::complete(event,nextDma,dmaWrites)!=dma::TransferStatus::applied){
                result.status=Status::dma;
                return false;
            }
            return !nextDma.interruptPending||emit(event.token);
        };
        if(!nextClock.advanceTo(now,1,finish)){
            if(result.status==Status::invalidInput)result.status=Status::dma;
            return false;
        }
        const auto nextDmaEvent=nextClock.next();
        const bool dmaCompleted=scheduled&&!nextDmaEvent;
        const auto dmaDelay=dmaCompleted?0:nextDmaEvent?
            std::min<std::uint64_t>(nextDmaEvent->at-now,hdi::idleDelay):hdi::idleDelay;
        delay=unsigned(std::min<std::uint64_t>(delay,dmaDelay));
        if(delay>std::numeric_limits<std::uint64_t>::max()-now){
            result.status=Status::clockOverflow;
            return false;
        }
        if(const auto* entry=dmaWrites.at(0);entry&&!writes.stage(entry->address,entry->value)){
            result.status=Status::capacity;
            return false;
        }
        result.nextVisitAt=now+delay;
        result.dmaCompleted=dmaCompleted;
        return true;
    };
    const auto host=board.host.execIf(now,controls,admit);
    if(host.status!=hdi::Status::applied){
        if(result.status==Status::invalidInput){result.host=host;result.status=Status::host;}
        return result;
    }
    board.audio=nextAudio;
    board.timer=nextTimers;
    board.dma0=nextDma;
    board.dmaClock=nextClock;
    result.status=Status::applied;
    return result;
}
} // namespace virion::ti2::canonical_board_prelude

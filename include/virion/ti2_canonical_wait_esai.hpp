#pragma once

#include "ti2_canonical_esai_peer_link.hpp"
#include "ti2_canonical_hdi_interrupt.hpp"
#include "ti2_canonical_wait_epoch.hpp"

namespace virion::ti2::canonical_wait_esai {
namespace audio=canonical_audio_peripherals;
namespace clock=canonical_esai_clock;
namespace irq=canonical_irq_arbitration;
namespace serial=canonical_serial_sync;
namespace wait=canonical_wait_epoch;
namespace dispatch=canonical_esai_irq_dispatch;
namespace peer=canonical_esai_peer_link;
namespace host_irq=canonical_hdi_interrupt;
using Journal=program_context::Journal;

enum class Status {ready,waiting,returned,invalidContext,arbitration,peripherals,interrupt,body,budget,transport};
struct Boundary {
    // The executing board supplies the due decision after accounting for all
    // its peripheral deadlines. This owner cannot advance HDI, timers or DMA.
    bool audioPreludeDue=false;
    bool requestsCompleteThroughPrelude=false;
    bool requestsCompleteThroughReturn=false;
    bool knownFixedBodies=false;
    bool hostStableThroughReturn=false;
};
struct Result {
    Status status=Status::invalidContext;
    audio::Result prelude{};
    dispatch::OpaqueResult interrupt{};
    host_irq::OpaqueDispatchResult hostInterrupt{};
    bool servicedAudio=false;
    unsigned continuation=0;
    peer::Status transportStatus=peer::Status::applied;
    explicit operator bool()const noexcept{return status==Status::waiting||status==Status::returned;}
};

// Owns the actual P5200A callee of JSR P5525D. The serial CPU session retains
// the original low/high poll and RTS instruction phases. The audio prelude
// supplies concrete X:FFFFB3 and an IRQ can advance the real R7 while waiting.
// An accepted step commits one prelude/instruction, a long IRQ, or a fast
// IRQ plus its interrupted ordinary instruction. Retain the initial RAM
// snapshot and publish the session's CPU journal only at the callee return.
// Published audio frames still belong to the caller. The entry CPU counters,
// stack, request completeness and board due policy are mandatory inputs.
template<class Writes=Journal,std::size_t Capacity=64>
class Poll {
    serial::Session<Writes,Capacity> session_{};
    clock::Counters entry_{};
    bool afterLongInterrupt_=false;
    bool safeStack_=false;

public:
    Status begin(const wait::Cursor& cursor,const Writes& writes,
                 const canonical_registers::ReturnStack& actualStack,
                 const clock::Counters& actualCounters,serial::Mode mode)noexcept {
        if(cursor.phase!=wait::Phase::pollBegin5200A||!actualStack.valid()||!actualStack.size||
           actualStack.size>15||actualStack.top[0]!=0x5525f||!actualCounters.prepared||
           mode.processing!=serial::Processing::ordinary)return Status::invalidContext;
        if(session_.begin(0x5200a,cursor.registers,writes,mode)!=serial::Status::ready)return Status::body;
        entry_=actualCounters;
        afterLongInterrupt_=false;
        safeStack_=actualStack.size<15;
        return Status::ready;
    }

    std::optional<clock::Counters> counters()const noexcept {
        const auto instructions=session_.retiredInstructions(),cycles=session_.retiredCycles();
        if(!entry_.prepared||instructions>std::uint64_t(-1)-entry_.instructions||
           cycles>std::uint64_t(-1)-entry_.cycles)return {};
        return clock::Counters{entry_.instructions+instructions,entry_.cycles+cycles,true,false};
    }
    const auto& session()const noexcept{return session_;}

    template<class Read,class ReadP>
    Result step(audio::State<Capacity>& board,const Read& read,const ReadP& code,
                const Boundary& boundary,const audio::Input& input,
                std::uint64_t maximumInstructions)noexcept {
        return stepWithPublication(board,read,code,boundary,input,maximumInstructions,nullptr,
            [](const audio::Result&)noexcept{return peer::Status::applied;});
    }

    // Stage the same CPU/board step used by the direct callers. A frame only
    // reaches the peer/host FIFOs after all of its ordinary/IRQ work succeeds.
    template<std::size_t SamplesPerBlock,class Read,class ReadP>
    Result stepLinked(audio::State<Capacity>& board,const Read& read,const ReadP& code,
                      const Boundary& boundary,peer::Transport<SamplesPerBlock>& transport,
                      peer::Role role,const peer::BoardInput& input,std::uint64_t maximumInstructions,
                      canonical_hdi08::Port* host=nullptr)noexcept {
        peer::Receive receive;
        audio::Input peripheral;
        const auto prepared=transport.prepareAudio(role,input,receive,peripheral);
        if(prepared!=peer::Status::applied){
            Result result;
            result.status=Status::transport;
            result.transportStatus=prepared;
            return result;
        }
        return stepWithPublication(board,read,code,boundary,peripheral,maximumInstructions,host,
            [&](const audio::Result& result)noexcept{return transport.publish(role,result.serialResult,&receive);});
    }

    bool finish(wait::Cursor& cursor,Writes& writes)const noexcept {
        if(session_.status()!=serial::Status::applied||session_.fastOrdinaryCompletionRequired())return false;
        cursor={session_.provisionalRegisters(),wait::Phase::afterPoll5525F};
        writes=session_.provisionalWrites();
        return true;
    }

private:
    using busReadback=canonical_bus::Seed;

    template<class Read,class ReadP,class Publish>
    Result stepWithPublication(audio::State<Capacity>& board,const Read& read,const ReadP& code,
                               const Boundary& boundary,const audio::Input& input,
                               std::uint64_t maximumInstructions,canonical_hdi08::Port* host,
                               const Publish& publish)noexcept {
        using Serial=serial::Status;
        const auto earlier=session_.status();
        const auto before=counters();
        if(!before||!boundary.requestsCompleteThroughPrelude||
           (earlier!=Serial::ready&&earlier!=Serial::blocked&&earlier!=Serial::yielded))return {};
        if(!maximumInstructions)return {Status::budget};

        auto next=*this;
        auto devices=board;
        irq::Context actual{before->instructions,session_.mode(),true,boundary.requestsCompleteThroughPrelude};
        const auto decision=devices.interrupts.before(actual);
        Result result;
        bool readbackReady=afterLongInterrupt_;
        if(decision.status==irq::Status::admit){
            auto registers=session_.provisionalRegisters();
            auto writes=session_.provisionalWrites();
            const busReadback status{wave_cache::Space::x,0xffffb3,devices.ports[0].snapshot().status};
            if(host&&(decision.vector==canonical_hdi08::rxVector||decision.vector==canonical_hdi08::txVector)){
                // A joined board has already published this host request at
                // the real preceding prelude. Retain its port modifications
                // only after the interrupted serial CPU context accepts RTI.
                auto nextHost=*host;
                const host_irq::OpaqueCaller caller{true,safeStack_,boundary.knownFixedBodies,
                    boundary.hostStableThroughReturn,boundary.requestsCompleteThroughReturn};
                result.hostInterrupt=host_irq::dispatchOpaque(registers,nextHost,devices.interrupts,
                    *before,actual,caller,read,code,writes,maximumInstructions);
                if(result.hostInterrupt.status!=host_irq::DispatchStatus::applied){
                    result.status=Status::interrupt;
                    return result;
                }
                const auto& handler=result.hostInterrupt.handler;
                const serial::OpaqueReturn returned{handler.instructions,handler.cycles,result.hostInterrupt.context.mode,
                    handler.returnedRTI,handler.continuationPreserved,handler.statusPreserved,safeStack_,
                    boundary.requestsCompleteThroughReturn,false};
                if(next.session_.adoptOpaqueInterrupt(registers,writes,returned,&status,1)!=Serial::ready){
                    result.status=Status::body;
                    return result;
                }
                next.afterLongInterrupt_=true;
                *host=nextHost;
                board=devices;
                *this=next;
                result.status=Status::waiting;
                return result;
            }
            const dispatch::OpaqueCaller caller{true,safeStack_,boundary.knownFixedBodies,
                devices.serialClock.snapshot().enabled,boundary.requestsCompleteThroughReturn};
            result.interrupt=dispatch::dispatchOpaque(registers,devices.ports,devices.dax,devices.interrupts,
                *before,actual,caller,read,code,writes,maximumInstructions);
            if(result.interrupt.status!=dispatch::Status::applied){result.status=Status::interrupt;return result;}
            const auto& handler=result.interrupt.handler;
            const busReadback returnedStatus{wave_cache::Space::x,0xffffb3,devices.ports[0].snapshot().status};
            const serial::OpaqueReturn returned{handler.instructions,handler.cycles,result.interrupt.context.mode,
                true,handler.continuationPreserved,handler.statusPreserved,safeStack_,
                boundary.requestsCompleteThroughReturn,handler.fast};
            if(next.session_.adoptOpaqueInterrupt(registers,writes,returned,&returnedStatus,1)!=Serial::ready){
                result.status=Status::body;
                return result;
            }
            if(!handler.fast){
                next.afterLongInterrupt_=true;
                board=devices;
                *this=next;
                result.status=Status::waiting;
                return result;
            }
            if(handler.instructions>=maximumInstructions){result.status=Status::budget;return result;}
            readbackReady=true;
        }else if(decision.executePeripherals){
            if(boundary.audioPreludeDue){
                result.prelude=audio::service(devices,*before,actual,input);
                if(!result.prelude){result.status=Status::peripherals;return result;}
                result.servicedAudio=true;
            }
        }else if(decision.status!=irq::Status::prevented){result.status=Status::arbitration;return result;}

        const auto ordinal=next.session_.retiredInstructions();
        if(!readbackReady){
            const serial::Event status{serial::EventKind::publication,wave_cache::Space::x,0xffffb3,
                                      devices.ports[0].snapshot().status,{}};
            if(!devices.ports[0].snapshot().valid()||!next.session_.schedule(ordinal,status)||
               !next.session_.certifyThrough(ordinal)){result.status=Status::body;return result;}
        }
        auto registers=next.session_.provisionalRegisters();
        auto writes=next.session_.provisionalWrites();
        const auto stepStatus=next.session_.resume(registers,writes,read,1);
        if(stepStatus!=Serial::applied&&stepStatus!=Serial::yielded){result.status=Status::body;return result;}
        const auto after=next.counters();
        if(!after){result.status=Status::body;return result;}
        if(next.session_.fastOrdinaryCompletionRequired()){
            irq::Context completion{after->instructions,next.session_.mode(),true,boundary.requestsCompleteThroughReturn};
            if(devices.interrupts.completeFastOrdinary(completion)!=irq::Status::ready||
               !next.session_.acknowledgeFastOrdinary(next.session_.retiredInstructions(),completion.mode)){
                result.status=Status::arbitration;
                return result;
            }
        }
        next.afterLongInterrupt_=false;
        if(result.servicedAudio){
            result.transportStatus=publish(result.prelude);
            if(result.transportStatus!=peer::Status::applied){result.status=Status::transport;return result;}
        }
        board=devices;
        *this=next;
        result.status=stepStatus==Serial::applied?Status::returned:Status::waiting;
        result.continuation=stepStatus==Serial::applied?0x5525f:0;
        return result;
    }

};
}

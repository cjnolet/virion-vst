#pragma once

#include "ti2_canonical_frame_service.hpp"
#include "ti2_canonical_frame_utilities.hpp"
#include "ti2_canonical_serial_sync.hpp"

namespace virion::ti2::canonical_post_serial_frame {
using Registers=canonical_registers::State;
using Space=wave_cache::Space;
using Journal=program_context::Journal;

enum class Status {readyForVoices,serialIncomplete,dependencyRejected};
struct Result {
    Status status=Status::serialIncomplete;
    unsigned endpoint=0x5206d;
    unsigned dependencyStatus=0;
    unsigned continuation=0;
    canonical_load_governor::Frontier load{};
    explicit operator bool()const noexcept{return status==Status::readyForVoices;}
};

// The caller owns the two original returns (P56341 and P5384D). Only the
// completed P5206D session supplies the registers and ordered writes. Its
// original RAM snapshot must remain valid until the entire frame publishes.
// Policies stage journal writes only, and must protect their own copied state.
// P54BA5 is the original literal RTS. P54149 only calls P54AE2 and returns.
template<class Read,class Writes,std::size_t EventCapacity,
         class Events=canonical_frame_service::RejectCalls>
Result prepare(const canonical_serial_sync::Session<Writes,EventCapacity>& serial,
               Registers& registers,const Read& read,Writes& writes,
               const Events& events={})noexcept {
    if(serial.entry()!=0x5206d||serial.status()!=canonical_serial_sync::Status::applied||
       serial.fastOrdinaryCompletionRequired())
        return {Status::serialIncomplete,0x5206d,unsigned(serial.status())};

    auto next=serial.provisionalRegisters();
    auto pending=serial.provisionalWrites();
    canonical_frame_utilities::Reject reject;
    const auto counter=canonical_frame_utilities::process(0x5ce77,next,read,pending,reject);
    if(!counter)return {Status::dependencyRejected,0x5ce77,unsigned(counter.status)};

    canonical_clock::detail::IO<Read,Writes> io{read,pending};
    for(const unsigned entry:{0x54ba5u,0x55a4du}){
        if(!canonical_frame_service::detail::execute(entry,next,io,events)||
           io.status!=canonical_clock::Status::applied){
            const auto status=io.status==canonical_clock::Status::applied
                ?canonical_clock::Status::unsupportedCall:io.status;
            return {Status::dependencyRejected,entry,unsigned(status)};
        }
    }

    canonical_load_governor::Frontier load;
    const auto governed=canonical_load_governor::process(
        canonical_load_governor::Entry::service548EA,next,read,pending,load);
    if(governed!=canonical_load_governor::Status::applied)
        return {Status::dependencyRejected,0x548ea,unsigned(governed)};
    const auto finished=canonical_quality::process(0x54ae2,next,read,pending);
    if(!finished)return {Status::dependencyRejected,
                         finished.missingEntry?finished.missingEntry:0x54ae2,unsigned(finished.status)};

    registers=next;
    writes=pending;
    return {Status::readyForVoices,0,0,0xde0,load};
}
}

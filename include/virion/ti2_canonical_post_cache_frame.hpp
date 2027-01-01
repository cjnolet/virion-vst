#pragma once

#include "ti2_canonical_cache_service.hpp"
#include "ti2_canonical_program_supervisor.hpp"

namespace virion::ti2::canonical_post_cache_frame {
using Registers=canonical_registers::State;
using ReturnStack=canonical_registers::ReturnStack;
using Space=wave_cache::Space;
using Journal=program_context::Journal;

enum class Status {readyForOutput,cacheIncomplete,bufferRejected,retainedRejected,readyForRetained};
struct Result {
    Status status=Status::cacheIncomplete;
    unsigned endpoint=0x5fbab;
    unsigned dependencyStatus=0;
    unsigned continuation=0;
    explicit operator bool()const noexcept{
        return status==Status::readyForOutput||status==Status::readyForRetained;
    }
};

// P5385B calls P5CC42 after the actual P5FBAB return. P5385D then jumps
// to P545FE. The separate staged cache owner must have published its last
// plan and admitted events into read. Pending DMA remains with its resource
// owner. A nonempty buffer result must publish before a staged P545FE visit.
template<class Read,class Writes=Journal>
Result prepareRetained(const canonical_cache_service::Cursor& cache,Registers& registers,
                       const Read& read,Writes& writes)noexcept {
    using Cache=canonical_cache_service::Phase;
    using Completion=canonical_cache_service::Completion;
    if(cache.phase!=Cache::done||cache.completion==Completion::more||!canonical_cache_service::valid(cache))
        return {};

    auto next=cache.registers;
    auto pending=writes;
    const auto buffer=canonical_buffer_owner::process(
        canonical_buffer_owner::Entry::service5CC42,next,read,pending);
    if(buffer!=canonical_buffer_owner::Status::applied)
        return {Status::bufferRejected,0x5cc42,unsigned(buffer),0};
    registers=next;
    writes=pending;
    return {Status::readyForRetained,0,0,0x545fe};
}

// Atomic path for a retained graph whose actual callers fit one journal.
// The original post-cache SSH/LA is required for any active retained calls.
template<class Read,class Calls,class Writes=Journal>
Result prepare(const canonical_cache_service::Cursor& cache,Registers& registers,
               const Read& read,Writes& writes,Calls& calls,const ReturnStack& stack,
               unsigned loopAddress)noexcept {
    auto next=registers;
    auto pending=writes;
    auto dependencies=calls;
    const auto buffer=prepareRetained(cache,next,read,pending);
    if(!buffer)return buffer;
    const auto retained=canonical_program_supervisor::process(
        0x545fe,next,read,pending,dependencies,&stack,loopAddress);
    if(!retained||retained.nextEntry!=0x5385f)
        return {Status::retainedRejected,retained.endpoint?retained.endpoint:0x545fe,
                unsigned(retained.status),0};

    registers=next;
    writes=pending;
    calls=dependencies;
    return {Status::readyForOutput,0,0,retained.nextEntry};
}
}

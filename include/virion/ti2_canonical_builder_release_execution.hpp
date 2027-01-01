#pragma once

#include "ti2_canonical_program_builder.hpp"
#include "ti2_canonical_resource_execution.hpp"

namespace virion::ti2::canonical_builder_release_execution {
namespace builder = canonical_program_builder;
namespace resource = canonical_resource_execution;
using ReleasePhase = canonical_builder_workspace::ReleasePhase;
using ReturnStack = canonical_registers::ReturnStack;

struct Result {
    resource::Result status = resource::Result::applied;
    unsigned continuation = 0;
    explicit operator bool() const noexcept { return status == resource::Result::applied; }
};

namespace detail {
struct Call { unsigned source, count, following; };
constexpr std::array<Call,5> calls{{
    {0x1f8c,4000,0x5522e}, {0x1f97,400,0x55234}, {0x54d04,80,0x5523a},
    {0x54dba,200,0x55240}, {0x57e30,128,0x55246},
}};

template<class Read,class Writes,class Prelude>
Result step(builder::Cursor& cursor, resource::Execution& execution, const ReturnStack& stack,
            const Read& read, Writes& writes, Prelude& prelude, std::uint64_t maximumInstructions) noexcept {
    if (cursor.phase != builder::Phase::release55222 || unsigned(cursor.release) >= calls.size() ||
        !canonical_builder_workspace::detail::valid(cursor.registers) || !execution.validEpoch() ||
        !stack.valid() || !stack.size || !maximumInstructions) return {resource::Result::invalidInput,0};

    auto next = cursor;
    auto epoch = execution;
    auto pending = writes;
    auto peripherals = prelude;
    resource::detail::Machine<Read,Writes,Prelude> machine{read,pending,next.registers,epoch,maximumInstructions};
    if constexpr (!std::is_same_v<Prelude,resource::detail::LegacyPrelude>) machine.sharedPrelude = &peripherals;

    bool releaseNeeded = true;
    if (cursor.release == ReleasePhase::begin) {
        machine.op([&] { next.registers.a = std::int64_t(machine.x(0x550a9))*machine.q; });
        machine.op([&] { releaseNeeded = next.registers.a != 0; next.registers.x0 = 0; });
        machine.nop(); // P55225 JEQ
        if (releaseNeeded) machine.op([&] { machine.put(0x550a9,next.registers.x0); });
    }

    const auto& call = calls[unsigned(cursor.release)];
    unsigned continuation = call.following;
    if (releaseNeeded) {
        machine.op([&] { next.registers.y1 = machine.x(call.source); });
        machine.op([&] { next.registers.y0 = int(call.count); });
        machine.nop(); // JSR P53BDC retains the same outer caller frame.
        if (machine.good() && next.registers.y1 < 0) return {resource::Result::invalidInput,0};
        machine.free();
        next.release = ReleasePhase(unsigned(next.release)+1);
    }
    if (!releaseNeeded || next.release == ReleasePhase::done) {
        machine.nop(); // Original RTS at P101 or P55246.
        next.release = ReleasePhase::done;
        next.phase = builder::Phase::done;
        continuation = stack.top[0];
    }

    if (machine.error != resource::Result::applied) return {machine.error,0};
    using S = resource::Status;
    if (machine.status != S::applied) {
        const auto status = machine.status == S::missingWord ? resource::Result::memory :
                            machine.status == S::capacity ? resource::Result::capacity :
                            machine.status == S::invalidAddress || machine.status == S::unsupportedAddressing
                            ? resource::Result::address : resource::Result::invalidInput;
        return {status,0};
    }
    cursor = next;
    execution = epoch;
    writes = pending;
    prelude = peripherals;
    return {resource::Result::applied,continuation};
}
} // namespace detail

// Execute one original P55222 workspace release and its actual P53BDC
// instructions. A transfer starts at its DCR store and may remain active at
// the next boundary. The caller advances the same live epoch across calls.
// This form serves a declared DMA0-only epoch.
template<class Read,class Writes>
Result stepDMAOnly(builder::Cursor& cursor, resource::Execution& execution, const ReturnStack& stack,
                   const Read& read, Writes& writes, std::uint64_t maximumInstructions) noexcept {
    resource::detail::LegacyPrelude prelude;
    return detail::step(cursor,execution,stack,read,writes,prelude,maximumInstructions);
}

// The shared prelude owns any additional interrupts and peripheral events
// both in the P55222 wrapper and in the annotated native resource body.
template<class Read,class Writes,class Prelude>
Result step(builder::Cursor& cursor, resource::Execution& execution, const ReturnStack& stack,
            const Read& read, Writes& writes, Prelude& prelude, std::uint64_t maximumInstructions) noexcept {
    return detail::step(cursor,execution,stack,read,writes,prelude,maximumInstructions);
}
} // namespace virion::ti2::canonical_builder_release_execution

#pragma once

#include "ti2_canonical_input_frame.hpp"
#include "ti2_canonical_program_builder.hpp"
#include "ti2_canonical_resource_execution.hpp"

namespace virion::ti2::canonical_pre_output_frame {
namespace builder = canonical_program_builder;
namespace resource = canonical_resource_execution;
using Registers = canonical_registers::State;

enum class Status { applied, inputRejected, builderIncomplete, resourceEpochInvalid, reclaimRejected };
struct Result {
    Status status = Status::applied;
    unsigned endpoint = 0;
    unsigned dependencyStatus = 0;
    unsigned continuation = 0;
    explicit operator bool() const noexcept { return status == Status::applied; }
};

// P5385F invokes the input owner before the staged P550AA builder. Its
// real return registers seed that builder, including the existing R7 meter.
// CPU/interrupt effects between P53861 and P550AA belong to the caller.
template<class Read,class Writes>
Result begin(const Registers& input, const Read& read, Writes& writes, builder::Cursor& cursor) noexcept {
    auto next = input;
    const auto mixed = canonical_input_frame::process(next, read, writes);
    if (!mixed) return {Status::inputRejected, mixed.endpoint ? mixed.endpoint : 0x5213e, unsigned(mixed.status), 0};
    cursor = {next, builder::Phase::begin550AA, canonical_builder_workspace::ReleasePhase::begin};
    return {Status::applied, 0, 0, 0x53861};
}

namespace detail {
template<class Reclaim>
Result finish(const builder::Cursor& completed, const resource::Execution& execution, const Reclaim& reclaim) noexcept {
    if (completed.phase != builder::Phase::done) return {Status::builderIncomplete, 0x550aa, 0, 0};
    if (!execution.validEpoch()) return {Status::resourceEpochInvalid, 0x53c24, 0, 0};
    const auto serviced = reclaim();
    if (serviced != resource::Result::applied) return {Status::reclaimRejected, 0x53c24, unsigned(serviced), 0};
    return {Status::applied, 0, 0, 0x53865};
}
} // namespace detail

// P53863 invokes P53C24 only after the builder's actual RTS. The owner must
// have committed all builder stores and consumed any issued DMA commands at
// their real arm points. Registers and the DMA epoch must be the live callee
// entry after the P53863 JSR. This entry executes a declared DMA0-only window.
template<class Read,class Writes>
Result finishDMAOnly(const builder::Cursor& completed, Registers& registers,
                     resource::Execution& execution, const Read& read, Writes& writes,
                     std::uint64_t maximumInstructions) noexcept {
    return detail::finish(completed, execution, [&] {
        return resource::process(resource::Entry::poll53C24, registers, execution, read, writes, maximumInstructions);
    });
}

// When other interrupt/peripheral sources may run, their actual prelude must
// accompany the reclamation instructions and the native DMA owner.
template<class Read,class Writes,class Prelude>
Result finish(const builder::Cursor& completed, Registers& registers, resource::Execution& execution,
              const Read& read, Writes& writes, Prelude& prelude, std::uint64_t maximumInstructions) noexcept {
    return detail::finish(completed, execution, [&] {
        return resource::processWithPrelude(resource::Entry::poll53C24, registers, execution,
                                            read, writes, prelude, maximumInstructions);
    });
}
} // namespace virion::ti2::canonical_pre_output_frame

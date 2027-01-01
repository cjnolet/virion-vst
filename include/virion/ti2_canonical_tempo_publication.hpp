#pragma once

#include "ti2_canonical_clock.hpp"
#include "ti2_canonical_wait_epoch.hpp"
#include <dsp_lab/runtime_accumulator_flags.hpp>

namespace virion::ti2::canonical_tempo_publication {
using Registers=canonical_registers::State;
using ReturnStack=canonical_registers::ReturnStack;
using Space=canonical_clock::Space;
using Journal=program_context::Journal;
using canonical_wait_epoch::BridgeInterval;
using canonical_wait_epoch::BridgeResult;
using canonical_wait_epoch::BridgeStatus;

inline constexpr unsigned entry=0x53107;
inline constexpr unsigned continuation=0x53109;
inline constexpr unsigned retiredInstructions=21;
inline constexpr unsigned modelCycles=49;

struct Cursor {
    Registers registers;
    ReturnStack returns;
    unsigned status=0;
    unsigned pc=entry;
    bool knownOriginalBody=false;
};

namespace detail {
inline std::optional<unsigned> publicationFlags(unsigned status,canonical_clock::Word rate)noexcept {
    using namespace dsp_lab::runtime;
    constexpr std::uint64_t mask=0xffffffffffffffULL;
    constexpr std::int64_t unit=0x1000000;
    const Dsp56300Accumulator56 loaded{std::uint64_t(std::int64_t(rate)*unit)&mask,status};
    const auto divided=shiftRightDsp56300Accumulator56(loaded,7);
    if(!divided)return {};
    const auto doubled=shiftLeftDsp56300Accumulator56(*divided,8);
    if(!doubled)return {};
    const auto value=dsp_lab::sign_extend(doubled->accumulator,56);
    constexpr std::int64_t limit=0x800000*unit;
    // The shifts update CCR. Reading the accumulator as a 24-bit word can
    // additionally set L, which latches across the next load and shifts.
    return doubled->status | (value< -limit || value>=limit ? 0x40u : 0u);
}
}

// Quiet original P53107 JSR P5311C, then P50EEB RTS to P53109. The
// caller has admitted the fixed code/SR mode and supplies the live return
// stack, program reader and actual distance to the earliest board prelude.
// Stack depth and older entries are unchanged by the paired call and return.
// If an event must be serviced inside the call, leave all state for the caller.
template<class Read,class ReadProgram,class Writes=Journal>
BridgeResult stepQuiet(Cursor& cursor,const Read& read,const ReadProgram& program,
                       Writes& writes,const BridgeInterval& interval)noexcept {
    if(cursor.pc!=entry||!cursor.knownOriginalBody||!cursor.returns.valid()||
       !cursor.returns.size||cursor.returns.size>13||cursor.returns.top[0]!=0x53844||
       cursor.status>0xffffffu||(cursor.status&0x326c00u))return {};
    if(!interval.interruptsComplete||interval.interruptPending||
       interval.instructionsBeforePrelude<retiredInstructions)return {BridgeStatus::eventBoundary};
    if(program(0x50eeb)!=0xc)return {BridgeStatus::unknownTiming};

    auto next=cursor.registers;
    canonical_clock::detail::IO<Read,Writes> facts{read,writes};
    const auto liveRate=facts.read(Space::y,0x53ec0);
    const auto smoothRate=facts.read(Space::y,0x53ec1);
    if(!liveRate||!smoothRate)return {BridgeStatus::body};
    const auto firstFlags=detail::publicationFlags(cursor.status,*liveRate);
    const auto status=firstFlags?detail::publicationFlags(*firstFlags,*smoothRate):std::nullopt;
    if(!status||canonical_clock::process(0x5311c,next,read,writes)!=canonical_clock::Status::applied)
        return {BridgeStatus::body};

    cursor.registers=next;
    cursor.status=*status;
    cursor.pc=continuation;
    return {BridgeStatus::applied,retiredInstructions,modelCycles,continuation};
}
}

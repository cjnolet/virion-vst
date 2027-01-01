#pragma once

#include "ti2_boot_ram.hpp"
#include "ti2_canonical_cold_serial_call.hpp"
#include "ti2_canonical_hdi08.hpp"

namespace virion::ti2::canonical_cold_host_setup {
namespace hdi=canonical_hdi08;
namespace memory=canonical_memory;
namespace role=canonical_cold_role;
using canonical_cold_x_serial::Cursor;
using canonical_cold_x_serial::Status;

inline constexpr unsigned entry=canonical_cold_serial_call::terminal;
inline constexpr unsigned callee=0x523c3,terminal=0x4f0fb;

struct Context {
    // The P4F0F9 caller remains on the stack while P523C3 runs.
    std::optional<unsigned> outerSavedStatus;
};
struct Effects {
    std::optional<hdi::Access> hdiAccess;
    std::optional<memory::Seed> memoryWrite;
    std::optional<canonical_esai_clock::Counters> writeAt;
};

// A single ordinary step of the first dispatcher call. An HPCR/HCR wake
// takes effect at its actual port epoch. The board can admit a queued
// receive vector before the next instruction after HPCR enables the port.
// The board arbiter must admit the ordinary step before changing either
// the call carrier or the retained live port.
inline Status step(Cursor& cursor,Context& context,hdi::Port& host,
                   memory::Owner& ram,bool ordinaryAdmitted,Effects& effects) noexcept {
    if(!canonical_cold_serial_call::entered(cursor)||!cursor.callSavedStatus||
       !cursor.stack.size||*cursor.callSavedStatus>0xffffffu||
       context.outerSavedStatus.value_or(0)>0xffffffu)
        return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;
    if(cursor.pc!=entry&&(!context.outerSavedStatus||cursor.stack.size<2||
                          cursor.stack.top[0]!=terminal||cursor.stack.top[1]!=0x51ffe))
        return Status::invalidEntry;

    auto next=cursor;
    auto nextContext=context;
    auto& registers=next.cpu.registers;
    auto& sr=next.cpu.status;
    Effects produced;
    const auto& stores=boot_ram::hostSetupStores;
    unsigned cycles=1;
    unsigned hostAddress=0;
    memory::Word hostValue=0;
    next.pc=cursor.pc+1;
    switch(cursor.pc){
    case entry:
        if(context.outerSavedStatus||cursor.stack.top[0]!=0x51ffe||cursor.stack.size>=63)
            return Status::invalidEntry;
        nextContext.outerSavedStatus=cursor.callSavedStatus;
        canonical_cold_x_tail::detail::push(next.stack,terminal);
        next.callSavedStatus=sr;
        next.pc=callee;cycles=4;break;
    case callee:
        hostAddress=hdi::hpcr;hostValue=0x1c1e;next.pc=0x523c5;cycles=3;break;
    case 0x523c5:
        hostAddress=hdi::hcr;hostValue=1;next.pc=0x523c7;cycles=3;break;
    case 0x523c7: {
        if(!host.snapshot().prepared)return Status::unavailable;
        const auto earlier=unsigned(host.snapshot().portControl)&0xffffffu;
        sr=(sr&~1u)|unsigned(bool(earlier&0x40u));
        hostAddress=hdi::hpcr;
        hostValue=memory::Word(dsp_lab::sign_extend(earlier|0x40u,24));
        cycles=2;break;
    }
    case 0x523c8:
        registers.x0=stores[0].value;
        next.pc=0x523ca;cycles=3;break;
    case 0x523ca:
    case 0x523cb: {
        const auto& store=stores[cursor.pc-0x523ca];
        if(registers.x0!=store.value)return Status::invalidEntry;
        produced.memoryWrite=store;
        cycles=2;break;
    }
    case 0x523cc:
        next.pc=0x19b;cycles=3;break;
    case 0x19b:
        registers.b=0;registers.x0=stores[2].value;
        sr=(sr&~0x2au)|0x14u;
        next.pc=0x19d;cycles=3;break;
    case 0x19d:
        if(registers.x0!=stores[2].value)return Status::invalidEntry;
        produced.memoryWrite=stores[2];
        next.pc=0x19f;cycles=3;break;
    case 0x19f:
        if(registers.b!=0)return Status::invalidEntry;
        produced.memoryWrite=stores[3];
        next.pc=0x1a1;cycles=3;break;
    case 0x1a1:
        canonical_cold_x_tail::detail::pop(next.stack);
        next.callSavedStatus=nextContext.outerSavedStatus;
        nextContext.outerSavedStatus.reset();
        next.pc=terminal;cycles=3;break;
    default:return Status::invalidEntry;
    }
    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(hostAddress){
        const auto access=host.write(hdi::Space::x,hostAddress,hostValue,cursor.cpu.counters.instructions);
        if(access.status!=hdi::Status::applied)return Status::portRejected;
        produced.hdiAccess=access;
        produced.writeAt=cursor.cpu.counters;
    }
    if(produced.memoryWrite){
        const auto& store=*produced.memoryWrite;
        if(ram.write(store.area,store.address,store.value)!=memory::Status::applied)
            return Status::portRejected;
        produced.writeAt=cursor.cpu.counters;
    }
    context=nextContext;
    cursor=next;
    effects=produced;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_host_setup

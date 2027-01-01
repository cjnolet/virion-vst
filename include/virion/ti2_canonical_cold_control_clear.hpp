#pragma once

#include "ti2_canonical_cold_host_setup.hpp"
#include "ti2_canonical_startup.hpp"

namespace virion::ti2::canonical_cold_control_clear {
namespace mem=canonical_memory;
namespace role=canonical_cold_role;
namespace stack=canonical_cold_x_tail;
using canonical_cold_x_serial::Cursor;
using canonical_cold_x_serial::Status;

inline constexpr unsigned entry=canonical_cold_host_setup::terminal;
inline constexpr unsigned callee=0x51b0b,loopEntry=0x51b0d,loopBody=0x51b0f;
inline constexpr unsigned terminal=0x4f0fd;

struct Context {
    std::optional<unsigned> outerSavedStatus;
    stack::Loop loop;
};

// P51B0B clears one Y word per DO iteration. A live peripheral prelude
// precedes every admitted instruction. The saved LA/LC and loop stack
// remain present while a native IRQ runs and are restored at the last
// iteration, before the caller's separate RTS.
inline Status step(Cursor& cursor,Context& context,mem::Owner& ram,bool ordinaryAdmitted)noexcept {
    if(!canonical_cold_serial_call::entered(cursor)||!cursor.callSavedStatus||
       !cursor.stack.size||*cursor.callSavedStatus>0xffffffu||
       context.outerSavedStatus.value_or(0)>0xffffffu||
       context.loop.address>0xffffffu||context.loop.count>0xffffffu)
        return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;
    auto next=cursor;
    auto nextContext=context;
    auto& nextLoop=nextContext.loop;
    auto& registers=next.cpu.registers;
    auto& sr=next.cpu.status;
    const auto& originalLoop=context.loop;
    using canonical_startup::controlClearBase;
    using canonical_startup::controlClearWords;
    if(cursor.pc!=entry&&(!context.outerSavedStatus||
       cursor.stack.size<(originalLoop.saved?4u:2u)||
       cursor.stack.top[originalLoop.saved?2u:0u]!=terminal))
        return Status::invalidEntry;
    next.pc=cursor.pc+1;
    unsigned cycles=1;
    std::optional<unsigned> clearAddress;
    switch(cursor.pc){
    case entry:
        if(context.outerSavedStatus||context.loop.saved||cursor.stack.size>=63||
           cursor.stack.top[0]!=0x51ffe)
            return Status::invalidEntry;
        stack::detail::push(next.stack,terminal);
        nextContext.outerSavedStatus=cursor.callSavedStatus;
        next.callSavedStatus=sr;
        next.pc=callee;cycles=4;break;
    case callee:
        registers.a=0;
        registers.r[5]=controlClearBase;
        sr=(sr&~0x2au)|0x14u;
        next.pc=loopEntry;cycles=3;break;
    case loopEntry:
        if(originalLoop.saved||cursor.stack.size>61||registers.m[5]!=0xffffffu)
            return Status::invalidEntry;
        stack::detail::push(next.stack,originalLoop.address);
        stack::detail::push(next.stack,loopBody);
        nextLoop={loopBody,controlClearWords,stack::SavedLoop{sr,originalLoop.count}};
        sr=(sr&~stack::detail::loopFlags)|stack::detail::countedLoop;
        next.pc=loopBody;cycles=5;break;
    case loopBody:
        if(!originalLoop.saved||originalLoop.address!=loopBody||!originalLoop.count||
           originalLoop.count>controlClearWords||cursor.stack.top[0]!=loopBody||
           !(sr&stack::detail::countedLoop)||registers.m[5]!=0xffffffu||
           registers.a!=0||registers.r[5]!=controlClearBase+controlClearWords-originalLoop.count)
            return Status::invalidEntry;
        clearAddress=registers.r[5]++;
        if(originalLoop.count>1){
            --nextLoop.count;
            next.pc=loopBody;
        }else{
            sr=(sr&~stack::detail::loopFlags)|(originalLoop.saved->status&stack::detail::loopFlags);
            stack::detail::pop(next.stack);
            nextLoop={next.stack.top[0],originalLoop.saved->count,{}};
            stack::detail::pop(next.stack);
        }
        break;
    case 0x51b10:
        if(originalLoop.saved)return Status::invalidEntry;
        stack::detail::pop(next.stack);
        next.callSavedStatus=nextContext.outerSavedStatus;
        nextContext.outerSavedStatus.reset();
        next.pc=terminal;cycles=3;break;
    default:return Status::invalidEntry;
    }
    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(clearAddress&&ram.write(mem::Area::y,*clearAddress,0)!=mem::Status::applied)
        return Status::portRejected;
    cursor=next;
    context=nextContext;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_control_clear

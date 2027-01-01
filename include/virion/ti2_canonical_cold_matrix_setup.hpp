#pragma once

#include "ti2_canonical_cold_control_clear.hpp"
#include "ti2_canonical_cold_part_address.hpp"

namespace virion::ti2::canonical_cold_matrix_setup {
namespace mem=canonical_memory;
namespace role=canonical_cold_role;
namespace stack=canonical_cold_x_tail;
using canonical_cold_x_serial::Cursor;
using canonical_cold_x_serial::Status;

inline constexpr unsigned entry=canonical_cold_control_clear::terminal;
inline constexpr unsigned callee=0x51dc1,terminal=0x4f0ff;

struct Context {
    stack::Loop loop;
    std::optional<unsigned> outerSavedStatus;
    std::optional<unsigned> matrixSavedStatus;
};

namespace detail {
inline constexpr unsigned partBase=canonical_cold_part_address::singlePart,partOffset=0xb3;
inline constexpr unsigned sources=0x481ab,disabledSource=0x481c0,partEnd=partBase+94;
inline constexpr wave_cache::I unit=wave_cache::I{1}<<24;

struct LaneLoop {unsigned control,begin,end,iterations;};
inline constexpr std::array<LaneLoop,6> matrixLoops{{
    {0x51dc7,0x51dc9,0x51dca,20},
    {0x51dcc,0x51dce,0x51dd8,3},
    {0x51dd8,0x51dda,0x51dde,2},
    {0x51dde,0x51de0,0x51dea,3},
    {0x51dea,0x51dec,0x51df3,20},
    {0x51df7,0x51df9,0x51e09,20}
}};

inline const LaneLoop* loopStartingAt(unsigned pc) noexcept {
    for(const auto& loop:matrixLoops)if(loop.control==pc)return &loop;
    return nullptr;
}

inline const LaneLoop* loopContaining(unsigned pc) noexcept {
    for(const auto& loop:matrixLoops)if(pc>=loop.begin&&pc<loop.end)return &loop;
    return nullptr;
}
} // namespace detail

// Retire one admitted instruction of the cold Single matrix initialization.
// The stores become visible to the board independently, and the active DO
// context remains on the hardware stack while the board admits a live IRQ.
inline Status step(Cursor& cursor,Context& context,mem::Owner& ram,bool ordinaryAdmitted)noexcept {
    using namespace detail;
    const auto at=cursor.pc;
    const auto& loop=context.loop;
    const auto& earlier=cursor.cpu.registers;
    if(!canonical_cold_serial_call::entered(cursor)||!cursor.callSavedStatus||
       *cursor.callSavedStatus>0xffffffu||context.outerSavedStatus.value_or(0)>0xffffffu||
       context.matrixSavedStatus.value_or(0)>0xffffffu||loop.address>0xffffffu||loop.count>0xffffffu||
       earlier.m[0]!=0xffffffu||earlier.m[1]!=0xffffffu||earlier.m[4]!=0xffffffu)
        return Status::invalidEntry;
    const bool partCall=at>=0x1d6&&at<=0x1de;
    const unsigned frameDepth=partCall?1u:loop.saved?2u:0u;
    const auto* active=loopContaining(at);
    if(bool(active)!=bool(loop.saved))return Status::invalidEntry;
    if(at>=terminal&&at<callee)return Status::invalidEntry;
    if(at==entry){
        if(context.outerSavedStatus||context.matrixSavedStatus||loop.saved||
           cursor.stack.size!=1||cursor.stack.top[0]!=0x51ffe)
            return Status::invalidEntry;
    }else if(!context.outerSavedStatus||partCall!=bool(context.matrixSavedStatus)||
             cursor.stack.size!=frameDepth+2||cursor.stack.top[frameDepth]!=terminal||
             cursor.stack.top[frameDepth+1]!=0x51ffe||
             (partCall&&cursor.stack.top[0]!=0x51dcb)||
             (loop.saved&&!(cursor.cpu.status&stack::detail::countedLoop)))
        return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;

    auto next=cursor;
    auto updated=context;
    auto& r=next.cpu.registers;
    auto& sr=next.cpu.status;
    auto& nextLoop=updated.loop;
    unsigned cycles=1;
    next.pc=at+1;
    std::optional<mem::Seed> store;
    const auto clearA=[&]{r.a=0;sr=(sr&~0x2au)|0x14u;};
    const auto xStore=[&](mem::Word value){store=mem::Seed{mem::Area::x,r.r[1]+partOffset,value};next.pc=at+2;cycles=3;};
    const auto yStore=[&](mem::Word value){store=mem::Seed{mem::Area::y,r.r[4]+partOffset,value};next.pc=at+2;cycles=3;};

    if(active){
        if(loop.address!=active->end-1||!loop.count||loop.count>active->iterations||
           cursor.stack.top[0]!=active->begin||loop.saved->status>0xffffffu||loop.saved->count>0xffffffu)
            return Status::invalidEntry;
        if(active!=matrixLoops.data()&&(r.r[1]<partBase||r.r[1]>partEnd||r.r[4]<partBase||r.r[4]>partEnd))
            return Status::invalidEntry;
    }else if(const auto* start=loopStartingAt(at)){
        stack::detail::push(next.stack,loop.address);
        stack::detail::push(next.stack,start->begin);
        nextLoop={start->end-1,start->iterations,stack::SavedLoop{sr,loop.count}};
        sr=(sr&~stack::detail::loopFlags)|stack::detail::countedLoop;
        next.pc=start->begin;cycles=5;
        if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
        cursor=next;context=updated;
        return Status::applied;
    }

    switch(at){
    case entry:
        updated.outerSavedStatus=cursor.callSavedStatus;
        stack::detail::push(next.stack,terminal);
        next.callSavedStatus=sr;
        next.pc=callee;cycles=4;break;
    case callee:r.r[1]=partBase;next.pc=0x51dc3;cycles=3;break;
    case 0x51dc3:r.x0=-65536;break;
    case 0x51dc4:store=mem::Seed{mem::Area::y,2,r.x0};cycles=2;break;
    case 0x51dc5:clearA();r.r[0]=sources;next.pc=0x51dc7;cycles=3;break;
    case 0x51dc9:
        if(!loop.saved||r.r[0]!=sources+matrixLoops[0].iterations-loop.count||r.a!=0)
            return Status::invalidEntry;
        store=mem::Seed{mem::Area::x,r.r[0]++,0};break;
    case 0x51dca:
        if(r.r[1]!=partBase||loop.saved)return Status::invalidEntry;
        updated.matrixSavedStatus=cursor.callSavedStatus;
        stack::detail::push(next.stack,0x51dcb);
        next.callSavedStatus=sr;
        next.pc=0x1d6;cycles=3;break;
    case 0x1d6:case 0x1d8:case 0x1d9:case 0x1da:case 0x1dc:case 0x1dd:
        if(!canonical_cold_part_address::step(next,at,cycles))return Status::invalidEntry;
        break;
    case 0x1de:
        stack::detail::pop(next.stack);
        next.callSavedStatus=updated.matrixSavedStatus;
        updated.matrixSavedStatus.reset();
        next.pc=0x51dcb;cycles=3;break;
    case 0x51dcb:clearA();r.b=0;break;
    case 0x51dce:case 0x51dd4:case 0x51de0:case 0x51de6:
    case 0x51dec:case 0x51dff:case 0x51e05:
        xStore(wave_cache::transfer(r.a));break;
    case 0x51dd0:case 0x51dda:case 0x51de2:case 0x51dfb:
        yStore(wave_cache::transfer(r.a));break;
    case 0x51dee:yStore(wave_cache::transfer(r.b));break;
    case 0x51df9:xStore(r.x0);break;
    case 0x51e01:yStore(r.x1);break;
    case 0x51dd2:case 0x51dd6:case 0x51ddc:case 0x51de4:case 0x51de8:
    case 0x51df1:case 0x51dfd:case 0x51e03:case 0x51e07:
        ++r.r[1];break;
    case 0x51dd3:case 0x51dd7:case 0x51ddd:case 0x51de5:case 0x51de9:
    case 0x51df2:case 0x51dfe:case 0x51e04:case 0x51e08:
        ++r.r[4];break;
    case 0x51df0:
        if(!loop.saved||r.b!=wave_cache::I(3*(20-loop.count))*unit)
            return Status::invalidEntry;
        r.b+=3*unit;sr=(sr&~0x0fu)|0x10u;break;
    case 0x51df3:r.x0=disabledSource;next.pc=0x51df5;cycles=3;break;
    case 0x51df5:r.x1=1;next.pc=0x51df7;cycles=3;break;
    case 0x51e09:
        if(loop.saved||r.r[1]!=partEnd||r.r[4]!=r.r[1])return Status::invalidEntry;
        stack::detail::pop(next.stack);
        next.callSavedStatus=updated.outerSavedStatus;
        updated.outerSavedStatus.reset();
        next.pc=terminal;cycles=3;break;
    default:return Status::invalidEntry;
    }

    if(loop.saved&&at==loop.address){
        if(loop.count>1){
            --nextLoop.count;
            next.pc=next.stack.top[0];
        }else{
            sr=(sr&~stack::detail::loopFlags)|(loop.saved->status&stack::detail::loopFlags);
            stack::detail::pop(next.stack);
            nextLoop={next.stack.top[0],loop.saved->count,{}};
            stack::detail::pop(next.stack);
        }
    }
    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(store&&ram.write(store->area,store->address,store->value)!=mem::Status::applied)
        return Status::portRejected;
    cursor=next;
    context=updated;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_matrix_setup

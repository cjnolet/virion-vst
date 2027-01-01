#pragma once

#include "ti2_canonical_cold_control_defaults.hpp"
#include "ti2_canonical_cold_part_address.hpp"

namespace virion::ti2::canonical_cold_part_defaults {
namespace mem=canonical_memory;
namespace role=canonical_cold_role;
namespace stack=canonical_cold_x_tail;
namespace address=canonical_cold_part_address;
using canonical_cold_x_serial::Cursor;
using canonical_cold_x_serial::Status;

inline constexpr unsigned entry=canonical_cold_control_defaults::terminal;
inline constexpr unsigned secondCall=0x4f105,terminal=0x4f107;
inline constexpr unsigned partLoopStart=0x51990,partLoopEnd=0x51997;

struct Context {
    stack::Loop loop;
    std::optional<unsigned> outerSavedStatus;
    std::optional<unsigned> partSavedStatus;
};

// P51983 initializes the one cold Single part, then prepares the inactive
// external-part address. The actual zero-count DO never touches that address.
// P50C89 publishes the signed fixed-point product to the next control word.
inline Status step(Cursor& cursor,Context& context,mem::Owner& ram,bool ordinaryAdmitted)noexcept {
    const auto at=cursor.pc;
    const auto& loop=context.loop;
    const bool dispatcher=at==entry||at==secondCall;
    const bool partAddress=at>=address::entry&&at<=address::returnInstruction;
    const bool partEntry=at>=partLoopStart&&at<=partLoopEnd;
    const unsigned frames=partAddress?1u:partEntry?2u:0u;
    const unsigned returnedTo=at>=0x50c89&&at<=0x50c8e?terminal:secondCall;
    if(!canonical_cold_serial_call::entered(cursor)||!cursor.callSavedStatus||
       *cursor.callSavedStatus>0xffffffu||context.outerSavedStatus.value_or(0)>0xffffffu||
       context.partSavedStatus.value_or(0)>0xffffffu||partEntry!=bool(loop.saved)||
       partAddress!=bool(context.partSavedStatus)||loop.address>0xffffffu||loop.count>0xffffffu)
        return Status::invalidEntry;
    if(dispatcher){
        if(context.outerSavedStatus||cursor.stack.size!=1||cursor.stack.top[0]!=0x51ffe)
            return Status::invalidEntry;
    }else if(!context.outerSavedStatus||cursor.stack.size!=frames+2||
             cursor.stack.top[frames]!=returnedTo||cursor.stack.top[frames+1]!=0x51ffe||
             (partAddress&&cursor.stack.top[0]!=0x5199c)||
             (partEntry&&(cursor.stack.top[0]!=partLoopStart||loop.address!=partLoopEnd||
                          loop.count!=1||!(cursor.cpu.status&stack::detail::countedLoop))))
        return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;

    auto next=cursor;
    auto updated=context;
    auto& r=next.cpu.registers;
    auto& sr=next.cpu.status;
    next.pc=at+1;
    unsigned cycles=1;
    std::optional<mem::Seed> store;
    const auto longMove=[&]{next.pc=at+2;cycles=3;};

    switch(at){
    case entry:
    case secondCall:
        updated.outerSavedStatus=cursor.callSavedStatus;
        stack::detail::push(next.stack,at==entry?secondCall:terminal);
        next.callSavedStatus=sr;
        next.pc=at==entry?0x51983:0x50c89;cycles=4;break;
    case 0x51983:r.r[1]=address::singlePart;longMove();break;
    case 0x51985:r.n[1]=address::partStride;longMove();break;
    case 0x51987:r.a=0xce1*address::unit;longMove();break;
    case 0x51989:r.x0=address::partStride;longMove();break;
    case 0x5198b:r.x1=0x51608;longMove();break;
    case 0x5198d:r.y1=0;break;
    case 0x5198e:
        if(r.m[1]!=0xffffffu||r.r[1]!=address::singlePart)return Status::invalidEntry;
        stack::detail::push(next.stack,loop.address);
        stack::detail::push(next.stack,partLoopStart);
        updated.loop={partLoopEnd,1,stack::SavedLoop{sr,loop.count}};
        sr=(sr&~stack::detail::loopFlags)|stack::detail::countedLoop;
        next.pc=partLoopStart;cycles=5;break;
    case 0x51990:
    case 0x51992:
    case 0x51994:
        if(r.r[1]!=address::singlePart)return Status::invalidEntry;
        if(at==0x51994)store=mem::Seed{mem::Area::x,r.r[1]+0x9a,r.y1};
        else store=mem::Seed{at==0x51990?mem::Area::x:mem::Area::y,r.r[1]+0x97,wave_cache::transfer(r.a)};
        longMove();break;
    case 0x51996:
        if(r.a!=0xce1*address::unit||r.x0!=address::partStride)return Status::invalidEntry;
        r.a+=r.x0*address::unit;sr=(sr&~0x3fu)|0x10u;break;
    case partLoopEnd:
        if(r.r[1]!=address::singlePart||r.n[1]!=address::partStride||r.m[1]!=0xffffffu)
            return Status::invalidEntry;
        r.r[1]+=r.n[1];
        sr=(sr&~stack::detail::loopFlags)|(loop.saved->status&stack::detail::loopFlags);
        stack::detail::pop(next.stack);
        updated.loop={next.stack.top[0],loop.saved->count,{}};
        stack::detail::pop(next.stack);break;
    case 0x51998:r.r[1]=address::externalPlaceholder;longMove();break;
    case 0x5199a:r.y1=wave_cache::transfer(r.b);break;
    case 0x5199b:
        updated.partSavedStatus=cursor.callSavedStatus;
        stack::detail::push(next.stack,0x5199c);
        next.callSavedStatus=sr;
        next.pc=address::entry;cycles=3;break;
    case 0x1d6:case 0x1d8:case 0x1d9:case 0x1da:case 0x1dc:case 0x1dd:
        if(!address::step(next,at,cycles))return Status::invalidEntry;
        break;
    case address::returnInstruction:
        stack::detail::pop(next.stack);
        next.callSavedStatus=updated.partSavedStatus;
        updated.partSavedStatus.reset();
        next.pc=0x5199c;cycles=3;break;
    case 0x5199c:r.n[1]=2*address::partStride;longMove();break;
    case 0x5199e:r.b=r.y1*address::unit;r.n[4]=r.n[1];break;
    case 0x5199f:r.a=(address::externalPlaceholder+0xa1)*address::unit;longMove();break;
    case 0x519a1:r.x0=2*address::partStride;longMove();break;
    case 0x519a3:next.pc=0x519ae;cycles=5;break;
    case 0x50c89:r.x0=-0x800000;break;
    case 0x50c8a:
        if(r.x0!=-0x800000)return Status::invalidEntry;
        r.b=-r.x0*(address::unit>>13);sr=(sr&~0x3fu)|0x10u;break;
    case 0x50c8b:r.a=0;sr=(sr&~0x2au)|0x14u;break;
    case 0x50c8c:store=mem::Seed{mem::Area::y,0xb48,wave_cache::transfer(r.b)};longMove();break;
    case 0x519ae:
    case 0x50c8e:
        stack::detail::pop(next.stack);
        next.callSavedStatus=updated.outerSavedStatus;
        updated.outerSavedStatus.reset();
        next.pc=returnedTo;cycles=3;break;
    default:return Status::invalidEntry;
    }

    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(store&&ram.write(store->area,store->address,store->value)!=mem::Status::applied)
        return Status::portRejected;
    cursor=next;
    context=updated;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_part_defaults

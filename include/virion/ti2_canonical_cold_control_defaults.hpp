#pragma once

#include "ti2_boot_ram.hpp"
#include "ti2_canonical_cold_matrix_setup.hpp"

namespace virion::ti2::canonical_cold_control_defaults {
namespace mem=canonical_memory;
namespace role=canonical_cold_role;
namespace stack=canonical_cold_x_tail;
using canonical_cold_x_serial::Cursor;
using canonical_cold_x_serial::Status;

inline constexpr unsigned entry=canonical_cold_matrix_setup::terminal;
inline constexpr unsigned secondCall=0x4f101,terminal=0x4f103;

// Publish the live P4F6F5 and P536FB boot defaults at their original stores.
// The existing board owner handles every interrupt and ordinary admission,
// including a transmit interrupt before P536FB and fast receives during it.
inline Status step(Cursor& cursor,std::optional<unsigned>& outerSavedStatus,mem::Owner& ram,
                   bool ordinaryAdmitted)noexcept {
    if(!canonical_cold_serial_call::entered(cursor)||!cursor.callSavedStatus||
       *cursor.callSavedStatus>0xffffffu||outerSavedStatus.value_or(0)>0xffffffu)
        return Status::invalidEntry;
    const auto at=cursor.pc;
    const bool dispatcher=at==entry||at==secondCall;
    const unsigned returnedTo=(at>=0x4f6f5&&at<=0x4f700)?secondCall:terminal;
    if(dispatcher){
        if(outerSavedStatus||cursor.stack.size!=1||cursor.stack.top[0]!=0x51ffe)
            return Status::invalidEntry;
    }else if(!outerSavedStatus||cursor.stack.size!=2||cursor.stack.top[0]!=returnedTo||
             cursor.stack.top[1]!=0x51ffe)
        return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;

    auto next=cursor;
    auto nextSaved=outerSavedStatus;
    auto& x0=next.cpu.registers.x0;
    const auto& words=boot_ram::controlDefaultStores;
    const mem::Seed* store=nullptr;
    unsigned cycles=1;
    next.pc=at+1;
    const auto immediate=[&](unsigned index,unsigned wordsInInstruction=1){
        x0=words[index].value;
        if(wordsInInstruction==2){next.pc=at+2;cycles=3;}
    };
    const auto publish=[&](unsigned index){store=&words[index];next.pc=at+2;cycles=3;};

    switch(at){
    case entry:
    case secondCall:
        nextSaved=cursor.callSavedStatus;
        stack::detail::push(next.stack,at==entry?secondCall:terminal);
        next.callSavedStatus=cursor.cpu.status;
        next.pc=at==entry?0x4f6f5:0x536fb;
        cycles=4;break;
    case 0x4f6f5:immediate(0);break;
    case 0x4f6f6:publish(0);break;
    case 0x4f6f8:immediate(1,2);break;
    case 0x4f6fa:publish(1);break;
    case 0x4f6fc:publish(2);break;
    case 0x4f6fe:publish(3);break;
    case 0x536fb:immediate(4);break;
    case 0x536fc:publish(4);break;
    case 0x536fe:immediate(5);break;
    case 0x536ff:publish(5);break;
    case 0x53701:immediate(6,2);break;
    case 0x53703:publish(6);break;
    case 0x53705:immediate(7,2);break;
    case 0x53707:publish(7);break;
    case 0x53709:immediate(8);break;
    case 0x5370a:publish(8);break;
    case 0x5370c:publish(9);break;
    case 0x4f700:
    case 0x5370e:
        stack::detail::pop(next.stack);
        next.callSavedStatus=nextSaved;
        nextSaved.reset();
        next.pc=returnedTo;cycles=3;break;
    default:return Status::invalidEntry;
    }

    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(store&&ram.write(store->area,store->address,x0)!=mem::Status::applied)
        return Status::portRejected;
    cursor=next;
    outerSavedStatus=nextSaved;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_control_defaults

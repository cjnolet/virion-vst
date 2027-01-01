#pragma once

#include "ti2_canonical_cold_role.hpp"
#include "ti2_canonical_esai_interface.hpp"
#include <algorithm>

namespace virion::ti2::canonical_cold_x_serial {
namespace role=canonical_cold_role;
namespace esai=canonical_esai_interface;
using Stack=canonical_registers::ReturnStack;

enum class Status {applied, invalidEntry, unavailable, clockOverflow, portRejected};

struct Cursor {
    role::Cursor cpu;
    Stack stack;
    unsigned pc=unsigned(role::Stage::complete);
    std::optional<unsigned> callSavedStatus;
};

struct Effects {
    std::optional<role::PortWrite> portWrite;
    std::optional<canonical_esai_clock::Counters> portAt;
    esai::Effects port;
};

namespace detail {
struct Edit {bool receiver;unsigned bit;bool set;};
inline constexpr std::array<Edit,4> master{{{false,2,true},{false,3,true},{false,4,true},{true,0,true}}};
inline constexpr std::array<Edit,7> slave{{{false,3,true},{false,2,true},{false,4,true},{false,5,false},
                                          {true,0,true},{true,1,false},{true,3,false}}};

inline std::optional<Edit> edit(unsigned pc,bool second) noexcept {
    if(second&&pc>=0x51f4d&&pc<0x51f54)return slave[pc-0x51f4d];
    if(!second&&pc>=0x51f48&&pc<0x51f4c)return master[pc-0x51f48];
    return {};
}
}

// Retire one admitted instruction following the authentic role latch. The
// CPU/board caller takes the next peripheral prelude itself; no clock edge
// or IRQ admission is advanced by these setup instructions. An enable write
// still invokes the synchronous first TX slot through the actual X owner.
// The peripheral sees portAt before the instruction retires. The caller
// applies a returned clockRestart at that epoch, rather than after the step.
inline Status step(Cursor& cursor,esai::Interface& x,const esai::DMA& dma,
                   esai::OutputCapacity output,bool clockEnabled,bool preludeAdmitted,
                   Effects& effects) noexcept {
    if(cursor.cpu.stage!=role::Stage::complete||!cursor.cpu.counters.prepared||
       !cursor.stack.valid()||(cursor.cpu.status&0x300u)!=0x300u||cursor.cpu.status>0xffffffu)
        return Status::invalidEntry;
    const auto accumulator=cursor.cpu.registers.a;
    constexpr auto slaveRole=wave_cache::I(0x8000)*0x1000000;
    if(accumulator!=0&&accumulator!=slaveRole)return Status::invalidEntry;
    if(!preludeAdmitted)return Status::unavailable;

    auto next=cursor;
    const bool second=accumulator==slaveRole;
    const auto pc=cursor.pc;
    if(pc==0x51fbd){
        if(bool(cursor.cpu.status&4u)==second)return Status::invalidEntry;
        next.pc=second?0x51fcd:0x51fbe;
    }else if(pc==(second?0x51fcdu:0x51fbeu)){
        if(next.stack.size==63)return Status::invalidEntry;
        const auto count=next.stack.size++;
        std::move_backward(next.stack.top.begin(),next.stack.top.begin()+count,next.stack.top.begin()+count+1);
        next.stack.top[0]=pc+2;
        next.callSavedStatus=next.cpu.status;
        next.pc=second?0x51f4d:0x51f48;
    }else{
        const auto operation=detail::edit(pc,second);
        if(!operation||!cursor.callSavedStatus||!cursor.stack.size||
           cursor.stack.top[0]!=(second?0x51fcfu:0x51fc0u))return Status::invalidEntry;
        if(!x.snapshot().valid()||x.snapshot().bank!=esai::Bank::x)return Status::unavailable;
        if(!role::detail::advance(next.cpu.counters,1,2))return Status::clockOverflow;
        const auto old=unsigned(operation->receiver?x.snapshot().rcr:x.snapshot().tcr)&0xffffffu;
        const auto mask=1u<<operation->bit;
        const auto word=operation->set?(old|mask):(old&~mask);
        const auto value=wave_cache::Word(dsp_lab::sign_extend(word,24));
        const auto update=operation->receiver?x.writeRCR(value):x.writeTCR(value,clockEnabled,dma,output);
        if(update.status!=esai::Status::applied)return Status::portRejected;
        next.cpu.status=(next.cpu.status&~1u)|(bool(old&mask)?1u:0u);
        next.pc=pc+1;
        effects={role::PortWrite{operation->receiver?0xffffb7u:0xffffb5u,word,1,2},
                 cursor.cpu.counters,update.effects};
        cursor=next;
        return Status::applied;
    }

    if(!role::detail::advance(next.cpu.counters,1,4))return Status::clockOverflow;
    effects={};
    cursor=next;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_x_serial

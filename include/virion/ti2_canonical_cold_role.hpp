#pragma once

#include "ti2_canonical_bus.hpp"
#include "ti2_canonical_esai_clock.hpp"
#include "ti2_canonical_registers.hpp"

namespace virion::ti2::canonical_cold_role {

enum class Status {applied, wrongEntry, unavailable, unknownRole, capacity, clockOverflow};
enum class Stage : unsigned {setup=0x51fa3, role=0x51fb3, complete=0x51fbd};

struct Cursor {
    canonical_registers::State registers;
    canonical_esai_clock::Counters counters;
    unsigned status=0;
    Stage stage=Stage::setup;
};

struct PortWrite {
    unsigned address;
    unsigned value;
    unsigned retiredInstructions;
    unsigned modelCycles;
};

inline constexpr unsigned hostPortControl=0xffffc4;
inline constexpr unsigned hostRoleLatch=0xffffc9;
inline constexpr unsigned retainedRole=0x48293;
inline constexpr unsigned setupInstructions=9, setupCycles=26;
inline constexpr unsigned roleInstructions=7, roleCycles=12;

namespace detail {
inline bool advance(canonical_esai_clock::Counters& counters,unsigned instructions,unsigned cycles) noexcept {
    if(counters.instructions>UINT64_MAX-instructions||counters.cycles>UINT64_MAX-cycles)return false;
    counters.instructions+=instructions;
    counters.cycles+=cycles;
    counters.actualReset=false;
    return true;
}
}

// Supplied by the board owner after the real prelude at P51FA3. The eight
// ordered X port writes carry their retirement offsets. The HPCR write is
// the last operation and requests the original immediate peripheral prelude.
// The caller applies the writes to its concrete ESAI/HDI/interrupt registers
// and services that prelude before resuming the role-latch read.
template<class Read>
Status configure(Cursor& cursor,const Read& read,bool intervalAdmitted,
                 std::array<PortWrite,8>& commands) noexcept {
    if(cursor.stage!=Stage::setup||!cursor.counters.prepared||cursor.status>0xffffffu)
        return Status::wrongEntry;
    if(!intervalAdmitted)return Status::unavailable;
    const auto hpcr=read(wave_cache::Space::x,hostPortControl);
    if(!hpcr||!wave_cache::word(*hpcr))return Status::unavailable;
    auto next=cursor;
    if(!detail::advance(next.counters,setupInstructions,setupCycles))return Status::clockOverflow;
    const auto hostPort=unsigned(*hpcr)&0xffffffu;
    next.status=((next.status|0x300u)&~1u)|(hostPort&1u);
    commands={{{0xffffff,0x555000,2,6},{0xfffffe,0x000fab,3,9},
               {0xffffb6,0x040200,4,12},{0xffffb5,0x007d00,5,15},
               {0xffffb8,0x040200,6,18},{0xffffb7,0x007d00,7,21},
               {0xffffb4,0x000040,8,24},{hostPortControl,hostPort|1u,9,26}}};
    next.stage=Stage::role;
    cursor=next;
    return Status::applied;
}

// This role is latched on HDR by the cold board, not received from HORX.
// The original read leaves both HDR and any waiting host MIDI word intact.
// The admitted interval retires the three preceding NOPs and the final
// TST/parallel RAM store, keeping the exact branch flags at P51FBD.
template<class Read,class Writes>
Status select(Cursor& cursor,const Read& read,bool intervalAdmitted,Writes& writes) noexcept {
    if(cursor.stage!=Stage::role||!cursor.counters.prepared||cursor.status>0xffffffu||
       (cursor.status&0x300u)!=0x300u)return Status::wrongEntry;
    if(!intervalAdmitted)return Status::unavailable;
    const auto role=read(wave_cache::Space::x,hostRoleLatch);
    if(!role)return Status::unavailable;
    if(*role!=0&&*role!=0x8000)return Status::unknownRole;
    auto next=cursor;
    if(!detail::advance(next.counters,roleInstructions,roleCycles))return Status::clockOverflow;
    const auto destination=canonical_bus::key(wave_cache::Space::y,retainedRole);
    if(!writes.stage(*destination,*role))return Status::capacity;
    next.registers.a=wave_cache::I(*role)*0x1000000;
    next.status=(next.status&~0x3eu)|0x10u|(*role?0u:4u);
    next.stage=Stage::complete;
    cursor=next;
    return Status::applied;
}

} // namespace virion::ti2::canonical_cold_role

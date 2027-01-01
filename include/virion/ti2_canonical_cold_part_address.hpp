#pragma once

#include "ti2_canonical_cold_x_serial.hpp"

namespace virion::ti2::canonical_cold_part_address {
using canonical_cold_x_serial::Cursor;

inline constexpr unsigned entry=0x1d6,returnInstruction=0x1de;
inline constexpr unsigned singlePart=0xc40,externalPlaceholder=0x7f0040,partStride=0x169;
inline constexpr wave_cache::I unit=wave_cache::I{1}<<24;

// P1D6's cold callers have linear M4 and one of the two actual part
// pointers. The dispatcher owns the surrounding JSR/RTS hardware frame.
inline bool step(Cursor& next,unsigned at,unsigned& cycles)noexcept {
    auto& r=next.cpu.registers;
    auto& sr=next.cpu.status;
    if((r.r[1]!=singlePart&&r.r[1]!=externalPlaceholder)||r.m[4]!=0xffffffu)return false;
    const bool internal=r.r[1]==singlePart;
    switch(at){
    case entry:r.n[4]=partStride;next.pc=0x1d8;cycles=3;return true;
    case 0x1d8:r.r[4]=r.r[1];return true;
    case 0x1d9:r.b=wave_cache::I(r.r[1])*unit;return true;
    case 0x1da:
        if(r.b!=wave_cache::I(r.r[1])*unit)return false;
        sr=(sr&~0x3fu)|(internal?0x19u:0u);next.pc=0x1dc;cycles=2;return true;
    case 0x1dc:
        if(r.r[4]!=r.r[1]||r.n[4]!=partStride)return false;
        r.r[4]+=r.n[4];return true;
    case 0x1dd:
        if((sr&0x0fu)!=(internal?9u:0u)||r.r[4]!=r.r[1]+partStride)return false;
        if(internal)r.r[4]=r.r[1];
        return true;
    default:return false;
    }
}
} // namespace virion::ti2::canonical_cold_part_address

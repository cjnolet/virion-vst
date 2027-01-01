#pragma once

#include "ti2_canonical_cold_x_tail.hpp"

namespace virion::ti2::canonical_cold_y_serial {
using canonical_cold_x_serial::Cursor;
using canonical_cold_x_serial::Effects;
using canonical_cold_x_serial::Status;
namespace role=canonical_cold_role;
namespace esai=canonical_esai_interface;
inline constexpr unsigned entry=0x51fd3,terminal=0x51ff6;

namespace detail {
inline constexpr wave_cache::I unit=0x1000000;
enum class Source {constant,b,bit};
struct Port {
    unsigned pc;
    unsigned next;
    unsigned address;
    unsigned value;
    unsigned cycles;
    Source source=Source::constant;
};
inline constexpr std::array<Port,17> ports{{
    {0x51fd3,0x51fd5,0xffffaf,3,3},
    {0x51fe0,0x51fe1,0xffff98,0,1,Source::b},
    {0x51fe1,0x51fe2,0xffff96,0,1,Source::b},
    {0x51fe2,0x51fe4,0xffff95,0x017900,3},
    {0x51fe4,0x51fe6,0xffff97,0x017900,3},
    {0x51fe6,0x51fe8,0xffff94,0x40,3},
    {0x51fe8,0x51fe9,0xffff97,22,2,Source::bit},
    {0x51fe9,0x51fea,0xffff95,22,2,Source::bit},
    {0x51fea,0x51feb,0xffff95,23,2,Source::bit},
    {0x51feb,0x51fec,0xffff97,20,2,Source::bit},
    {0x51fec,0x51fed,0xffff95,20,2,Source::bit},
    {0x51fed,0x51fef,0xffff9e,0x0cd8,3},
    {0x51fef,0x51ff1,0xffff9f,0x0cd8,3},
    {0x51ff1,0x51ff2,0xffff97,0,2,Source::bit},
    {0x51ff2,0x51ff3,0xffff97,1,2,Source::bit},
    {0x51ff3,0x51ff4,0xffff95,0,2,Source::bit},
    {0x51ff4,0x51ff5,0xffff95,1,2,Source::bit},
}};
}

// P51FD3's common Y setup uses the actual A role and SR carried through
// the role-specific programs. Publish each register operation to the board
// at portAt. A synchronous first TX slot and its IRQ come from the real Y
// port owner. The caller admits the next prelude after each returned step.
// The final ANDI unmasks interrupts and stops before P51FF6 can call P52000.
inline Status step(Cursor& cursor,esai::Interface& y,const esai::DMA& dma,
                   esai::OutputCapacity output,bool clockEnabled,bool preludeAdmitted,
                   Effects& effects) noexcept {
    using namespace detail;
    if(cursor.cpu.stage!=role::Stage::complete||!cursor.cpu.counters.prepared||
       !cursor.stack.valid()||(cursor.cpu.status&0x300u)!=0x300u||cursor.cpu.status>0xffffffu)
        return Status::invalidEntry;
    const auto actualRole=cursor.cpu.registers.a;
    if(actualRole!=0&&actualRole!=canonical_cold_x_tail::slaveAccumulator)return Status::invalidEntry;
    if(!preludeAdmitted)return Status::unavailable;

    const auto found=std::find_if(ports.begin(),ports.end(),[&](const Port& port){return port.pc==cursor.pc;});
    auto next=cursor;
    auto& registers=next.cpu.registers;
    auto& cpuStatus=next.cpu.status;
    if(found!=ports.end()){
        if(!y.snapshot().valid()||y.snapshot().bank!=esai::Bank::y)return Status::unavailable;
        if(!role::detail::advance(next.cpu.counters,1,found->cycles))return Status::clockOverflow;
        unsigned raw=found->value;
        const bool receive=found->address==0xffff97;
        if(found->source==Source::b){
            const auto expected=actualRole?0x800508:0xa00508;
            if(registers.b!=wave_cache::I(expected)*unit)return Status::invalidEntry;
            raw=unsigned(expected);
        }
        if(found->source==Source::bit){
            const auto old=unsigned(receive?y.snapshot().rcr:y.snapshot().tcr)&0xffffffu;
            const auto mask=1u<<found->value;
            raw=old|mask;
            cpuStatus=(cpuStatus&~1u)|(bool(old&mask)?1u:0u);
        }
        const auto word=wave_cache::Word(dsp_lab::sign_extend(raw,24));
        esai::Result change{esai::Status::applied,{}};
        switch(found->address){
        case 0xffff95: change=y.writeTCR(word,clockEnabled,dma,output);break;
        case 0xffff97: change=y.writeRCR(word);break;
        case 0xffff96: change.status=y.writeTCCR(word);break;
        case 0xffff98: change.status=y.writeRCCR(word);break;
        }
        if(change.status!=esai::Status::applied)return Status::portRejected;
        next.pc=found->next;
        effects={role::PortWrite{found->address,raw,1,found->cycles},cursor.cpu.counters,change.effects};
        cursor=next;
        return Status::applied;
    }

    unsigned cycles=1;
    next.pc=cursor.pc+1;
    // These scalar preparations stay in the small positive accumulator
    // range until the final bit-23 set. Preserve sticky S/L and derive CCR
    // from the actual role test and old bit values in this initial profile.
    switch(cursor.pc){
    case 0x51fd5: registers.b=3*unit;next.pc=0x51fd7;cycles=3;break;
    case 0x51fd7:
        if(registers.b!=3*unit)return Status::invalidEntry;
        registers.b=2*unit;cpuStatus=(cpuStatus&~0x3fu)|0x10u;break;
    case 0x51fd8:
        if(registers.b!=2*unit)return Status::invalidEntry;
        registers.b=0x400*unit;cpuStatus=(cpuStatus&~0x3fu)|0x10u;break;
    case 0x51fd9: cpuStatus=(cpuStatus&~0x3eu)|0x10u|(actualRole?0u:4u);break;
    case 0x51fda:
        if(bool(cpuStatus&4u)==bool(actualRole))return Status::invalidEntry;
        next.pc=actualRole?0x51fdc:0x51fdb;cycles=4;break;
    case 0x51fdb:
        if(actualRole||registers.b!=0x400*unit)return Status::invalidEntry;
        registers.b|=wave_cache::I(1)<<45;cpuStatus&=~1u;cycles=2;break;
    case 0x51fdc:
        if(registers.b!=wave_cache::I(actualRole?0x400:0x200400)*unit)return Status::invalidEntry;
        registers.b+=0x108*unit;cpuStatus=(cpuStatus&~0x3fu)|0x10u;next.pc=0x51fde;cycles=2;break;
    case 0x51fde:
        if(registers.b!=wave_cache::I(actualRole?0x508:0x200508)*unit)return Status::invalidEntry;
        registers.b|=wave_cache::I(1)<<47;cpuStatus&=~1u;cycles=2;break;
    case 0x51fdf: break;
    case 0x51ff5: cpuStatus&=~0x300u;cycles=3;break;
    default: return Status::invalidEntry;
    }
    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    effects={};
    cursor=next;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_y_serial

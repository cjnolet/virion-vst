#pragma once

#include "ti2_canonical_cold_y_serial.hpp"
#include "ti2_canonical_esai_irq_dispatch.hpp"

namespace virion::ti2::canonical_cold_serial_call {
namespace cpu=canonical_cold_x_serial;
namespace role=canonical_cold_role;
namespace serial=canonical_serial_sync;
namespace irq=canonical_esai_irq_dispatch;
namespace esai=canonical_esai_interface;
namespace dax=canonical_dax;
namespace mem=canonical_memory;

inline constexpr unsigned entry=canonical_cold_y_serial::terminal;
inline constexpr unsigned syncEntry=0x52000,syncReturn=0x51ff7,terminal=0x4f0f9;
using cpu::Cursor;
using cpu::Status;

inline bool entered(const Cursor& cursor) noexcept {
    return cursor.cpu.stage==role::Stage::complete&&cursor.cpu.counters.prepared&&
           cursor.stack.valid()&&cursor.cpu.status<=0xffffffu&&!(cursor.cpu.status&0x300u);
}

// The board owner has accepted the actual first unmasked prelude. In
// particular a pending Y IRQ cannot be ignored to force the serial call.
inline Status enter(Cursor& cursor,bool ordinaryAdmitted) noexcept {
    if(!entered(cursor)||cursor.pc!=entry||cursor.callSavedStatus||cursor.stack.size>=63)
        return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;
    auto next=cursor;
    if(!role::detail::advance(next.cpu.counters,1,4))return Status::clockOverflow;
    canonical_cold_x_tail::detail::push(next.stack,syncReturn);
    next.callSavedStatus=next.cpu.status;
    next.pc=syncEntry;
    cursor=next;
    return Status::applied;
}

// P51FF7..P51FFC resets the prior caller stack, installs the native setup
// continuation in live RAM, then enters P4F0F9 with the real JSR frame.
inline Status continueToSetup(Cursor& cursor,mem::Owner& ram,bool ordinaryAdmitted) noexcept {
    if(!entered(cursor))return Status::invalidEntry;
    if(!ordinaryAdmitted)return Status::unavailable;
    auto next=cursor;
    unsigned cycles=0;
    switch(cursor.pc){
    case syncReturn:
        if(cursor.callSavedStatus)return Status::invalidEntry;
        next.stack.size=0;next.pc=0x51ff8;cycles=1;break;
    case 0x51ff8:
        next.cpu.registers.x0=0x52034;next.pc=0x51ffa;cycles=3;break;
    case 0x51ffa:
        if(cursor.cpu.registers.x0!=0x52034)return Status::invalidEntry;
        next.pc=0x51ffc;cycles=3;break;
    case 0x51ffc:
        if(cursor.callSavedStatus||cursor.stack.size)return Status::invalidEntry;
        canonical_cold_x_tail::detail::push(next.stack,0x51ffe);
        next.callSavedStatus=next.cpu.status;next.pc=terminal;cycles=4;break;
    default: return Status::invalidEntry;
    }
    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(cursor.pc==0x51ffa&&ram.write(mem::Area::x,0x52033,cursor.cpu.registers.x0)!=mem::Status::applied)
        return Status::portRejected;
    cursor=next;
    return Status::applied;
}

enum class SyncStatus {ready,waiting,returned,invalidEntry,unavailable,body,port,overflow};

// The CPU wait owns only the genuine P52000 routine. The outer board
// supplies ordinary admission or an actual native IRQ return, along with
// live port state. Writes to both devices take effect before the next
// peripheral prelude, including the enable bit before the first TFS read.
template<class Writes,std::size_t Capacity=64>
class Sync {
    serial::Session<Writes,Capacity> session_{};
    canonical_esai_clock::Counters entry_{};
    bool irqReadbackReady_=false;

    std::optional<canonical_esai_clock::Counters> counters() const noexcept {
        const auto retired=session_.retiredInstructions(),cycles=session_.retiredCycles();
        if(!entry_.prepared||retired>UINT64_MAX-entry_.instructions||cycles>UINT64_MAX-entry_.cycles)
            return {};
        return canonical_esai_clock::Counters{entry_.instructions+retired,entry_.cycles+cycles,true,false};
    }

public:
    SyncStatus begin(const Cursor& cursor,const Writes& writes,serial::Mode actual) noexcept {
        if(!entered(cursor)||cursor.pc!=syncEntry||!cursor.stack.size||cursor.stack.top[0]!=syncReturn||
           !cursor.callSavedStatus||*cursor.callSavedStatus!=cursor.cpu.status||
           actual.processing!=serial::Processing::ordinary||actual.arithmetic!=(cursor.cpu.status&0x326c00u)||
           actual.mask!=((cursor.cpu.status>>8)&3u))return SyncStatus::invalidEntry;
        if(session_.begin(syncEntry,cursor.cpu.registers,writes,actual)!=serial::Status::ready)
            return SyncStatus::body;
        entry_=cursor.cpu.counters;
        irqReadbackReady_=false;
        return SyncStatus::ready;
    }

    const auto& session() const noexcept {return session_;}

    // The variant with a concrete caller preserves its actual SR/PC. The
    // serial body exposes only its fixed recovered phases to IRQ dispatch.
    SyncStatus acceptInterrupt(Cursor& cursor,const irq::Result& result,
                               const Writes& returnedWrites,
                               const canonical_registers::State& returnedRegisters,
                               const esai::Interface& x,bool completeThroughReturn) noexcept {
        const auto actual=counters();
        const auto pc=session_.currentColdSyncPC();
        const auto& handler=result.handler;
        if(!entered(cursor)||!actual||!pc||*pc!=cursor.pc||cursor.cpu.counters.instructions!=actual->instructions||
           cursor.cpu.counters.cycles!=actual->cycles||result.status!=irq::Status::applied||
           handler.returnedPC!=cursor.pc||handler.returnedStatus!=cursor.cpu.status||
           !x.snapshot().valid()||x.snapshot().bank!=esai::Bank::x)return SyncStatus::invalidEntry;
        auto next=*this;
        const canonical_bus::Seed status{wave_cache::Space::x,0xffffb3,x.snapshot().status};
        const serial::OpaqueReturn completion{handler.instructions,handler.cycles,result.context.mode,
            true,true,true,cursor.stack.size<15,completeThroughReturn,handler.fast};
        if(next.session_.adoptOpaqueInterrupt(returnedRegisters,returnedWrites,completion,&status,1)!=serial::Status::ready)
            return SyncStatus::body;
        const auto after=next.counters();
        if(!after||after->instructions!=result.counters.instructions||after->cycles!=result.counters.cycles)
            return SyncStatus::overflow;
        next.irqReadbackReady_=true;
        *this=next;
        cursor.cpu.counters=*after;
        cursor.cpu.registers=returnedRegisters;
        return SyncStatus::waiting;
    }

    template<class Read>
    SyncStatus step(Cursor& cursor,esai::Interface& x,dax::Transmitter& digital,
                    const esai::DMA& dma,esai::OutputCapacity capacity,bool clockEnabled,
                    bool ordinaryAdmitted,const Read& read) noexcept {
        const auto actual=counters();
        const auto pc=session_.currentColdSyncPC();
        if(!entered(cursor)||!actual||!pc||*pc!=cursor.pc||cursor.cpu.counters.instructions!=actual->instructions||
           cursor.cpu.counters.cycles!=actual->cycles||!x.snapshot().valid()||x.snapshot().bank!=esai::Bank::x||
           !cursor.stack.size||cursor.stack.top[0]!=syncReturn)return SyncStatus::invalidEntry;
        if(!ordinaryAdmitted)return SyncStatus::unavailable;
        auto next=*this;
        auto nextX=x;
        auto nextDigital=digital;
        const auto ordinal=next.session_.retiredInstructions();
        const auto oldWrites=next.session_.provisionalWrites().size();
        using Event=serial::Event;
        if(!irqReadbackReady_){
            const Event status{serial::EventKind::publication,wave_cache::Space::x,0xffffb3,x.snapshot().status,{}};
            if(!next.session_.schedule(ordinal,status)||!next.session_.certifyThrough(ordinal))
                return SyncStatus::body;
        }
        auto registers=next.session_.provisionalRegisters();
        auto stores=next.session_.provisionalWrites();
        const auto physicalRead=[&](wave_cache::Space area,unsigned address)->std::optional<wave_cache::Word>{
            if(area==wave_cache::Space::x&&address==0xffffb5)return x.snapshot().tcr;
            return read(area,address);
        };
        const auto retired=next.session_.resume(registers,stores,physicalRead,1);
        if(retired!=serial::Status::applied&&retired!=serial::Status::yielded)return SyncStatus::body;
        const auto after=next.counters();
        const auto pcAfter=next.session_.currentColdSyncPC();
        if(!after||!pcAfter)return SyncStatus::overflow;
        const auto& journal=next.session_.provisionalWrites();
        for(std::size_t index=oldWrites;index<journal.size();++index){
            const auto* write=journal.at(index);
            if(!write)return SyncStatus::body;
            if(write->address==0xffffb5){
                const auto accepted=nextX.writeTCR(write->value,clockEnabled,dma,capacity);
                if(accepted.status!=esai::Status::applied||accepted.effects.clockRestart||
                   accepted.effects.requestCount||accepted.effects.transmitFramePublished)return SyncStatus::port;
            }else if(write->address==0xffffd7){
                if(nextDigital.write(write->address,write->value,actual->instructions)!=dax::Status::applied)
                    return SyncStatus::port;
            }else return SyncStatus::body;
        }
        auto nextCursor=cursor;
        nextCursor.cpu.registers=next.session_.provisionalRegisters();
        nextCursor.cpu.counters=*after;
        nextCursor.pc=*pcAfter;
        if(retired==serial::Status::applied){
            canonical_cold_x_tail::detail::pop(nextCursor.stack);
            nextCursor.callSavedStatus.reset();
        }
        next.irqReadbackReady_=false;
        *this=next;
        x=nextX;
        digital=nextDigital;
        cursor=nextCursor;
        return retired==serial::Status::applied?SyncStatus::returned:SyncStatus::waiting;
    }

    bool finishFastOrdinary(const canonical_irq_arbitration::Context& completed) noexcept {
        const auto actual=counters();
        return actual&&completed.prepared&&completed.requestsCompleteThroughPrelude&&
               completed.instructions==actual->instructions&&
               session_.acknowledgeFastOrdinary(session_.retiredInstructions(),completed.mode);
    }
};
} // namespace virion::ti2::canonical_cold_serial_call

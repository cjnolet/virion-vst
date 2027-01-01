#pragma once

#include "ti2_canonical_cold_x_serial.hpp"
#include "ti2_canonical_dax.hpp"

namespace virion::ti2::canonical_cold_x_tail {
namespace serial=canonical_cold_x_serial;
namespace role=canonical_cold_role;
namespace memory=canonical_memory;
namespace dax=canonical_dax;

inline constexpr unsigned masterEntry=0x51f4c,slaveEntry=0x51f54,terminal=0x51fd3;
inline constexpr unsigned selectorSource=0x51f7a,selectorDestination=0x51f68,selectorCount=18;
inline constexpr wave_cache::I slaveAccumulator=wave_cache::I(0x0d0d3f)*0x1000000;
using serial::Cursor;
using serial::Status;

struct SavedLoop {unsigned status,count;};
struct Loop {
    unsigned address=0;
    unsigned count=0;
    std::optional<SavedLoop> saved;
};

struct Effects {
    std::optional<role::PortWrite> portWrite;
    std::optional<memory::Seed> memoryWrite;
    std::optional<canonical_esai_clock::Counters> writeAt;
};

namespace detail {
inline constexpr unsigned selectorVector=0x7e, selectorBase=0x55251;
inline constexpr wave_cache::I slaveRole=wave_cache::I(0x8000)*0x1000000;
inline constexpr unsigned loopFlags=0x018000, countedLoop=0x008000;
inline constexpr std::array<std::array<unsigned,2>,6> masterPorts{{
    {{0xffffbe,0x03d8}},{{0xffffbf,0x03d8}},{{0xffffd0,8}},
    {{0xffffd6,3}},{{0xffffd7,3}},{{0xffffd1,0}}
}};

inline void push(serial::Stack& stack,unsigned word) noexcept {
    const auto count=stack.size++;
    std::move_backward(stack.top.begin(),stack.top.begin()+count,stack.top.begin()+count+1);
    stack.top[0]=word;
}
inline void pop(serial::Stack& stack) noexcept {
    std::move(stack.top.begin()+1,stack.top.begin()+stack.size,stack.top.begin());
    --stack.size;
}
}

// Retire one instruction of the role-specific continuation. The slave writes
// the new selector destination and vector, then copies the live source words.
// A real clock/IRQ/peripheral prelude must precede each instruction. At the
// terminal both roles can enter the common Y setup with actual registers.
// GPIO and DAX publication use the same owners as the subsequent audio service.
inline Status step(Cursor& cursor,Loop& loop,canonical_bus::Peripherals& gpio,
                   dax::Transmitter& digital,memory::Owner& ram,bool preludeAdmitted,
                   Effects& effects) noexcept {
    using namespace detail;
    if(cursor.cpu.stage!=role::Stage::complete||!cursor.cpu.counters.prepared||
       !cursor.stack.valid()||(cursor.cpu.status&0x300u)!=0x300u||
       cursor.cpu.status>0xffffffu||loop.address>0xffffffu||loop.count>0xffffffu)
        return Status::invalidEntry;
    if(!preludeAdmitted)return Status::unavailable;
    auto next=cursor;
    auto nextLoop=loop;
    auto& state=next.cpu.registers;
    auto& status=next.cpu.status;
    Effects update;
    const auto at=cursor.pc;
    unsigned cycles=1;
    next.pc=at+1;
    switch(at){
    case masterEntry:
    case 0x51f67:
        if(loop.saved||!cursor.callSavedStatus||!cursor.stack.size||
           cursor.stack.top[0]!=(at==masterEntry?0x51fc0u:0x51fcfu)||
           state.a!=(at==masterEntry?0:slaveAccumulator))
            return Status::invalidEntry;
        next.pc=cursor.stack.top[0];
        pop(next.stack);
        next.callSavedStatus.reset();
        cycles=3;
        break;
    case slaveEntry:
        if(!cursor.callSavedStatus||!cursor.stack.size||cursor.stack.top[0]!=0x51fcfu||
           state.a!=slaveRole)
            return Status::invalidEntry;
        state.x0=0x51f06;next.pc=0x51f56;cycles=3;break;
    case 0x51f56:
        update.memoryWrite=memory::Seed{memory::Area::y,selectorBase,state.x0};
        next.pc=0x51f58;cycles=3;break;
    case 0x51f58: state.a=wave_cache::I(0xd3f)*0x1000000;next.pc=0x51f5a;cycles=3;break;
    case 0x51f5a:
        if(state.a!=wave_cache::I(0xd3f)*0x1000000)return Status::invalidEntry;
        state.a=slaveAccumulator;status=(status&~0x3fu)|0x10u;next.pc=0x51f5c;cycles=2;break;
    case 0x51f5c: break;
    case 0x51f5d:
        if(state.a!=slaveAccumulator)return Status::invalidEntry;
        update.memoryWrite=memory::Seed{memory::Area::p,selectorVector,0x0d0d3f};
        next.pc=0x51f5f;cycles=7;break;
    case 0x51f5f: state.r[0]=selectorSource;next.pc=0x51f61;cycles=3;break;
    case 0x51f61: state.r[1]=selectorDestination;next.pc=0x51f63;cycles=3;break;
    case 0x51f63:
        if(loop.saved||next.stack.size>61||state.m[0]!=0xffffffu||state.m[1]!=0xffffffu)
            return Status::invalidEntry;
        push(next.stack,loop.address);push(next.stack,0x51f65);
        nextLoop={0x51f66,selectorCount,SavedLoop{status,loop.count}};
        status=(status&~loopFlags)|countedLoop;
        next.pc=0x51f65;cycles=5;break;
    case 0x51f65: {
        if(!loop.saved||!(status&countedLoop)||loop.count==0||loop.count>selectorCount||
           state.m[0]!=0xffffffu||state.r[0]!=selectorSource+selectorCount-loop.count)
            return Status::invalidEntry;
        const auto word=ram.read(memory::Area::x,state.r[0]);
        if(!word)return Status::unavailable;
        state.x0=*word;
        ++state.r[0];
        break;
    }
    case 0x51f66:
        if(!loop.saved||!(status&countedLoop)||loop.count==0||loop.count>selectorCount||
           next.stack.size<3||cursor.stack.top[0]!=0x51f65u||
           state.m[1]!=0xffffffu||state.r[1]!=selectorDestination+selectorCount-loop.count)
            return Status::invalidEntry;
        update.memoryWrite=memory::Seed{memory::Area::x,state.r[1],state.x0};
        ++state.r[1];
        if(loop.count>1){--nextLoop.count;next.pc=0x51f65;}
        else{
            status=(status&~loopFlags)|(loop.saved->status&loopFlags);
            pop(next.stack);
            nextLoop={next.stack.top[0],loop.saved->count,{}};
            pop(next.stack);
        }
        break;
    case 0x51fcc:
        if(cursor.callSavedStatus||state.a!=0)return Status::invalidEntry;
        next.pc=terminal;cycles=4;break;
    default: {
        const bool masterPort=at>=0x51fc0&&at<=0x51fca&&!(at&1u);
        const bool slavePort=at==0x51fcf||at==0x51fd1;
        if(cursor.callSavedStatus||
           !((masterPort&&state.a==0)||(slavePort&&state.a==slaveAccumulator)))
            return Status::invalidEntry;
        const auto& port=masterPorts[slavePort?(at-0x51fcf)/2:(at-0x51fc0)/2];
        next.pc=at+2;cycles=3;
        update.portWrite=role::PortWrite{port[0],port[1],1,cycles};
        break;
    }
    }
    if(!role::detail::advance(next.cpu.counters,1,cycles))return Status::clockOverflow;
    if(update.memoryWrite){
        const auto& write=*update.memoryWrite;
        if(ram.write(write.area,write.address,write.value)!=memory::Status::applied)
            return Status::portRejected;
        update.writeAt=cursor.cpu.counters;
    }
    if(update.portWrite){
        const auto& write=*update.portWrite;
        if(write.address>=0xffffd0){
            if(digital.write(write.address,write.value,cursor.cpu.counters.instructions)!=dax::Status::applied)
                return Status::portRejected;
        }else if(gpio.writeKey(*canonical_bus::key(canonical_bus::Space::x,write.address),write.value)!=canonical_bus::Status::applied)
            return Status::portRejected;
        update.writeAt=cursor.cpu.counters;
    }
    effects=update;
    loop=nextLoop;
    cursor=next;
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_x_tail

#pragma once
#include "ti2_note_owner.hpp"

namespace virion::ti2::midi_output {
using Word=note_owner::Word;using I=note_owner::I;using Space=note_owner::Space;using Journal=note_owner::Journal;using Context=note_owner::Context;
struct Result {unsigned r0=0;Word a1=0,b1=0,y1=0,y0=0;Context context{};};
// P52430..52448, including all four actual P523B9 ring/peripheral writes.
// The status is the executing signed24 B1 with zero fractional entry part.
// Hardware control remains pending explicit Context state, never actual I/O.
template<class Read>note_owner::Status send(Word status,Word pitch,Word velocity,Context context,
        const Read& read,Journal& writes,Result& result)noexcept {
 if(!wave_cache::word(status)||!wave_cache::word(pitch)||!wave_cache::word(velocity)||
    (context.m1&&!wave_cache::word(*context.m1))||(context.transmitControl&&!wave_cache::word(*context.transmitControl)))return note_owner::Status::invalidInput;
 auto pending=writes;note_owner::Reject reject;note_owner::Request request{arpeggiator::Endpoint::sendOn,0,0,0,pitch,velocity,0,context};
 note_owner::Machine<Read,note_owner::Reject> machine(read,reject,pending,request,context);
 const auto type=(unsigned(status)>>4)&0xf0000u;
 const auto prefix=note_owner::transfer((16*I(machine.x(0x480c9))+type)*0x1000000);
 if(machine.status!=note_owner::Status::applied)return machine.status;
 machine.sy(0x34,velocity);
 const auto ring=[&](Word value){if(machine.status!=note_owner::Status::applied)return false;machine.ringWord(value);return machine.status==note_owner::Status::applied;};
 const auto data=pitch<0?velocity:pitch;
 if(!ring(prefix)||!ring(status)||!ring(data)||!ring(velocity))return machine.status;
 if(machine.status!=note_owner::Status::applied)return machine.status;
 Result out;out.r0=note_owner::bits(machine.x(0x29));out.a1=data;out.b1=status;out.y1=pitch;out.y0=velocity;out.context=machine.context();
 if(machine.status!=note_owner::Status::applied)return machine.status;writes=pending;result=out;return note_owner::Status::applied;
}
} // namespace virion::ti2::midi_output

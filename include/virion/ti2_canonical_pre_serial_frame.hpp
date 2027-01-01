#pragma once

#include "ti2_canonical_global_frame.hpp"
#include "ti2_canonical_source_clock_frame.hpp"
#include "ti2_canonical_source_midi_frame.hpp"

namespace virion::ti2::canonical_pre_serial_frame {
using Registers=canonical_registers::State;
using ReturnStack=canonical_registers::ReturnStack;
using Space=wave_cache::Space;
using Journal=program_context::Journal;

enum class Status {readyForSerial,invalidContext,sourceClockRejected,globalFrameRejected};
struct Result {
    Status status=Status::invalidContext;
    unsigned endpoint=0;
    unsigned dependencyStatus=0;
    unsigned continuation=0;
    ReturnStack serialCallerStack{};
    canonical_global_frame::Result globals{};
    explicit operator bool()const noexcept{return status==Status::readyForSerial;}
};

// P53840 through the instruction before JSR P5206D at P5633F. The P5384B
// JSR leaves P5384D on the actual hardware stack, above the frame caller's
// supplied entries. The serial call is still pending. All source-clock
// stores feed the existing global owners through a single provisional journal.
template<class Read,class Program,class Calls,class Writes=Journal,
         class Input=canonical_frame_utilities::Reject,
         class Events=canonical_frame_service::RejectCalls>
Result prepare(Registers& registers,const Read& read,const Program& program,
               Writes& writes,Calls& calls,const ReturnStack& frameEntryStack,
               unsigned loopAddress,const canonical_global_frame::Budgets& budgets={},
               const Input& input={},const Events& events={})noexcept {
    if(!frameEntryStack.valid()||frameEntryStack.size>=62||loopAddress>0xffffffu)return {};

    auto next=registers;
    auto pending=writes;
    const auto clock=canonical_source_clock_frame::prepare(next,read,pending,input,events);
    if(!clock)return {Status::sourceClockRejected,clock.endpoint,clock.dependencyStatus};

    ReturnStack reached;
    reached.size=frameEntryStack.size+1;
    reached.top[0]=0x5384d;
    for(unsigned i=0;i<frameEntryStack.size;++i)reached.top[i+1]=frameEntryStack.top[i];
    const auto globals=canonical_global_frame::prepare(next,read,program,pending,calls,reached,loopAddress,budgets);
    if(!globals)return {Status::globalFrameRejected,globals.endpoint,globals.dependencyStatus,0,{},globals};

    registers=next;
    writes=pending;
    return {Status::readyForSerial,0,0,globals.continuation,reached,globals};
}

// Native MIDI-aware P53840..P5633F transaction. The supplied queue State
// carries the actual peripheral C2 value; its registers also feed the global
// frame. Both policy values and the queue observations commit only after the
// complete global preparation succeeds. Quiet input and known native services
// retain the source-prefix owner's qualified boundary.
template<class Read,class Program,class Calls,class MidiCalls>
Result prepare(canonical_note_queue::State& state,const Read& read,const Program& program,
               Journal& writes,Calls& calls,MidiCalls& midiCalls,
               canonical_note_queue::Result& queueResult,const ReturnStack& frameEntryStack,
               unsigned loopAddress,const canonical_global_frame::Budgets& budgets={},
               const canonical_source_midi_frame::Budgets& sourceBudgets={})noexcept {
    if(!frameEntryStack.valid()||frameEntryStack.size>=62||loopAddress>0xffffffu)return {};
    auto next=state;
    auto pending=writes;
    auto dependencies=calls;
    auto midi=midiCalls;
    canonical_note_queue::Result queue;
    const auto actualRead=[&](Space space,unsigned at)->std::optional<wave_cache::Word>{
        if(space==Space::x&&at==0xffffc2)return next.transmitControl;
        return read(space,at);
    };
    const auto clock=canonical_source_midi_frame::prepare(next,actualRead,program,pending,midi,queue,
                                                         frameEntryStack,loopAddress,sourceBudgets);
    if(!clock)return {Status::sourceClockRejected,clock.endpoint,clock.dependencyStatus};
    ReturnStack reached;
    reached.size=frameEntryStack.size+1;
    reached.top[0]=0x5384d;
    for(unsigned i=0;i<frameEntryStack.size;++i)reached.top[i+1]=frameEntryStack.top[i];
    const auto globals=canonical_global_frame::prepare(next.registers,actualRead,program,pending,
                                                      dependencies,reached,loopAddress,budgets);
    if(!globals)return {Status::globalFrameRejected,globals.endpoint,globals.dependencyStatus,0,{},globals};
    if(const auto control=pending.latest(0xffffc2))next.transmitControl=*control;
    state=next;writes=pending;calls=std::move(dependencies);midiCalls=std::move(midi);queueResult=queue;
    return {Status::readyForSerial,0,0,globals.continuation,reached,globals};
}
}

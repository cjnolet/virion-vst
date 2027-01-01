#pragma once
#include <virion/ti2_canonical_source_clock_frame.hpp>
#include <virion/ti2_canonical_note_queue.hpp>

namespace virion::ti2::canonical_source_midi_frame {
using State=canonical_note_queue::State;
using Registers=canonical_registers::State;
using ReturnStack=canonical_registers::ReturnStack;
using Journal=program_context::Journal;
using Space=wave_cache::Space;
enum class Status {readyForGlobals,invalidContext,inputRejected,serviceRejected,queueRejected};
struct Result {
    Status status=Status::invalidContext;
    unsigned endpoint=0,dependencyStatus=0,continuation=0;
    explicit operator bool()const noexcept{return status==Status::readyForGlobals;}
};
struct Budgets {unsigned queueVisits=4096,descriptors=4096,noteVisits=4096;};

// Actual P53840..P5384B composition. The retained P53C6F queue and embedded
// MIDI use their native owners, with the actual P53846 caller above the supplied
// frame stack. P-code and C2 remain explicit independent dependencies. This
// boundary does not retire peripheral instructions or activate Engine::render.
template<class Read,class Program,class Calls,
         class Events=canonical_frame_service::RejectCalls>
Result prepare(State& state,const Read& read,const Program& program,Journal& writes,
               Calls& calls,canonical_note_queue::Result& queueResult,
               const ReturnStack& frameStack,unsigned loopAddress,
               const Budgets& budgets={},const Events& events={})noexcept {
    if(!frameStack.valid()||frameStack.size>=63||loopAddress>0xffffffu||
       (state.transmitControl&&!wave_cache::word(*state.transmitControl)))return {};
    auto next=state;
    auto pending=writes;
    auto policies=calls;
    canonical_note_queue::Result queue;
    const auto actualRead=[&](Space space,unsigned at)->std::optional<wave_cache::Word>{
        if(space==Space::x&&at==0xffffc2)return next.transmitControl;
        return read(space,at);
    };
    canonical_frame_utilities::Reject input;
    const auto prepared=canonical_frame_utilities::process(0x5f236,next.registers,actualRead,pending,input);
    if(!prepared)return {Status::inputRejected,prepared.endpoint?prepared.endpoint:0x5f236,
                         unsigned(prepared.status)};
    ReturnStack reached;
    reached.size=frameStack.size+1;
    for(unsigned i=0;i<frameStack.size;++i)reached.top[i+1]=frameStack.top[i];
    canonical_clock::detail::IO<decltype(actualRead),Journal> io{actualRead,pending};
    const auto service=[&](unsigned entry,unsigned returned)->Result{
        reached.top[0]=returned;
        if(!canonical_frame_service::detail::execute(entry,next.registers,io,events,&reached,loopAddress)||
           io.status!=canonical_clock::Status::applied)
            return {Status::serviceRejected,entry,unsigned(io.status==canonical_clock::Status::applied?
                    canonical_clock::Status::unsupportedCall:io.status)};
        return {Status::readyForGlobals};
    };
    const auto clock=service(0x53105,0x53844);
    if(!clock)return clock;
    if(const auto control=pending.latest(0xffffc2))next.transmitControl=*control;
    reached.top[0]=0x53846;
    const auto queued=canonical_note_queue::process(canonical_note_queue::Entry::parent53C6F,
        next,actualRead,program,pending,policies,queue,budgets.queueVisits,&reached,loopAddress,
        budgets.descriptors,budgets.noteVisits);
    if(queued!=canonical_note_queue::Status::applied)
        return {Status::queueRejected,0x53c6f,unsigned(queued)};
    for(const auto pair:{std::pair<unsigned,unsigned>{0x5586e,0x53848},
                         {0x529fd,0x5384a},{0xd8f,0x5384b}}){
        const auto result=service(pair.first,pair.second);
        if(!result)return result;
    }
    if(const auto control=pending.latest(0xffffc2))next.transmitControl=*control;
    state=next;writes=pending;calls=std::move(policies);queueResult=queue;
    return {Status::readyForGlobals,0,0,0x5384b};
}
}

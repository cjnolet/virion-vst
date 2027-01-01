#pragma once
#include <virion/ti2_canonical_global_programs.hpp>
#include <virion/ti2_canonical_arpeggiator.hpp>
#include <virion/ti2_canonical_pending_release.hpp>
#include <virion/ti2_canonical_midi_dump.hpp>
#include <virion/ti2_canonical_global_input.hpp>
#include <virion/ti2_canonical_control_service.hpp>
#include <virion/ti2_canonical_global_reset.hpp>
#include <virion/ti2_canonical_global_input_mixer.hpp>
#include <virion/ti2_canonical_selected_lfo_timing.hpp>

namespace virion::ti2::canonical_global_frame {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Journal=program_context::Journal;using Space=wave_cache::Space;using I=wave_cache::I;
enum class Status {readyForSerial,invalidInput,dependencyRejected};
struct Result {
 Status status=Status::invalidInput;
 unsigned endpoint=0,dependencyStatus=0,continuation=0;
 canonical_arpeggiator::Result arpeggiator{};
 canonical_pending_release::Result pendingRelease{};
 canonical_control_service::Result controls{};
 canonical_global_reset::Result reset{};
 explicit operator bool()const noexcept{return status==Status::readyForSerial;}
};
// Value policies own only provisional downstream state. Their callbacks must
// not publish RAM, deliver MIDI, allocate, or mutate captured external state.
template<class Graphs,class Notes,class Reset>struct Dependencies {Graphs graphs;Notes notes;Reset reset;};
struct Budgets {unsigned arpeggiatorVisits=4096,pendingReleases=55,dumpVisits=1024,resetMessages=96;};

// P5630A through the instruction BEFORE JSR5206D at P5633F. This is a
// transactional preparation boundary, not a completed audio frame or RTS.
// The caller retains actual entry SSH/LA and later owns serial/IRQ scheduling.
// The ordinary ordered Journal is intentionally not enlarged/coalesced: full
// capacity rejects the entire preparation, including every dependency policy.
template<class Read,class Program,class Calls,class Writes=Journal>
Result prepare(Registers&registers,const Read&read,const Program&program,Writes&writes,Calls&calls,
 const ReturnStack&entryStack,unsigned loopAddress,const Budgets&budgets={})noexcept {
 if(!entryStack.valid()||entryStack.size>=63||loopAddress>0xffffffu)return {};
 auto next=registers;auto pending=writes;auto dependencies=calls;
 Result result;result.status=Status::readyForSerial;
 const auto accept=[&](unsigned entry,auto status){
  using S=decltype(status);if(status==S::applied)return true;
  result.status=Status::dependencyRejected;result.endpoint=entry;result.dependencyStatus=unsigned(status);return false;
 };
 if(!accept(0x5630a,canonical_clock::process(0x101,next,read,pending)))return result;
 canonical_clock::detail::IO<Read,Writes> io{read,pending};
 constexpr I q=0x1000000;
 const auto getY=[&](unsigned at){return io.get(Space::y,at);};
 const auto putY=[&](unsigned at,wave_cache::Word value){io.put(Space::y,at,value);};
 next.x0=io.get(Space::x,0x55248);next.y0=0x200;
 next.a=canonical_clock::detail::shift(2*I(next.y0)*next.x0,1);
 next.a=canonical_clock::detail::wrap(next.a-I(next.y0)*q);
 putY(0x48294,wave_cache::transfer(next.a));putY(0x48295,wave_cache::transfer(next.a));
 next.x0=-8388608;putY(0x48294,next.x0);next.x0=0;putY(0x46d93,next.x0);
 next.a=0;next.x0=getY(0x46dca);putY(0x46dcb,next.x0);putY(0x46dca,0);
 next.a=0;next.x0=getY(0x46d77);putY(0x46d78,next.x0);putY(0x46d77,0);
 next.x0=4;putY(0x4856b,next.x0);
 if(!accept(0x5630a,io.status))return result;
 ReturnStack reached;reached.size=entryStack.size+1;
 for(unsigned i=0;i<entryStack.size;++i)reached.top[i+1]=entryStack.top[i];
 reached.top[0]=0x5632e;
 const auto selected=canonical_global_programs::process(canonical_global_programs::Entry::selected560D8,next,read,pending,dependencies.graphs,&reached,loopAddress);
 if(!accept(selected.endpoint?selected.endpoint:0x560d8,selected.status))return result;
 reached.top[0]=0x56330;
 if(!accept(0x560a6,canonical_arpeggiator::process(canonical_arpeggiator::Entry::programs560A6,next,read,pending,dependencies.notes,result.arpeggiator,budgets.arpeggiatorVisits,&reached,loopAddress)))return result;
 if(!accept(0x53632,canonical_pending_release::process(canonical_pending_release::Entry::service53632,next,read,pending,result.pendingRelease,budgets.pendingReleases)))return result;
 next.a=I(io.get(Space::x,0x482e3))*q;
 if(!accept(0x523cd,io.status))return result;
 if(next.a){const auto dump=canonical_midi_dump::process(0x524d1,next,read,pending,budgets.dumpVisits);if(!accept(dump.endpoint?dump.endpoint:0x524d1,dump.status))return result;}
 if(!accept(0x530b6,canonical_global_input::process(canonical_global_input::Entry::scratch530B6,next,read,pending)))return result;
 reached.top[0]=0x56338;
 if(!accept(0x51a80,canonical_control_service::process(canonical_control_service::Entry::global51A80,next,read,pending,result.controls,&reached,loopAddress)))return result;
 if(!accept(0x52f9d,canonical_global_reset::process(canonical_global_reset::Entry::service52F9D,next,read,pending,dependencies.reset,result.reset,budgets.resetMessages)))return result;
 reached.top[0]=0x5633b;
 canonical_voice_initialization::Reject seedCalls;
 const auto seed=canonical_voice_initialization::process(0x922,next,read,pending,seedCalls,&reached,loopAddress);
 if(!accept(seed.endpoint?seed.endpoint:0x922,seed.status))return result;
 const auto mixer=canonical_global_input_mixer::process(canonical_global_input_mixer::Entry::service50565,next,read,pending,dependencies.graphs);
 if(!accept(mixer.endpoint?mixer.endpoint:0x50565,mixer.status))return result;
 if(!accept(0xd84,canonical_global_input::process(canonical_global_input::Entry::serviceD84,next,read,pending)))return result;
 if(!accept(0x25d,canonical_selected_lfo_timing::process(canonical_selected_lfo_timing::Entry::indirect25D,next,read,program,pending)))return result;
 registers=next;writes=pending;calls=std::move(dependencies);result.continuation=0x5633f;return result;
}
}

#pragma once
#include "ti2_canonical_esai_interrupt.hpp"
#include "ti2_canonical_irq_arbitration.hpp"
#include "ti2_canonical_esai_clock.hpp"
namespace virion::ti2::canonical_esai_irq_dispatch {
namespace irq=canonical_irq_arbitration;namespace body=canonical_esai_interrupt;namespace port=canonical_esai_interface;namespace clock=canonical_esai_clock;
enum class Status {applied,notAdmitted,invalidInput,arbitration,handler,overflow};
struct Caller {
 unsigned pc=0,status=0;bool prepared=false,knownFixedBodies=false,clockEnabled=false,requestsCompleteThroughReturn=false;
};
struct Result {Status status=Status::invalidInput;irq::Decision decision{};body::Result handler{};clock::Counters counters{};irq::Context context{};};
// Concrete source admission -> real native vector/body -> authentic RTI or
// fast-pair return. The caller certifies external request completeness through
// that return, separately from exact native instruction/cycle accounting.
// Fast completion retains the interrupted ordinary instruction obligation;
// this dispatcher neither substitutes it nor consumes prevention early.
template<std::size_t Capacity,class Read,class ReadP,class Writes>Result dispatch(body::Registers&registers,std::array<port::Interface,2>&ports,
 canonical_dax::Transmitter&dax,irq::Arbiter<Capacity,irq::PeripheralSources>&arbiter,
 const clock::Counters&counters,const irq::Context&actual,const Caller&caller,
 const Read&read,const ReadP&readP,Writes&writes,std::uint64_t maximumInstructions)noexcept {
 Result result;if(!caller.prepared||!caller.requestsCompleteThroughReturn||caller.pc>0xffffffu||caller.status>0xffffffu||!counters.prepared||counters.instructions!=actual.instructions||actual.mode.arithmetic!=(caller.status&0x326c00u)||actual.mode.mask!=((caller.status>>8)&3u))return result;
 auto nextArbiter=arbiter;result.decision=nextArbiter.before(actual);if(result.decision.status!=irq::Status::admit){result.status=result.decision.status==irq::Status::runPeripherals||result.decision.status==irq::Status::masked||result.decision.status==irq::Status::prevented||result.decision.status==irq::Status::ordinaryRequired||result.decision.status==irq::Status::handlerRequired?Status::notAdmitted:Status::arbitration;return result;}
 if(nextArbiter.admit(result.decision)!=irq::Status::handlerRequired){result.status=Status::arbitration;return result;}
 auto nextRegisters=registers;auto nextPorts=ports;auto nextDax=dax;auto nextWrites=writes;
 result.handler=body::process(nextRegisters,nextPorts[0],nextPorts[1],nextDax,{result.decision.vector,caller.status,caller.pc,true,actual.mode.processing==irq::Processing::ordinary,actual.mode.prevented,caller.knownFixedBodies,caller.clockEnabled,counters.instructions},read,readP,nextWrites,maximumInstructions);
 if(result.handler.status!=body::Status::applied){result.status=Status::handler;return result;}
 if(result.handler.instructions>std::uint64_t(-1)-counters.instructions||result.handler.cycles>std::uint64_t(-1)-counters.cycles){result.status=Status::overflow;return result;}
 result.counters={counters.instructions+result.handler.instructions,counters.cycles+result.handler.cycles,true,false};result.context={result.counters.instructions,{result.handler.returnedStatus&0x326c00u,(result.handler.returnedStatus>>8)&3u,irq::Processing::ordinary,result.handler.prevented},true,caller.requestsCompleteThroughReturn};
 const auto completed=result.handler.fast?nextArbiter.completeFastHandler(result.decision.vector,result.context):nextArbiter.completeHandler(result.decision.vector,result.context);
 if(completed!=(result.handler.fast?irq::Status::ordinaryRequired:irq::Status::ready)){result.status=Status::arbitration;return result;}
 registers=nextRegisters;ports=nextPorts;dax=nextDax;writes=nextWrites;arbiter=nextArbiter;result.status=Status::applied;return result;
}
struct OpaqueCaller {bool prepared=false,safeStack=false,knownFixedBodies=false,clockEnabled=false,requestsCompleteThroughReturn=false;};
struct OpaqueResult {Status status=Status::invalidInput;irq::Decision decision{};body::OpaqueResult handler{};clock::Counters counters{};irq::Context context{};};
template<std::size_t Capacity,class Read,class ReadP,class Writes>OpaqueResult dispatchOpaque(body::Registers&registers,std::array<port::Interface,2>&ports,canonical_dax::Transmitter&dax,irq::Arbiter<Capacity,irq::PeripheralSources>&arbiter,const clock::Counters&counters,const irq::Context&actual,const OpaqueCaller&caller,const Read&read,const ReadP&readP,Writes&writes,std::uint64_t maximumInstructions)noexcept {
 OpaqueResult result;if(!caller.prepared||!caller.requestsCompleteThroughReturn||!counters.prepared||!actual.prepared||counters.instructions!=actual.instructions||actual.mode.arithmetic||actual.mode.mask>3)return result;
 auto nextArbiter=arbiter;result.decision=nextArbiter.before(actual);if(result.decision.status!=irq::Status::admit){result.status=result.decision.status==irq::Status::runPeripherals||result.decision.status==irq::Status::masked||result.decision.status==irq::Status::prevented||result.decision.status==irq::Status::ordinaryRequired||result.decision.status==irq::Status::handlerRequired?Status::notAdmitted:Status::arbitration;return result;}if(nextArbiter.admit(result.decision)!=irq::Status::handlerRequired){result.status=Status::arbitration;return result;}
 auto nextRegisters=registers;auto nextPorts=ports;auto nextDax=dax;auto nextWrites=writes;result.handler=body::processOpaque(nextRegisters,nextPorts[0],nextPorts[1],nextDax,{result.decision.vector,actual.mode.mask,actual.mode.arithmetic,counters.instructions,true,actual.mode.processing==irq::Processing::ordinary,actual.mode.prevented,caller.safeStack,caller.knownFixedBodies,caller.clockEnabled},read,readP,nextWrites,maximumInstructions);
 if(result.handler.status!=body::Status::applied){result.status=Status::handler;return result;}if(result.handler.instructions>std::uint64_t(-1)-counters.instructions||result.handler.cycles>std::uint64_t(-1)-counters.cycles){result.status=Status::overflow;return result;}
 result.counters={counters.instructions+result.handler.instructions,counters.cycles+result.handler.cycles,true,false};result.context=actual;result.context.instructions=result.counters.instructions;result.context.mode.processing=irq::Processing::ordinary;result.context.mode.prevented=result.handler.prevented;result.context.requestsCompleteThroughPrelude=caller.requestsCompleteThroughReturn;const auto completed=result.handler.fast?nextArbiter.completeFastHandler(result.decision.vector,result.context):nextArbiter.completeHandler(result.decision.vector,result.context);if(completed!=(result.handler.fast?irq::Status::ordinaryRequired:irq::Status::ready)){result.status=Status::arbitration;return result;}registers=nextRegisters;ports=nextPorts;dax=nextDax;writes=nextWrites;arbiter=nextArbiter;result.status=Status::applied;return result;
}
}

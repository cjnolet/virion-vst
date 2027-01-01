#pragma once
#include "ti2_canonical_esai_clock.hpp"
#include "ti2_canonical_esai_interface.hpp"
#include "ti2_canonical_irq_arbitration.hpp"
namespace virion::ti2::canonical_esai_full_clock {
namespace clock=canonical_esai_clock;namespace port=canonical_esai_interface;namespace irq=canonical_irq_arbitration;
enum class Status {applied,notScheduled,invalidInput,clock,interface,arbitration};
struct Input {
 std::array<const port::RxFrame*,2> receive{};
 std::array<port::OutputCapacity,2> output{};
 port::DMA dma{};
};
struct Event {unsigned bank=0;bool transmit=false;};
struct Result {
 Status status=Status::invalidInput;clock::Result clockResult{};port::Status interfaceStatus=port::Status::unprepared;
 irq::Decision decision{};std::array<port::Effects,2> tx{},rx{};
 std::array<Event,4> publications{};unsigned publicationCount=0;
 std::array<unsigned,8> requests{};unsigned requestCount=0;
};
template<std::size_t Capacity>clock::Pending pending(const irq::Arbiter<Capacity,irq::PeripheralSources>&arbiter)noexcept {
 clock::Pending result;result.any=arbiter.pendingCount()!=0;result.complete=true;
 for(std::size_t i=0;i<arbiter.pendingCount();++i){const auto request=arbiter.pendingAt(i);if(request){const auto v=request->vector;if(v>=0x30&&v<=0x3e)result.interfaces[0]=true;if(v>=0x70&&v<=0x7e)result.interfaces[1]=true;}}
 return result;
}
// One genuine admitted peripheral prelude. All TX interfaces precede all RX
// interfaces, including their frame callbacks and request publication. No DMA
// listener or IRQ body is replaced by an empty successful callback. The caller
// owns actual frame/link capacity, all CPU/IRQ execution and its exact counters.
// Failed late RX/input/output/publication leaves all three owners unchanged.
template<std::size_t Capacity>Result service(clock::Clock&clockOwner,std::array<port::Interface,2>&ports,
 irq::Arbiter<Capacity,irq::PeripheralSources>&arbiter,const clock::Counters&counters,const irq::Context&context,const Input&input)noexcept {
 Result result;if(!counters.prepared||counters.instructions!=context.instructions||clockOwner.awaitingTickCompletion())return result;
 const auto&configuration=clockOwner.snapshot();if(configuration.interfaceCount!=2)return result;
 for(unsigned i=0;i<2;++i){const auto&s=ports[i].snapshot();if(!s.valid()||s.bank!=(i?port::Bank::y:port::Bank::x)||configuration.interfaces[i].transmit!=bool(unsigned(s.tcr)&63u)||configuration.interfaces[i].receive!=bool(unsigned(s.rcr)&15u))return result;}
 auto nextArbiter=arbiter;result.decision=nextArbiter.before(context);if(!result.decision.executePeripherals){result.status=result.decision.status==irq::Status::admit||result.decision.status==irq::Status::handlerRequired||result.decision.status==irq::Status::prevented||result.decision.status==irq::Status::ordinaryRequired?Status::notScheduled:Status::arbitration;return result;}
 auto nextClock=clockOwner;auto nextPorts=ports;
 result.clockResult=nextClock.exec(counters,pending(nextArbiter));if(result.clockResult.status!=clock::Status::ready){result.status=Status::clock;return result;}
 if(result.clockResult.tick){
  for(unsigned direction=0;direction<2;++direction)for(unsigned i=0;i<2;++i){const auto mask=direction?result.clockResult.receive:result.clockResult.transmit;if(!(mask&(1u<<i)))continue;
   const auto effect=direction?nextPorts[i].receiveTick(input.dma,input.receive[i]):nextPorts[i].transmitTick(input.dma,input.output[i]);
   if(effect.status!=port::Status::applied){result.status=Status::interface;result.interfaceStatus=effect.status;return result;}
   (direction?result.rx[i]:result.tx[i])=effect.effects;
   if(effect.effects.transmitFramePublished||effect.effects.receiveFrameConsumed)result.publications[result.publicationCount++]={i,!bool(direction)};
   for(unsigned j=0;j<effect.effects.requestCount;++j){const auto vector=effect.effects.requests[j];result.requests[result.requestCount++]=vector;const auto published=nextArbiter.publish(vector,irq::Publication::peripheralAfterPrelude,context);if(published!=irq::Status::queued&&published!=irq::Status::coalesced){result.status=Status::arbitration;return result;}}
  }
  if(nextClock.completeTick(pending(nextArbiter))!=clock::Status::ready){result.status=Status::clock;return result;}
 }
 clockOwner=nextClock;ports=nextPorts;arbiter=nextArbiter;result.status=Status::applied;return result;
}
}

#pragma once
#include "ti2_canonical_esai_full_clock.hpp"
#include "ti2_canonical_esai_irq_dispatch.hpp"
#include <algorithm>

namespace virion::ti2::canonical_audio_peripherals {
namespace serial=canonical_esai_full_clock;
namespace digital=canonical_dax;
namespace irq=canonical_irq_arbitration;
namespace clock=canonical_esai_clock;
namespace port=canonical_esai_interface;
namespace dispatch=canonical_esai_irq_dispatch;

// One executing DSP's retained audio peripherals. Default construction leaves
// each owner unprepared. Setup must establish each actual clock, interface,
// DAX and queued-request history through those owners' checked preparation APIs.
template<std::size_t Capacity=64>struct State {
 clock::Clock serialClock;
 std::array<port::Interface,2> ports;
 digital::Transmitter dax;
 irq::Arbiter<Capacity,irq::PeripheralSources> interrupts;
};
enum class Status {applied,notScheduled,invalidInput,serial,digital,arbitration};
struct Input {serial::Input serialInput;digital::Capacity digitalOutput;};
struct Result {
 Status status=Status::invalidInput;
 serial::Result serialResult;
 digital::Result digitalResult;
 unsigned audioDelayInstructions=0;
 explicit operator bool()const noexcept{return status==Status::applied;}
};

// Audio section of one real peripheral prelude: refresh DAX clock inputs,
// service both ESAI transmitters before both receivers, then service DAX and
// publish its request after the ESAI requests. Full state commits together;
// late output backpressure or a full request queue cannot lose a frame.
//
// Counters and request-completeness facts belong to the executing native CPU
// and board. This section neither advances an ordinary instruction nor runs
// HDI/timers/resource DMA. Their actual owners must complete the same prelude;
// audioDelayInstructions is only this section's deadline. Unknown active ESAI
// DMA listeners reject through the concrete interface owner. Returned effects
// are provisional unless status is applied; callers publish them exactly once.
template<std::size_t Capacity>Result service(State<Capacity>& actual,
 const clock::Counters& counters,const irq::Context& context,const Input& input)noexcept {
 Result result;
 if(!counters.prepared||!context.prepared||counters.instructions!=context.instructions)return result;
 auto next=actual;
 const auto& configuration=next.serialClock.snapshot();
 if(!configuration.prepared)return result;
 const auto clocked=next.dax.clocks(configuration.speedHz,configuration.externalHz);
 if(clocked!=digital::Status::applied){result.status=Status::digital;result.digitalResult.status=clocked;return result;}
 result.serialResult=serial::service(next.serialClock,next.ports,next.interrupts,counters,context,input.serialInput);
 if(result.serialResult.status==serial::Status::notScheduled){result.status=Status::notScheduled;return result;}
 if(result.serialResult.status!=serial::Status::applied){result.status=Status::serial;return result;}
 result.digitalResult=next.dax.exec(counters.instructions,input.digitalOutput);
 if(result.digitalResult.status!=digital::Status::applied){result.status=Status::digital;return result;}
 if(result.digitalResult.request){
  const auto published=next.interrupts.publish(result.digitalResult.request,irq::Publication::peripheralAfterPrelude,context);
  if(published!=irq::Status::queued&&published!=irq::Status::coalesced){result.status=Status::arbitration;return result;}
 }
 result.audioDelayInstructions=std::min(result.serialResult.clockResult.delayInstructions,result.digitalResult.delay);
 actual=next;result.status=Status::applied;return result;
}

// The same retained interfaces, DAX and FIFO execute the admitted native
// handler. Actual caller status/PC, fixed code closure and request completeness
// remain explicit. Exact returned instruction/model-cycle counts enter the
// caller's next CPU epoch. RTI prevention and fast-pair ordinary obligations
// are retained by the arbiter; no successful instruction is fabricated here.
template<std::size_t Capacity,class Read,class ReadP,class Writes>
dispatch::Result interrupt(State<Capacity>& actual,canonical_registers::State& registers,
 const clock::Counters& counters,const irq::Context& context,const dispatch::Caller& caller,
 const Read& read,const ReadP& code,Writes& writes,std::uint64_t maximumInstructions)noexcept {
 return dispatch::dispatch(registers,actual.ports,actual.dax,actual.interrupts,
  counters,context,caller,read,code,writes,maximumInstructions);
}
} // namespace virion::ti2::canonical_audio_peripherals

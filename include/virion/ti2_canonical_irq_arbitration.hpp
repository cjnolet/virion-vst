#pragma once
#include "ti2_canonical_serial_sync.hpp"
namespace virion::ti2::canonical_irq_arbitration {
using Mode=canonical_serial_sync::Mode;using Processing=canonical_serial_sync::Processing;
enum class Status {ready,queued,coalesced,runPeripherals,masked,prevented,admit,handlerRequired,ordinaryRequired,unprepared,invalidInput,unknownSource,incompleteRequests,capacity};
enum class Publication {beforePrelude,peripheralAfterPrelude};
struct Context {std::uint64_t instructions=0;Mode mode{};bool prepared=false,requestsCompleteThroughPrelude=false;};
struct Pending {unsigned vector=0;std::uint64_t eligibleAt=0;};
struct Decision {Status status=Status::unprepared;unsigned vector=0;std::uint64_t at=0,arrival=0;unsigned token=0;bool executePeripherals=false;};
inline constexpr std::optional<unsigned> priority(unsigned vector)noexcept{return vector==0x18||vector==0x3e?std::optional<unsigned>(2):std::nullopt;}

struct ResourceSources {static std::optional<unsigned> priority(unsigned vector)noexcept{return canonical_irq_arbitration::priority(vector);}};
// Explicit sources from the TI2 DMA0, DAX, timers, HDI and X/Y ESAI peripherals. A source's
// admission never establishes that its concrete vector body is implemented.
struct PeripheralSources {static std::optional<unsigned> priority(unsigned vector)noexcept {
 return vector==0x18||vector==0x28||vector==0x2a||vector==0x2e||vector==0x60||vector==0x62||
        (vector>=0x30&&vector<=0x3e&&!(vector&1u))||
        (vector>=0x54&&vector<=0x5e&&!(vector&1u))||
        (vector>=0x70&&vector<=0x7e&&!(vector&1u))?std::optional<unsigned>(2):std::nullopt;
}};

// TI2 source/arbitration policy for concrete DMA0 and ESAI-last-slot owners.
// FixedEventClock supplies bounded stable ordering; its private integer units
// here are arrival ORDINALS, not DSP instruction time. Eligibility and actual
// CPU instruction boundaries are separate fields. No clock conversion occurs.
// The original core queues FIFO, coalesces a masked source only while already
// pending, does not scan past a masked head, and suppresses peripheral execution
// during a long IRQ and the ordinary instruction following RTI. This owner
// admits a vector; it never substitutes success for executing its real handler.
template<class Sources,class=void>struct AcceptedArithmetic {static constexpr unsigned bits=0;};
template<class Sources>struct AcceptedArithmetic<Sources,std::void_t<decltype(Sources::acceptedArithmetic)>> {static constexpr unsigned bits=Sources::acceptedArithmetic;};
template<std::size_t Capacity=64,class Sources=ResourceSources>class Arbiter {
 dsp_lab::runtime::FixedEventClock<unsigned,Capacity> order_{};std::array<Pending,Capacity> pending_{};std::array<bool,Capacity> used_{};
 Context context_{};std::uint64_t nextArrival_=0,admittedAt_=0;unsigned activeVector_=0;bool prepared_=false,allSourcesKnown_=false,preludeTaken_=false,peripheralsAdmitted_=false,fastOrdinaryPending_=false;Decision lastDecision_{};
 static bool sameMode(const Mode&a,const Mode&b)noexcept{return a.arithmetic==b.arithmetic&&a.mask==b.mask&&a.processing==b.processing&&a.prevented==b.prevented;}
 static bool valid(const Context&c)noexcept{return c.prepared&&!(c.mode.arithmetic&~AcceptedArithmetic<Sources>::bits)&&c.mode.mask<=3&&(c.mode.processing==Processing::ordinary||c.mode.processing==Processing::longInterrupt);}
 bool has(unsigned vector)const noexcept{for(unsigned i=0;i<Capacity;++i)if(used_[i]&&pending_[i].vector==vector)return true;return false;}
 Status append(Pending pending)noexcept{if(!Sources::priority(pending.vector))return Status::unknownSource;if(nextArrival_==std::uint64_t(-1))return Status::capacity;for(unsigned i=0;i<Capacity;++i)if(!used_[i]){if(!order_.scheduleAt(nextArrival_,i))return Status::capacity;++nextArrival_;used_[i]=true;pending_[i]=pending;return Status::queued;}return Status::capacity;}
public:
 Status prepareActual(const Context&actual,const Pending*requests,std::size_t count,bool allSourcesKnown)noexcept{
  if(!valid(actual)||actual.mode.processing!=Processing::ordinary||(!requests&&count)||count>Capacity)return Status::invalidInput;if(!allSourcesKnown)return Status::incompleteRequests;
  Arbiter next;next.order_.reset(0);next.context_=actual;next.prepared_=next.allSourcesKnown_=true;
  for(std::size_t i=0;i<count;++i){if(requests[i].eligibleAt>actual.instructions&&(actual.instructions==std::uint64_t(-1)||requests[i].eligibleAt!=actual.instructions+1))return Status::invalidInput;const auto s=next.append(requests[i]);if(s!=Status::queued)return s;}
  *this=next;return Status::ready;
 }
 Decision before(const Context&actual)noexcept{
  if(!prepared_)return {};if(!valid(actual)||actual.instructions<context_.instructions)return {Status::invalidInput};if(!allSourcesKnown_||!actual.requestsCompleteThroughPrelude)return {Status::incompleteRequests};
  if(fastOrdinaryPending_){if(actual.instructions!=context_.instructions||!sameMode(actual.mode,context_.mode))return {Status::invalidInput};return {Status::ordinaryRequired,0,actual.instructions};}
  if(actual.instructions==context_.instructions&&preludeTaken_){if(!sameMode(actual.mode,context_.mode))return {Status::invalidInput};return lastDecision_;}context_=actual;preludeTaken_=true;peripheralsAdmitted_=false;
  if(!activeVector_&&actual.mode.processing==Processing::longInterrupt)return lastDecision_={Status::unknownSource,0,actual.instructions};if(activeVector_)return lastDecision_={Status::handlerRequired,activeVector_,actual.instructions};
  if(actual.mode.prevented)return lastDecision_={Status::prevented,0,actual.instructions};const auto first=order_.next();if(!first){peripheralsAdmitted_=true;return lastDecision_={Status::runPeripherals,0,actual.instructions,0,0,true};}const auto request=pending_[first->token];
  if(request.eligibleAt>actual.instructions){peripheralsAdmitted_=true;return lastDecision_={Status::runPeripherals,0,actual.instructions,0,0,true};}const auto level=Sources::priority(request.vector);if(!level)return lastDecision_={Status::unknownSource,request.vector,actual.instructions};
  if(*level<actual.mode.mask){peripheralsAdmitted_=true;return lastDecision_={Status::masked,request.vector,actual.instructions,first->at,first->token,true};}return lastDecision_={Status::admit,request.vector,actual.instructions,first->at,first->token,false};
 }
 Status publish(unsigned vector,Publication phase,const Context&actual)noexcept{
  if(!prepared_)return Status::unprepared;if(fastOrdinaryPending_)return Status::invalidInput;const auto level=Sources::priority(vector);if(!level)return Status::unknownSource;if(!valid(actual)||actual.instructions<context_.instructions)return Status::invalidInput;
  if(phase==Publication::beforePrelude){if(actual.instructions==context_.instructions&&preludeTaken_)return Status::invalidInput;if(actual.instructions>context_.instructions){context_=actual;preludeTaken_=peripheralsAdmitted_=false;}}
  else if(phase==Publication::peripheralAfterPrelude){if(!preludeTaken_||!peripheralsAdmitted_||actual.instructions!=context_.instructions||!sameMode(actual.mode,context_.mode))return Status::invalidInput;}
  else return Status::invalidInput;
  if(!sameMode(actual.mode,context_.mode))return Status::invalidInput;if(*level<context_.mode.mask&&has(vector))return Status::coalesced;
  auto eligible=actual.instructions;if(phase==Publication::peripheralAfterPrelude){if(eligible==std::uint64_t(-1))return Status::invalidInput;++eligible;}return append({vector,eligible});
 }
 Status admit(const Decision&decision)noexcept{
  if(!prepared_||activeVector_||!preludeTaken_||lastDecision_.status!=Status::admit||decision.status!=Status::admit||decision.at!=context_.instructions||context_.mode.processing!=Processing::ordinary||context_.mode.prevented||context_.mode.mask==3)return Status::invalidInput;
  const auto first=order_.next();if(!first||first->at!=decision.arrival||first->token!=decision.token||pending_[first->token].vector!=decision.vector||pending_[first->token].eligibleAt>context_.instructions)return Status::invalidInput;
  if(order_.cancel(first->token)!=1)return Status::invalidInput;used_[first->token]=false;activeVector_=decision.vector;admittedAt_=context_.instructions;peripheralsAdmitted_=false;lastDecision_={Status::handlerRequired,activeVector_,context_.instructions};return Status::handlerRequired;
 }
 // Call only after the concrete native vector/handler owner has really reached
 // its RTI. The owner supplies actual returned context; no duration is guessed.
 Status completeHandler(unsigned vector,const Context&actualRTI)noexcept{
  if(!prepared_||!activeVector_||vector!=activeVector_||!valid(actualRTI)||actualRTI.instructions<=admittedAt_||actualRTI.instructions<context_.instructions||!actualRTI.requestsCompleteThroughPrelude||actualRTI.mode.processing!=Processing::ordinary||!actualRTI.mode.prevented)return Status::invalidInput;
  context_=actualRTI;activeVector_=0;preludeTaken_=peripheralsAdmitted_=false;lastDecision_={};return Status::ready;
 }
 // The real fast vector has finished, but execInterpreter still executes
 // the interrupted ordinary instruction inside THIS prelude. Calling before
 // cannot clear prevention, admit another IRQ or run peripherals at this point.
 Status completeFastHandler(unsigned vector,const Context&actualReturn)noexcept {
  if(!prepared_||!activeVector_||vector!=activeVector_||!valid(actualReturn)||actualReturn.instructions<=admittedAt_||actualReturn.instructions<context_.instructions||!actualReturn.requestsCompleteThroughPrelude||actualReturn.mode.processing!=Processing::ordinary||!actualReturn.mode.prevented)return Status::invalidInput;
  context_=actualReturn;activeVector_=0;fastOrdinaryPending_=true;preludeTaken_=true;peripheralsAdmitted_=false;lastDecision_={Status::ordinaryRequired,0,actualReturn.instructions};return Status::ordinaryRequired;
 }
 // Caller has actually retired that ordinary instruction, with the native
 // execution owner's real returned epoch/mode. Prevention is still active;
 // only the following genuine CPU prelude consumes it.
 Status completeFastOrdinary(const Context&actualReturn)noexcept {
  if(!prepared_||!fastOrdinaryPending_||!valid(actualReturn)||actualReturn.instructions<=context_.instructions||!actualReturn.requestsCompleteThroughPrelude||actualReturn.mode.processing!=Processing::ordinary||!actualReturn.mode.prevented)return Status::invalidInput;
  context_=actualReturn;fastOrdinaryPending_=false;preludeTaken_=peripheralsAdmitted_=false;lastDecision_={};return Status::ready;
 }
 bool samePreludeOrdinaryRequired()const noexcept{return fastOrdinaryPending_;}
 std::size_t pendingCount()const noexcept{return order_.size();}unsigned activeVector()const noexcept{return activeVector_;}
 std::optional<Pending> pendingAt(std::size_t index)const noexcept{auto order=order_;for(std::size_t i=0;i<=index;++i){const auto e=order.next();if(!e)return {};if(i==index)return pending_[e->token];order.cancel(e->token);}return {};}
};
}

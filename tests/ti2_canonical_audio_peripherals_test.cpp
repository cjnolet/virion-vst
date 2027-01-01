#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace s=virion::ti2::canonical_audio_peripherals;
template<std::size_t Capacity>static s::State<Capacity> prepared(){
 s::State<Capacity> state;s::port::DMA dma;dma.prepared=true;
 for(unsigned i=0;i<2;++i){
  assert(state.ports[i].prepareActualReset(i?s::port::Bank::y:s::port::Bank::x,false,true,true)==s::port::Status::applied);
  assert(state.ports[i].writeTCR(-4194303,false,dma,{true,true}).status==s::port::Status::applied);
  assert(state.ports[i].writeRCR(1).status==s::port::Status::applied);
 }
 // Declared low-clock fixture: PLL core 192000 Hz, ESAI period four,
 // DAX ACI/256 at 48000 Hz. These are model inputs, not hardware clocks.
 s::clock::Snapshot clock;clock.prepared=clock.phaseKnown=clock.ratioKnown=clock.enabled=true;
 clock.source=s::clock::Source::instructions;clock.pctl=0xf02000;clock.externalHz=12288000;clock.samplerate=24000;
 clock.speedPercent=100;clock.interfaceCount=2;clock.instructionsPerCycle=32768;
 for(auto& interface:clock.interfaces)interface.transmit=interface.receive=true;
 assert(state.serialClock.prepareActualRestart(clock,{0,0,true,false})==s::clock::Status::ready);
 assert(state.serialClock.snapshot().speedHz==192000&&state.serialClock.snapshot().period==4);
 s::digital::Snapshot dax;dax.control=9;dax.coreHz=192000;dax.aciHz=12288000;dax.period=4;
 dax.portDirection=dax.portControl=1;dax.pinsEnabled=dax.callbackAttached=dax.framePending=true;
 dax.channelA=123;dax.channelB=-456;dax.prepared=dax.clockKnown=dax.phaseKnown=true;
 assert(state.dax.prepareActual(dax,0)==s::digital::Status::applied);
 const s::irq::Context context{4,{0,3,s::irq::Processing::ordinary,false},true,true};
 assert(state.interrupts.prepareActual(context,nullptr,0,true)==s::irq::Status::ready);
 return state;
}
int main(){
 auto engine=std::make_unique<virion::Engine>();
 auto state=prepared<8>();const auto initial=state;
 s::port::RxFrame frame;frame.count=frame.known=1;frame.slots[0]={1,2,3,4};
 s::Input input;input.serialInput.dma.prepared=true;input.serialInput.receive={&frame,&frame};
 input.serialInput.output={s::port::OutputCapacity{true,true},s::port::OutputCapacity{true,true}};
 input.digitalOutput={true,false};
 s::clock::Counters counters{4,4,true,false};s::irq::Context context{4,{0,3,s::irq::Processing::ordinary,false},true,true};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 auto result=engine->serviceTI2CanonicalAudioPeripherals(state,counters,context,input);
 allocation_probe::trackAllocations=false;
 assert(!allocation_probe::allocations&&result.status==s::Status::digital&&result.digitalResult.status==s::digital::Status::blockedOutput);
 assert(state.serialClock.snapshot().lastClock==0&&state.ports[0].snapshot().txFrames==0&&state.interrupts.pendingCount()==0&&state.dax.snapshot().framePending);
 auto limited=prepared<4>();input.digitalOutput.available=true;
 result=engine->serviceTI2CanonicalAudioPeripherals(limited,counters,context,input);
 assert(result.status==s::Status::arbitration&&limited.serialClock.snapshot().lastClock==0&&limited.ports[0].snapshot().txFrames==0&&limited.interrupts.pendingCount()==0&&limited.dax.snapshot().framePending);
 input.serialInput.output[1].available=false;
 result=engine->serviceTI2CanonicalAudioPeripherals(state,counters,context,input);assert(result.status==s::Status::serial&&state.dax.snapshot().lastFrameClock==0&&state.interrupts.pendingCount()==0);
 input.serialInput.output[1].available=true;
 auto unknownDMA=input;unknownDMA.serialInput.dma.control[0]=-8366080;
 result=engine->serviceTI2CanonicalAudioPeripherals(state,counters,context,unknownDMA);assert(result.status==s::Status::serial&&state.interrupts.pendingCount()==0);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 result=engine->serviceTI2CanonicalAudioPeripherals(state,counters,context,input);
 allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&result.serialResult.publicationCount==4&&result.digitalResult.published&&result.digitalResult.output.a==123&&result.digitalResult.output.b==-456&&result.audioDelayInstructions==4);
 assert(state.serialClock.snapshot().lastClock==4&&state.dax.snapshot().lastFrameClock==4&&state.interrupts.pendingCount()==5);
 constexpr unsigned expected[]{0x3e,0x38,0x7e,0x78,0x2e};
 for(unsigned i=0;i<5;++i)assert(state.interrupts.pendingAt(i)->vector==expected[i]&&state.interrupts.pendingAt(i)->eligibleAt==5);
 auto writes=std::make_unique<virion::ti2::wave_cache::Writes>();virion::ti2::canonical_registers::State registers;registers.m.fill(0xffffff);registers.r[7]=0x4bff0;
 const auto memory=[](virion::ti2::wave_cache::Space,unsigned)->std::optional<int>{return {};};
 const auto code=[](unsigned at)->std::optional<int>{if(at==0x3e)return 0xbf080;if(at==0x3f)return 0x52012;return {};};
 const auto missingCode=[](unsigned)->std::optional<int>{return {};};
 counters={5,5,true,false};context.instructions=5;context.mode.mask=0;
 s::dispatch::Caller caller{0x55259,0,true,true,true,true};
 auto returned=engine->dispatchTI2CanonicalAudioInterrupt(state,registers,counters,context,caller,memory,missingCode,*writes,100);
 assert(returned.status==s::dispatch::Status::handler&&returned.handler.status==s::dispatch::body::Status::missingWord&&state.interrupts.pendingCount()==5&&registers.r[7]==0x4bff0&&!writes->size());
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> tiny;
 returned=engine->dispatchTI2CanonicalAudioInterrupt(state,registers,counters,context,caller,memory,code,tiny,100);
 assert(returned.status==s::dispatch::Status::handler&&returned.handler.status==s::dispatch::body::Status::capacity&&state.interrupts.pendingCount()==5&&registers.r[7]==0x4bff0&&!tiny.size());
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 returned=engine->dispatchTI2CanonicalAudioInterrupt(state,registers,counters,context,caller,memory,code,*writes,100);
 allocation_probe::trackAllocations=false;
 assert(returned.status==s::dispatch::Status::applied&&!allocation_probe::allocations&&returned.decision.vector==0x3e&&returned.handler.returnedRTI&&returned.handler.returnedPC==0x55259);
 assert(returned.counters.instructions==11&&returned.counters.cycles==21&&returned.context.mode.prevented&&registers.r[7]==0x4a000&&writes->latest(0x17)==0x4a000&&state.interrupts.pendingCount()==4);
 result=engine->serviceTI2CanonicalAudioPeripherals(state,returned.counters,returned.context,input);
 assert(result.status==s::Status::notScheduled&&result.serialResult.decision.status==s::irq::Status::prevented&&state.serialClock.snapshot().lastClock==4&&state.dax.snapshot().lastFrameClock==4&&state.interrupts.pendingCount()==4);
 assert(initial.serialClock.snapshot().lastClock==0&&initial.dax.snapshot().framePending);
 std::cout<<"PASS native ESAI/DAX clock/frame/FIFO/IRQ composition, actual R7/RTI epochs, serial-before-digital request order, prevented prelude, late backpressure/capacity/missing-code rollback and zero allocations\n";
}

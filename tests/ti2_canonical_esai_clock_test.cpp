#include "virion/ti2_canonical_esai_serial_clock.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace p=virion::ti2::canonical_esai_clock;
int main(){
 p::Clock clock;p::Snapshot s;p::Counters c{0,0,true,false};assert(clock.prepareActual(s,c)==p::Status::unknown);
 s.prepared=s.periodKnown=s.phaseKnown=s.enabled=s.ratioKnown=true;s.period=4;s.externalHz=11289600;s.speedPercent=100;s.interfaceCount=1;s.interfaces[0].transmit=true;s.instructionsPerCycle=32768;
 assert(clock.prepareActual(s,c)==p::Status::ready);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 auto r=clock.exec({4,8,true,false},{false,{},true});assert(r.status==p::Status::ready&&r.tick&&r.transmit==1&&r.delayInstructions==4);
 assert(clock.exec({5,9,true,false},{false,{},true}).status==p::Status::incompleteTick);
 assert(clock.write(p::Register::pctl,0xb400a2,{4,8,true,false})==p::Status::incompleteTick);
 assert(clock.completeTick({true,{{true,false}},true})==p::Status::ready&&clock.snapshot().interfaces[0].requestTime==4);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 s.lastClock=0;s.interfaces[0].requestTime=99;assert(clock.prepareActual(s,{100,200,true,false})==p::Status::ready);
 r=clock.exec({100,200,true,false},{true,{{true,false}},true});assert(r.status==p::Status::ready&&r.waitingRequest&&!r.tick&&r.delayInstructions==0&&clock.snapshot().lastClock==0);
 assert(clock.exec({0,0,true,false},{false,{},true}).status==p::Status::invalidInput);
 r=clock.exec({0,0,true,true},{false,{},true});assert(r.status==p::Status::ready&&!r.tick&&r.delayInstructions==4);
 s.periodKnown=false;assert(clock.prepareActual(s,c)==p::Status::unknown);s.periodKnown=true;s.phaseKnown=false;assert(clock.prepareActual(s,c)==p::Status::unknown);s.phaseKnown=true;s.source=p::Source::cycles;s.ratioKnown=false;assert(clock.prepareActual(s,c)==p::Status::unknown);s.ratioKnown=true;
 assert(clock.prepareActual(s,c)==p::Status::ready);assert(clock.exec(c,{false,{{true,false}},true}).status==p::Status::invalidInput);
 s.pctl=0xb400a2;s.samplerate=44100*3;assert(clock.prepareActualRestart(s,c)==p::Status::ready);const auto before=clock.snapshot();
 assert(clock.write(p::Register::speedPercent,0xffffffffu,c)==p::Status::overflow&&clock.snapshot().period==before.period&&clock.snapshot().speedPercent==100);
 auto binding=std::make_unique<virion::ti2::canonical_esai_serial_clock::Binding<>>();auto writes=std::make_unique<virion::ti2::wave_cache::Writes>();
 virion::ti2::canonical_registers::State regs;regs.m.fill(0xffffff);
 virion::ti2::canonical_serial_producer::Snapshot serial;serial.control=1;serial.prepared=serial.noOtherStatusSources=serial.transmitDMAInactive=true;
 virion::ti2::canonical_resource_execution::Execution execution;assert(execution.prepareActualDisabled(0,3,0,0,0,0,false,false));
 auto actual=clock.snapshot();actual.interfaces[0].receive=true;
 assert(binding->begin(0x52000,regs,*writes,serial,execution,actual,c,{0,3,virion::ti2::canonical_serial_sync::Processing::ordinary,false},nullptr,0,true)==virion::ti2::canonical_esai_serial_clock::Status::unknownOwner);
 actual.interfaces[0].receive=false;actual.phaseKnown=false;
 assert(binding->begin(0x5206d,regs,*writes,serial,execution,actual,c,{0,3,virion::ti2::canonical_serial_sync::Processing::ordinary,false},nullptr,0,true)==virion::ti2::canonical_esai_serial_clock::Status::unknownClock);
 actual.phaseKnown=true;assert(binding->begin(0x5206d,regs,*writes,serial,execution,actual,c,{0,3,virion::ti2::canonical_serial_sync::Processing::ordinary,false},nullptr,0,true)==virion::ti2::canonical_esai_serial_clock::Status::ready);
 const auto original=regs;const auto read=[](virion::ti2::canonical_serial_sync::Space area,unsigned at)->std::optional<int>{return area==virion::ti2::canonical_serial_sync::Space::x&&at==0x482be?1:0;};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 auto status=binding->resume(regs,*writes,execution,read,2);assert(status==virion::ti2::canonical_esai_serial_clock::Status::yielded&&execution.instructions==0&&regs.r==original.r&&!writes->size()&&binding->actualCounters()->instructions==2&&binding->actualCounters()->cycles==6);
 status=binding->resume(regs,*writes,execution,read,20);allocation_probe::trackAllocations=false;
 assert(status==virion::ti2::canonical_esai_serial_clock::Status::applied&&!allocation_probe::allocations&&execution.instructions==5&&binding->actualCounters()->cycles==14&&!binding->ticks());
 std::cout<<"PASS nativeESAIclock/unknownphase+period+ratio/checkeddeadline/pendingbacklog/tickcompletion/reset/overflowatomicity/unsupportedowner/noallocation\n";
}

#include "virion/ti2_canonical_serial_resource.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace p=virion::ti2::canonical_serial_resource;
namespace irq=virion::ti2::canonical_irq_arbitration;
namespace prod=virion::ti2::canonical_serial_producer;
namespace res=virion::ti2::canonical_resource_execution;
int main(){
 auto binding=std::make_unique<p::Binding<>>();auto writes=std::make_unique<virion::ti2::wave_cache::Writes>();
 p::Registers r;r.m.fill(0xffffff);r.r[7]=123;const auto original=r;
 const auto read=[](p::Space area,unsigned at)->std::optional<int>{if(area==p::Space::x&&at==0x482be)return 1;if(area==p::Space::y&&at==0x4c)return -1;return 0;};
 prod::Snapshot serial;serial.control=1;serial.clockControl=0x200;serial.slotMaskA=serial.slotMaskB=0xffff;serial.pendingLastSlot=1;serial.prepared=serial.noOtherStatusSources=serial.transmitDMAInactive=true;
 res::Execution execution;assert(execution.prepareActualDisabled(100,0,0,0,0,0,true,false));const auto initial=execution;
 const std::array<irq::Pending,2>pending{{{0x18,100},{0x3e,100}}};
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},pending.data(),pending.size(),true)==p::Status::ready);
 assert(binding->resume(r,*writes,execution,read,200)==p::Status::blockedClock&&!writes->size()&&r.r==original.r&&execution.instructions==100);
 assert(binding->certifyThrough(300));
 assert(binding->resume(r,*writes,execution,read,1)==p::Status::yielded&&binding->dmaAdmissions()==0&&!writes->size()&&execution.instructions==100);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto result=binding->resume(r,*writes,execution,read,200);
 allocation_probe::trackAllocations=false;
 assert(result==p::Status::applied&&!allocation_probe::allocations&&binding->dmaAdmissions()==1&&binding->serialAdmissions()==1);
 assert(binding->lastDMAAdmission()==100&&*binding->lastSerialAdmission()>100&&r.r[7]==0x4a000&&writes->latest(0x17)==0x4a000);
 assert(!execution.channel.interruptPending&&!binding->producer().snapshot().pendingLastSlot&&!binding->arbiter().pendingCount());
 assert(execution.instructions==100+binding->session().retiredInstructions()&&execution.instructions>100&&binding->peripheralPreludes()>0);
 writes->clear();r=original;execution=initial;
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},pending.data(),2,false)==p::Status::arbitration);
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},nullptr,0,true)==p::Status::invalidInput);
 auto unknown=pending;unknown[0].vector=0x58;
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},unknown.data(),2,true)==p::Status::invalidInput);
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0x400,0,p::Processing::ordinary,false},pending.data(),2,true)==p::Status::body);
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},pending.data(),2,true)==p::Status::ready);
 assert(binding->admitTickAt(101)&&binding->certifyThrough(300));
 assert(binding->resume(r,*writes,execution,read,200)==p::Status::producer&&!writes->size()&&r.r==original.r&&execution.instructions==100);
 // TX publications on this binding are actual peripheral-callback inputs;
 // a serial admission suppresses writes as well as ticks at that boundary.
 execution=initial;execution.channel.interruptPending=false;const irq::Pending onlySerial{0x3e,100};
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},&onlySerial,1,true)==p::Status::ready);
 assert(binding->admitTransmitWriteAt(100,0)&&binding->certifyThrough(300));
 assert(binding->resume(r,*writes,execution,read,200)==p::Status::producer&&!writes->size()&&execution.instructions==100);
 // A purported active snapshot without its matching real completion event
 // cannot be admitted onto the shared timeline.
 execution=initial;execution.channel.interruptPending=false;execution.channel.active=true;execution.channel.control=int(dsp_lab::sign_extend(0xd802c1,24));execution.channel.completionAt=108;serial.pendingLastSlot=0;
 assert(binding->begin(0x5206d,r,*writes,serial,execution,{0,0,p::Processing::ordinary,false},nullptr,0,true)==p::Status::invalidInput);
 execution=initial;serial.pendingLastSlot=1;
 // Direct concrete handler budget/capacity failures remain transactional.
 auto direct=initial;auto rr=original;
 assert(res::interrupt0(rr,direct,read,*writes,1)==res::Result::budget&&direct.instructions==100&&!writes->size()&&rr.r==original.r);
 using Tiny=dsp_lab::runtime::FixedWriteJournal<int,unsigned,1>;Tiny tiny;
 assert(res::interrupt0(rr,direct,read,tiny,200)==res::Result::capacity&&direct.instructions==100&&!tiny.size());
 std::cout<<"PASS sharednativeDMA18+ESAI3E/retainedserialcursor/concreteRTI/actualepoch/budget+clockresume/strictsources+context/latecapacity+invalidtickatomicity/noallocation\n";
}

#include "virion/ti2_canonical_resource_execution.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace e=virion::ti2::canonical_resource_execution;
int main(){
 const auto read=[](e::Space area,unsigned at)->std::optional<e::Word>{if(area==e::Space::y&&at==0x4c)return -1;return 0;};
 e::Registers r;r.m.fill(0xffffff);e::Execution execution;e::Journal writes;
 assert(e::process(e::Entry::poll53C24,r,execution,read,writes,100)==e::Result::invalidInput);
 assert(execution.prepareActualDisabled(100,0,0,0,0,0,false,false));
 const auto initial=r;
 assert(e::process(e::Entry::poll53C24,r,execution,read,writes,7)==e::Result::budget&&writes.size()==0&&execution.instructions==100&&r.r==initial.r);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=e::process(e::Entry::poll53C24,r,execution,read,writes,8);
 allocation_probe::trackAllocations=false;
 assert(status==e::Result::applied&&!allocation_probe::allocations&&execution.instructions==108&&writes.size()==2&&writes.latest(0x53b09)==0);
 e::Execution irq;assert(irq.prepareActualDisabled(100,0,0,0,0,0,true,false));e::Registers ir=initial;e::Journal pending;
 assert(e::process(e::Entry::poll53C24,ir,irq,read,pending,100)==e::Result::applied&&!irq.channel.interruptPending&&irq.instructions==126);
 const auto missing=[](e::Space,unsigned)->std::optional<e::Word>{return {};};
 const auto count=execution.instructions;e::Journal absent;
 assert(e::process(e::Entry::poll53C24,r,execution,missing,absent,100)==e::Result::memory&&execution.instructions==count&&!absent.size());
 dsp_lab::runtime::FixedWriteJournal<e::Word,unsigned,1> limited;
 assert(e::process(e::Entry::poll53C24,r,execution,read,limited,100)==e::Result::capacity&&execution.instructions==count&&!limited.size());
 // Journal exhaustion inside DMA's immediate payload fill keeps its real
 // capacity error and rolls back the peripheral/clock along with CPU writes.
 e::Execution small;assert(small.prepareActualDisabled(100,3,0,0,0,0,false,false));
 e::Registers chained=initial;chained.r[6]=0x70000;
 const auto chainRead=[&](e::Space area,unsigned at)->std::optional<e::Word>{
  if(area==e::Space::x&&at==0x70000)return 0x82000;
  if(area==e::Space::x&&at==0x82000)return 65;
  return read(area,at);
 };
 dsp_lab::runtime::FixedWriteJournal<e::Word,unsigned,64> fullAtDma;
 assert(e::process(e::Entry::chain53BEB,chained,small,chainRead,fullAtDma,1000)==e::Result::capacity&&!fullAtDma.size()&&small.instructions==100&&!small.channel.active&&small.clock.size()==0);
 std::cout<<"PASS native annotated resource instruction budget, actual IRQ entry, missing/capacity rollback and zero allocations\n";
}

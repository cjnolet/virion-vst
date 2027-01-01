#include "virion/ti2_canonical_serial_sync.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace s=virion::ti2::canonical_serial_sync;
int main(){using Writes=virion::ti2::wave_cache::Writes;auto session=std::make_unique<s::Session<>>();auto writes=std::make_unique<Writes>();s::Registers registers;registers.m.fill(0xffffff);registers.r[7]=123;const auto initial=registers;
 const auto read=[](s::Space space,unsigned at)->std::optional<int>{if(space==s::Space::x){if(at==0xffffb5)return 0x125;if(at==0xffffb3)return 0;if(at==0x482be||at==0x482bf||at==0x4806f||at==0x5205a)return 0;if(at==0xfffffd)return 0;}if(space==s::Space::y){if(at==0x52059)return 1;if(at==0xffff98)return 0xabcdef-0x1000000;}return {};};
 assert(session->begin(0x52000,registers,*writes,{0,0,s::Processing::ordinary,false})==s::Status::ready);
 assert(session->resume(registers,*writes,read,1)==s::Status::blocked&&session->retiredInstructions()==0&&!writes->size());
 assert(session->schedule(2,{s::EventKind::publication,s::Space::x,0xffffb3,0x2000,{}}));
 assert(session->certifyThrough(4));assert(!session->schedule(3,{}));
 assert(session->resume(registers,*writes,read,100)==s::Status::blocked&&session->retiredInstructions()==5&&!writes->size()&&registers.r==initial.r);
 assert(session->provisionalWrites().latest(0xffffb5)==int(0x800125-0x1000000));
 // The admitted interrupt is explicit; the publication alone never changes R7.
 assert(session->provisionalRegisters().r[7]==123);
 assert(session->schedule(5,{s::EventKind::publication,s::Space::x,0xffffb3,0,{}}));
 assert(session->schedule(5,{s::EventKind::admittedLastSlotIRQ,s::Space::x,0,0,{0,0,s::Processing::ordinary,false}}));
 assert(session->schedule(10,{s::EventKind::publication,s::Space::x,0xffffb5,0x800777-0x1000000,{}}));
 assert(session->certifyThrough(100));allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=session->resume(registers,*writes,read,100);allocation_probe::trackAllocations=false;
 assert(result==s::Status::applied&&!allocation_probe::allocations&&registers.r[7]==0x4a000&&writes->latest(0x17)==0x4a000&&writes->latest(0xffffb5)==0x125&&writes->latest(0xffffd7)==3);
 // A later actual external publication supersedes the CPU journal in readback.
 assert(session->peripheralState().read(s::Space::x,0xffffb5)==0x800777-0x1000000&&session->mode().mask==0&&session->mode().processing==s::Processing::ordinary);
 registers=initial;writes->clear();assert(session->begin(0x52000,registers,*writes,{})==s::Status::ready);assert(session->schedule(0,{s::EventKind::admittedLastSlotIRQ,s::Space::x,0,0,{}}));assert(session->certifyThrough(50));assert(session->resume(registers,*writes,read,100)==s::Status::invalidEvent&&!writes->size()&&registers.r==initial.r);
 // An actual caller's one-instruction prevention expires after that ordinary
 // instruction; an explicit actual context change can then alter the mask.
 assert(session->begin(0x52000,registers,*writes,{0,3,s::Processing::ordinary,true})==s::Status::ready);
 assert(session->schedule(1,{s::EventKind::context,s::Space::x,0,0,{0,2,s::Processing::ordinary,false}}));
 assert(session->schedule(1,{s::EventKind::admittedLastSlotIRQ,s::Space::x,0,0,{0,2,s::Processing::ordinary,false}}));
 assert(session->schedule(7,{s::EventKind::publication,s::Space::x,0xffffb3,0x2000,{}}));
 assert(session->schedule(8,{s::EventKind::publication,s::Space::x,0xffffb3,0,{}}));
 assert(session->certifyThrough(100));assert(session->resume(registers,*writes,read,1)==s::Status::yielded&&!session->mode().prevented&&!writes->size());assert(session->resume(registers,*writes,read,100)==s::Status::applied&&session->mode().mask==2&&!session->mode().prevented&&registers.r[7]==0x4a000);
 registers=initial;writes->clear();
 // Real raw AGU wrap, an 8192-store clear, and serial wait resumability.
 assert(session->begin(0x5206d,registers,*writes,{})==s::Status::ready);assert(session->certifyThrough(9000));assert(session->resume(registers,*writes,read,10)==s::Status::yielded&&!writes->size());assert(session->resume(registers,*writes,read,10000)==s::Status::blocked&&!writes->size());assert(session->provisionalRegisters().r[0]==0x4c000&&session->provisionalRegisters().b==0&&session->provisionalWrites().latest(0x4a000)==0&&session->provisionalWrites().latest(0x4bfff)==0);
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,64> tiny;s::Session<decltype(tiny)> limited;assert(limited.begin(0x5206d,registers,tiny,{})==s::Status::ready&&limited.certifyThrough(9000));assert(limited.resume(registers,tiny,read,10000)==s::Status::capacity&&!tiny.size()&&registers.r==initial.r);
 assert(session->begin(0x52000,registers,*writes,{0x400,0,s::Processing::ordinary,false})==s::Status::invalidInput);
 std::cout<<"PASS explicit52000 events/horizon/resume/3E-52012/R7-X17-TCR, externalreadback supersedes CPUwrites, mask rejection,8192clear/yield/latecapacity atomicity/noallocation\n";
}

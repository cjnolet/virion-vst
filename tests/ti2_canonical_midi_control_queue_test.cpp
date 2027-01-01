#include <virion/engine.hpp>
#include "allocation_probe.hpp"
#include <vector>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::midi_router;
namespace q=virion::ti2::canonical_note_queue;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
static bool same(const q::State&a,const q::State&b){return same(a.registers,b.registers)&&a.transmitControl==b.transmitControl;}
struct Probe{unsigned count=0;unsigned*observed=nullptr;template<class Read>bool operator()(unsigned,c::State&,const Read&,c::Journal&writes)noexcept{++count;++*observed;return writes.stage(0x48001,123);}};
int main(){
 constexpr unsigned part=0x72040,partY=part+0x169,program=0x79000,table=0x74000,buffer=0x7c000,descriptor=0x47b51+2*17;std::vector<int>x(0xc0000),y(0x20000);auto engine=std::make_unique<virion::Engine>();auto writes=std::make_unique<c::Journal>();c::State state;c::Registers initial;initial.m.fill(0xffffff);initial.b=-c::I(0x500000)*c::unit;initial.y1=17*0x10000;initial.y0=0x400000;unsigned missing=0xffffffff,external=0,programReads=0;bool missingCode=false;Probe probe{0,&external};c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{const auto k=virion::ti2::canonical_bus::key(space,at);if(!k||*k==missing||at>=x.size())return {};return space==c::Space::y&&at<y.size()?y.at(at):x.at(at);};
 const auto code=[&](unsigned at)->std::optional<int>{++programReads;if(at!=0x519b2||missingCode)return {};return 1;};
 const auto setup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);writes->clear();state={initial,0x40};probe.count=external=programReads=0;missing=0xffffffff;missingCode=false;
  x.at(0x54131)=x.at(0x54132)=x.at(0x54133)=program;x.at(program+2)=x.at(0x1f3a)=0x100000;x.at(program+0x3e)=x.at(0x1f76)=part;x.at(part+0x126)=program;x.at(0x1f76)=part;y.at(1)=partY;y.at(0x16)=1;
  for(unsigned i=0;i<16;++i){const unsigned at=0x60040+0x400*i;x.at(0x48469+i)=at;x.at(at+0x116)=0x10000;}x.at(0x48469)=part;x.at(part+0x116)=0;x.at(partY+0x116)=0x7f0000;
  x.at(0x482cd)=0x519ba;x.at(0x482cf)=0x519d6;x.at(0x482d0)=0x519d9;x.at(0x54fa1)=0x54ff0;
  x.at(descriptor+1)=0x519b2;x.at(0x47b4e)=x.at(0x47b50)=x.at(0x47c51+2*17+1)=0x519b2;x.at(0x4810f)=x.at(0x48111)=1;
  x.at(0x29)=0x4c800;x.at(0x480c9)=0;x.at(0x48468)=part;x.at(0x48353)=1;
 };

 constexpr unsigned cursor=0x4d000;q::State queued;q::Result result;
 const auto packetSetup=[&](){queued={state.registers,state.transmitControl};queued.registers.r[0]=cursor;queued.registers.n[0]=32;result={};x.at(0x55247)=cursor-27;x.at(0x4a00b)=virion::ti2::canonical_clock::detail::raw(0xedc987);x.at(0x53c69)=0x53d51;x.at(0x53c6a)=0x53d89;x.at(0x53c6b)=0x53db7;x.at(0x53c6c)=0x53dc4;x.at(0x53c6d)=0x53dcd;x.at(0x53c6e)=0x53e07;x.at(cursor)=0x12345b;x.at(cursor+32)=virion::ti2::wave_cache::transfer(state.registers.b);x.at(cursor+64)=state.registers.y1;x.at(cursor+96)=state.registers.y0;x.at(cursor+128)=0;};
 const auto queueSetup=[&](){setup();packetSetup();};
 const auto run=[&](unsigned descriptors=4096,unsigned notes=4096){return engine->processTI2CanonicalNoteQueue(q::Entry::parent53C6F,queued,read,code,*writes,probe,result,&stack,0x12345,4096,descriptors,notes);};
 queueSetup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto control=run();allocation_probe::trackAllocations=false;
 if(control!=q::Status::applied)std::cerr<<"queue control="<<unsigned(control)<<'\n';
 assert(control==q::Status::applied&&!allocation_probe::allocations&&!probe.count&&!external&&result.packets==1&&result.midiPackets==1&&result.latestMidi.controlCalls==1&&result.latestMidi.handlerEntry==0x519ba&&result.latestMidi.handlerEntryStackKnown&&result.latestMidi.handlerEntryStack.size==4&&result.latestMidi.handlerEntryStack.top[0]==0x56061&&result.latestMidi.handlerEntryStack.top[1]==0x53e0f&&result.latestMidi.handlerEntryStack.top[2]==0x1ef2&&result.latestMidi.handlerEntryLoopAddress==0x12345&&queued.transmitControl==0x42&&result.latestMidi.transmitControl==0x42&&writes->latest(descriptor)==0x400000&&queued.registers.r[0]==cursor+160);
 queueSetup();missingCode=true;const auto codeBefore=queued;result.packets=777;assert(run()==q::Status::missingWord&&same(queued,codeBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 queueSetup();missing=part+0xb1;const auto readBefore=queued;result.packets=777;assert(run()==q::Status::missingWord&&same(queued,readBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 queueSetup();queued.transmitControl.reset();const auto controlBefore=queued;result.packets=777;assert(run()==q::Status::missingWord&&same(queued,controlBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 queueSetup();const auto legacyBefore=queued;result.packets=777;assert(engine->processTI2CanonicalNoteQueue(q::Entry::parent53C6F,queued,read,*writes,probe,result,&stack,0x12345)==q::Status::missingWord&&same(queued,legacyBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 queueSetup();const auto descriptorBefore=queued;result.packets=777;assert(run(0)==q::Status::budgetExceeded&&same(queued,descriptorBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 queueSetup();while(writes->size()<writes->capacity()-40)assert(writes->stage(9,7));const auto kept=writes->size();const auto capacityBefore=queued;result.packets=777;assert(run()==q::Status::capacity&&same(queued,capacityBefore)&&writes->size()==kept&&writes->latest(9)==7&&!probe.count&&!external&&result.packets==777);
 queueSetup();x.at(cursor+32)=-0x400000;x.at(0x482ce)=x.at(0x54fa2)=0x19b;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto reset=engine->processTI2CanonicalNoteQueue(q::Entry::parent53C6F,queued,read,*writes,probe,result,&stack,0x12345);allocation_probe::trackAllocations=false;
 assert(reset==q::Status::applied&&!allocation_probe::allocations&&!probe.count&&!external&&!programReads&&result.latestMidi.protocolResetCalls==1&&result.latestMidi.handlerEntry==0x19b&&result.latestMidi.handlerEntryStack.top[0]==0x56061&&result.latestMidi.handlerEntryStack.top[1]==0x53e0f&&queued.transmitControl==0x42&&writes->latest(0x482c0)==0x101&&writes->latest(0x482be)==0);
 const auto programSetup=[&](){setup();state.registers.y1=7*0x10000;x.at(program+2)=x.at(0x1f3a)=0;x.at(part+0x116)=0x10000;x.at(0x54148)=0;x.at(0x54147)=program;x.at(program+0x24)=x.at(0x1f5c)=0x20;x.at(program+0x26)=x.at(0x1f5e)=1;x.at(program+0x27)=x.at(0x1f5f)=buffer;x.at(program+0x28)=x.at(program+0x29)=x.at(0x1f60)=x.at(0x1f61)=table;x.at(table)=0;x.at(table+1)=16;for(unsigned i=0;i<8;++i){x.at(table+2+2*i)=0x20;x.at(table+3+2*i)=0x519b2;}};
 const auto globalSetup=[&](){programSetup();x.at(program+2)=x.at(0x1f3a)=1;x.at(0x54148)=1;x.at(0x47b51+2*7+1)=0x519b2;for(unsigned i=1;i<16;++i)x.at(0x60040+0x400*i+0x116)=0x20000;packetSetup();};
 globalSetup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto programControl=run();allocation_probe::trackAllocations=false;
 if(programControl!=q::Status::applied)std::cerr<<"queue program="<<unsigned(programControl)<<'\n';
 assert(programControl==q::Status::applied&&!allocation_probe::allocations&&!probe.count&&!external&&result.latestMidi.programMessageCalls==1&&result.latestMidi.programMessage.receivers==1&&result.latestMidi.controlCalls==1&&result.latestMidi.handlerEntry==0x519ba&&result.latestMidi.handlerEntryStackKnown&&result.latestMidi.handlerEntryStack.size==4&&result.latestMidi.handlerEntryStack.top[0]==0x56061&&result.latestMidi.handlerEntryStack.top[1]==0x53e0f&&writes->latest(0x20)==0x400000&&writes->latest(0x47b51+2*7)==0x400000&&queued.transmitControl==0x42);
 globalSetup();missingCode=true;const auto programBefore=queued;result.packets=777;assert(run()==q::Status::missingWord&&same(queued,programBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 globalSetup();const auto noteBefore=queued;result.packets=777;assert(run(4096,0)==q::Status::budgetExceeded&&same(queued,noteBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 queueSetup();auto invalid=stack;invalid.size=64;const auto invalidBefore=queued;result.packets=777;assert(q::process(q::Entry::parent53C6F,queued,read,code,*writes,probe,result,4096,&invalid,0x12345)==q::Status::invalidInput&&same(queued,invalidBefore)&&!writes->size()&&!probe.count&&!external&&result.packets==777);
 std::cout<<"PASS native native queue/controller/program literals, actual53E0F/56061/54F4C caller frames, explicit P/C2 authority, no accepting-policy substitute, complete nested rollback and zero allocations; independent original queued-controller cohorts retained separately\n";
}

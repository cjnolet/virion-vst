#include <virion/engine.hpp>
#include "allocation_probe.hpp"
#include <vector>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::midi_router;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
static bool same(const c::State&a,const c::State&b){return same(a.registers,b.registers)&&a.transmitControl==b.transmitControl&&a.controlCalls==b.controlCalls&&a.protocolResetCalls==b.protocolResetCalls&&a.programMessageCalls==b.programMessageCalls&&a.programMessage.receivers==b.programMessage.receivers&&a.programMessage.created==b.programMessage.created&&a.programMessage.retargeted==b.programMessage.retargeted&&a.programMessage.controllerState==b.programMessage.controllerState&&a.handlerEntry==b.handlerEntry&&a.handlerEntryStackKnown==b.handlerEntryStackKnown&&a.handlerEntryStack.size==b.handlerEntryStack.size&&a.handlerEntryStack.top==b.handlerEntryStack.top&&a.handlerEntryLoopAddress==b.handlerEntryLoopAddress&&a.noteCalls==b.noteCalls&&a.programNoteCalls==b.programNoteCalls;}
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
 const auto run=[&](unsigned visits=4096,unsigned notes=4096){return engine->processTI2CanonicalMidi(c::Entry::mirror5231D,state,read,code,*writes,probe,&stack,0x12345,visits,notes);};
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto control=run();allocation_probe::trackAllocations=false;
 if(control!=c::Status::applied)std::cerr<<"control status="<<unsigned(control)<<'\n';
 assert(control==c::Status::applied&&!allocation_probe::allocations&&!probe.count&&!external&&state.controlCalls==1&&state.handlerEntry==0x519ba&&state.handlerEntryStackKnown&&state.handlerEntryStack.size==3&&state.handlerEntryStack.top[0]==0x56061&&state.handlerEntryStack.top[1]==0x1ef2&&state.handlerEntryLoopAddress==0x12345&&writes->latest(descriptor)==0x400000&&programReads==1);
 setup();x.at(0x482cd)=0x519ce;assert(run()==c::Status::applied&&!probe.count&&!external&&state.controlCalls==1&&writes->latest(0x47c51+2*17)==0x400000);
 setup();x.at(0x482cd)=0x519ce;x.at(0x48111)=0;missing=0x47c51+2*17;assert(run()==c::Status::applied&&!probe.count&&!external&&!programReads&&state.controlCalls==1);
 setup();state.registers.b=-c::I(0x300000)*c::unit;assert(run()==c::Status::applied&&!probe.count&&!external&&state.handlerEntry==0x519d6&&writes->latest(0x47b4d)==0x400000);
 setup();state.registers.b=-c::I(0x200000)*c::unit;state.registers.y1=0;assert(run()==c::Status::applied&&!probe.count&&!external&&state.handlerEntry==0x519d9&&writes->latest(0x47b4f)==0);
 setup();state.registers.b=-c::I(0x200000)*c::unit;state.registers.y1=state.registers.y0=0x7f0000;assert(run()==c::Status::applied&&!probe.count&&!external&&writes->latest(0x47b4f)==0x7ffc00);
 setup();missingCode=true;state.controlCalls=777;const auto codeBefore=state;assert(run()==c::Status::missingWord&&same(state,codeBefore)&&!writes->size()&&!probe.count&&!external);
 setup();missing=part+0xb1;const auto readBefore=state;assert(run()==c::Status::missingWord&&same(state,readBefore)&&!writes->size()&&!probe.count&&!external);
 setup();const auto legacyBefore=state;assert(engine->processTI2CanonicalMidi(c::Entry::mirror5231D,state,read,*writes,probe,&stack,0x12345)==c::Status::missingWord&&same(state,legacyBefore)&&!writes->size()&&!probe.count&&!external);
 setup();const auto budgetBefore=state;assert(run(0)==c::Status::budgetExceeded&&same(state,budgetBefore)&&!writes->size()&&!probe.count&&!external);
 setup();while(writes->size()<writes->capacity()-8)assert(writes->stage(9,7));const auto kept=writes->size();const auto capacityBefore=state;assert(run()==c::Status::capacity&&same(state,capacityBefore)&&writes->size()==kept&&writes->latest(9)==7&&!probe.count&&!external);
 setup();state.registers.b=-c::I(0x400000)*c::unit;x.at(0x482ce)=x.at(0x54fa2)=0x19b;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto reset=engine->processTI2CanonicalMidi(c::Entry::mirror5231D,state,read,*writes,probe,&stack,0x12345);allocation_probe::trackAllocations=false;
 assert(reset==c::Status::applied&&!allocation_probe::allocations&&!probe.count&&!external&&!programReads&&state.protocolResetCalls==1&&!state.controlCalls&&state.handlerEntry==0x19b&&state.handlerEntryStackKnown&&state.handlerEntryStack.top[0]==0x56061&&writes->latest(0x482c0)==0x101&&writes->latest(0x482be)==0);
 setup();state.registers.b=-c::I(0x300000)*c::unit;x.at(program+2)=x.at(0x1f3a)=0;x.at(0x54fa3)=0x19b;missingCode=true;state.protocolResetCalls=777;const auto resetBefore=state;
 assert(run()==c::Status::missingWord&&same(state,resetBefore)&&!writes->size()&&!probe.count&&!external);
 const auto programSetup=[&](){setup();state.registers.y1=7*0x10000;x.at(program+2)=x.at(0x1f3a)=0;x.at(part+0x116)=0x10000;x.at(0x54148)=0;x.at(0x54147)=program;x.at(program+0x24)=x.at(0x1f5c)=0x20;x.at(program+0x26)=x.at(0x1f5e)=1;x.at(program+0x27)=x.at(0x1f5f)=buffer;x.at(program+0x28)=x.at(program+0x29)=x.at(0x1f60)=x.at(0x1f61)=table;x.at(table)=0;x.at(table+1)=16;for(unsigned i=0;i<8;++i){x.at(table+2+2*i)=0x20;x.at(table+3+2*i)=0x519b2;}};
 programSetup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto programControl=run();allocation_probe::trackAllocations=false;
 if(programControl!=c::Status::applied)std::cerr<<"program status="<<unsigned(programControl)<<'\n';
 assert(programControl==c::Status::applied&&!allocation_probe::allocations&&!probe.count&&!external&&state.programMessageCalls==1&&state.programMessage.receivers==1&&state.handlerEntry==0x54ff0&&state.handlerEntryStackKnown&&state.handlerEntryStack.size==5&&state.handlerEntryStack.top[0]==0x54f4c&&state.handlerEntryStack.top[1]==0x54fc4&&state.handlerEntryStack.top[2]==0x52325&&writes->latest(0x20)==0x400000);
 programSetup();missingCode=true;const auto programBefore=state;assert(run()==c::Status::missingWord&&same(state,programBefore)&&!writes->size()&&!probe.count&&!external);
 programSetup();const auto programBudget=state;assert(run(4096,0)==c::Status::budgetExceeded&&same(state,programBudget)&&!writes->size()&&!probe.count&&!external);
 setup();auto invalid=stack;invalid.size=64;const auto invalidBefore=state;assert(c::process(c::Entry::mirror5231D,state,read,code,*writes,probe,4096,&invalid,0x12345)==c::Status::invalidInput&&same(state,invalidBefore)&&!writes->size()&&!probe.count&&!external);
 programSetup();x.at(table+17)=0x50eec;const auto zeroCode=[](unsigned at)->std::optional<int>{return at==0x50eec?std::optional<int>{0}:std::nullopt;};
 assert(engine->processTI2CanonicalMidi(c::Entry::mirror5231D,state,read,zeroCode,*writes,probe)==c::Status::applied&&!probe.count&&!external&&state.programMessageCalls==1&&state.programMessage.receivers==1&&!state.handlerEntryStackKnown&&!state.handlerEntryLoopAddress&&writes->latest(0x46d91)==0x40&&writes->latest(0x20)==0x40);
 programSetup();x.at(table+17)=0x53319;const auto keyCode=[](unsigned at)->std::optional<int>{return at==0x53319?std::optional<int>{0}:std::nullopt;};
 assert(engine->processTI2CanonicalMidi(c::Entry::mirror5231D,state,read,keyCode,*writes,probe)==c::Status::applied&&!probe.count&&!external&&state.programMessageCalls==1&&state.programMessage.receivers==1&&!state.handlerEntryStackKnown&&!state.handlerEntryLoopAddress&&writes->latest(0x485a4)==0x80);
 std::cout<<"PASS native built-in MIDI control/program literals, actual frontend/handler caller frames, pressure/bend/alternate laws, explicit code dependency, no accepting-policy substitute, missing code/read/budget/capacity/context rollback and zero allocations; independent original routing cohorts retained separately\n";
}

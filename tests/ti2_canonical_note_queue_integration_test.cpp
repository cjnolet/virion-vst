#include <virion/engine.hpp>
#include "allocation_probe.hpp"
#include <vector>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::midi_router;
namespace q=virion::ti2::canonical_note_queue;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
struct Probe {unsigned count=0;bool accept=true;unsigned* observed=nullptr;template<class Read>bool operator()(unsigned,c::State&,const Read&,c::Journal&writes)noexcept{++count;if(observed)++*observed;return accept&&writes.stage(0x48000,123);}};
static bool same(const q::State&a,const q::State&b){return same(a.registers,b.registers)&&a.transmitControl==b.transmitControl;}
int main(){
 constexpr unsigned part=0x72040,partY=part+0x169,program=0x79000,part2=0x76040,partY2=part2+0x169,program2=0x7a000,keys=part+0xa1,keysY=partY+0xa1,pattern=0x78000;std::vector<int>x(0xc0000),y(0x20000);auto engine=std::make_unique<virion::Engine>();auto writes=std::make_unique<c::Journal>();c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.r[4]=partY;initial.n[1]=0xa1;initial.y1=0x3c0000;initial.y0=0x400000;initial.b=-c::I(0x700000)*c::unit;auto r=initial;c::State state;Probe probe;unsigned externalInvocations=0;c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;unsigned missing=0xffffffffu;
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{const auto k=virion::ti2::canonical_bus::key(space,at);if(!k||*k==missing||at>=x.size())return {};return space==c::Space::y&&at<y.size()?y.at(at):x.at(at);};
 const auto baseSetup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);writes->clear();r=initial;missing=0xffffffffu;x.at(part+0x126)=program;x.at(0x54132)=x.at(0x54133)=program;x.at(0x1f3a)=0x100000;x.at(0x1f3b)=0x30000;x.at(0x1f76)=part;x.at(0)=part;y.at(0)=partY;x.at(3)=initial.y1;y.at(3)=initial.y0;x.at(part+0x95)=0;x.at(part+0x97)=keys;x.at(partY+0x97)=keys;x.at(partY+0x116)=0x7f0000;x.at(partY+0x11a)=0x7f0000;x.at(0x55868)=0x10000;x.at(0x5eead)=program;x.at(part+0x9d)=pattern;x.at(partY+0x9e)=pattern;x.at(pattern)=0x640001;x.at(pattern+1)=-0x10000;y.at(0x16)=1;y.at(0x17)=0x7fffff;x.at(0x54145)=x.at(0x55865)=0x10000;x.at(0x53ec0)=0x400000;x.at(0x46eae)=keys;x.at(0x46eb0)=0x400001;
  x.at(0x53983)=0x80000;x.at(0x53984)=0x10000;x.at(0x53b03)=0x53983;x.at(0x53b04)=0x53985;x.at(0x53b05)=0x53b03;x.at(0x53b06)=0x10000;x.at(0x49235)=100;x.at(0x49236)=1;x.at(0x49237)=0x50;x.at(0x5ccea)=0x5cceb;x.at(0x4848f)=0x48490;y.at(0x2a)=64;x.at(0x4c000)=123;x.at(0x4c001)=456;x.at(0x53104)=x.at(0x50c42)=x.at(0x50b3c)=0xc;
  for(unsigned i=0;i<3;++i){x.at(part-0x26+8*i)=0x4f51a;x.at(partY-0x26+8*i)=0x20000;}for(unsigned i=0;i<55;++i){x.at(0x50+0x32*i+0x2b)=int(0x94000+0x100*i);y.at(0x50+0x32*i+0x2c)=-0x40000;}
 };
 const auto setup=[&](bool two=false,bool forced=false,bool retained=false){baseSetup();probe={};externalInvocations=0;probe.observed=&externalInvocations;for(unsigned i=0;i<16;++i){const unsigned at=0x60040+0x400*i;x.at(0x48469+i)=at;x.at(at+0x116)=0x10000;}x.at(0x48469)=part;x.at(0x48468)=part;x.at(0x48467)=forced?1:0;x.at(0x48466)=0;x.at(0x48354)=retained?1:0;x.at(0x48353)=1;x.at(0x48355)=0;x.at(part+0x116)=0;x.at(partY+0x113)=1;x.at(0x482ca)=0x53548;x.at(0x482cb)=0x53337;x.at(0x54f9e)=0x5483d;x.at(0x54f9f)=0x547da;x.at(0x54131)=program;x.at(0x54133)=program;x.at(0x54132)=program;x.at(0x29)=0x4c800;x.at(0x480c9)=0;y.at(1)=partY;x.at(program+1)=two?program2:0;x.at(0x1f39)=two?program2:0;x.at(program+2)=0x100000;x.at(program+3)=0x30000;x.at(program+0x3e)=part;if(two){x.at(program2+2)=0x100000;x.at(program2+3)=0x30000;x.at(program2+0x3e)=part2;x.at(part2+0x126)=program2;x.at(partY2+0x116)=0x7f0000;x.at(partY2+0x11a)=0x7f0000;}state={r,0x40};};

 constexpr unsigned cursor=0x4d000;q::State queued;q::Result result;
 const auto queueSetup=[&](bool midi=false,bool echo=false){
  setup();queued={state.registers,state.transmitControl};queued.registers.r[0]=cursor;queued.registers.n[0]=32;result={};
  x.at(0x53c5d)=program;x.at(0x53c5e)=0x100000;
  x.at(0x53c69)=0x53d51;x.at(0x53c6a)=0x53d89;x.at(0x53c6b)=0x53db7;x.at(0x53c6c)=0x53dc4;x.at(0x53c6d)=0x53dcd;x.at(0x53c6e)=0x53e07;
  x.at(cursor)=midi?0x12345b:0x123456;
  if(midi){x.at(cursor+32)=-0x700000;x.at(cursor+64)=initial.y1;x.at(cursor+96)=initial.y0;x.at(cursor+128)=0;}
  else{x.at(cursor+32)=0x100000;x.at(cursor+64)=initial.y1;x.at(cursor+96)=initial.y0;x.at(cursor+128)=0x41234;x.at(cursor+160)=0;}
  x.at(0x55247)=cursor-27;x.at(0x4a00b)=virion::ti2::canonical_clock::detail::raw(0xedc987);
  for(unsigned i=0;i<7;++i)x.at(cursor-27+43+32*i)=int(i)*17;
  if(echo){x.at(part+0x95)=0x51600;x.at(partY+0x97)=keys+2;x.at(part+0x9a)=2;x.at(keys)=0x300000;x.at(keys+1)=0x370000;x.at(keysY)=x.at(keysY+1)=0x400000;x.at(pattern)=-1;x.at(0x46eb0)=0x400001;x.at(0x48113)=1;}
 };
 const auto run=[&](unsigned descriptors=4096,unsigned notes=4096,const q::ReturnStack*frames=nullptr){return engine->processTI2CanonicalNoteQueue(q::Entry::parent53C6F,queued,read,*writes,probe,result,frames?frames:&stack,0x12345,4096,descriptors,notes);};
 queueSetup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto physical=run();allocation_probe::trackAllocations=false;
 if(physical!=q::Status::applied)std::cerr<<"physical queue="<<unsigned(physical)<<'\n';
 assert(physical==q::Status::applied&&!allocation_probe::allocations&&!probe.count&&!externalInvocations&&result.packets==1&&result.onPackets==1&&result.physical.noteOns==1&&result.physical.onset.allocations==1&&result.physical.onset.initialized==1&&result.physical.onset.entry==0x53385&&result.physical.onset.entryStackKnown&&result.physical.onset.entryStack.size==3&&result.physical.onset.entryStack.top[0]==0x53d85&&result.physical.onset.entryStack.top[1]==0x1ef2&&result.physical.onset.entryLoopAddress==0x12345&&queued.transmitControl==0x40&&queued.registers.r[0]==cursor+192);
 queueSetup(true);allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto embedded=run();allocation_probe::trackAllocations=false;
 if(embedded!=q::Status::applied)std::cerr<<"embedded queue="<<unsigned(embedded)<<'\n';
 assert(embedded==q::Status::applied&&!allocation_probe::allocations&&!probe.count&&!externalInvocations&&result.packets==1&&result.midiPackets==1&&result.latestMidi.noteCalls==1&&result.latestMidi.noteInput.notes.onset.allocations==1&&result.latestMidi.noteInput.notes.onset.initialized==1&&result.latestMidi.noteEntryStackKnown&&result.latestMidi.noteEntryStack.size==4&&result.latestMidi.noteEntryStack.top[0]==0x56061&&result.latestMidi.noteEntryStack.top[1]==0x53e0f&&result.latestMidi.noteEntryStack.top[2]==0x1ef2&&result.latestMidi.noteInput.notes.onset.entryStack.top[1]==0x53e0f&&result.latestMidi.noteEntryLoopAddress==0x12345&&queued.transmitControl==0x42&&result.latestMidi.transmitControl==0x42&&queued.registers.r[0]==cursor+160);
 queueSetup(true,true);assert(run()==q::Status::applied&&!probe.count&&!externalInvocations&&result.latestMidi.noteInput.notes.echoes==1&&queued.transmitControl==0x42&&writes->latest(0xffffc2)==0x42&&result.latestMidi.noteInput.notes.onset.entryStack.size==5&&result.latestMidi.noteInput.notes.onset.entryStack.top[0]==0x51726&&result.latestMidi.noteInput.notes.onset.entryStack.top[1]==0x56061&&result.latestMidi.noteInput.notes.onset.entryStack.top[2]==0x53e0f);
 queueSetup(true);queued.transmitControl.reset();const auto noControl=queued;result.packets=777;
 assert(run()==q::Status::missingWord&&same(queued,noControl)&&!writes->size()&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup(true);missing=0x566b0;const auto noSource=queued;result.packets=777;
 assert(run()==q::Status::missingWord&&same(queued,noSource)&&!writes->size()&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup(true);const auto descriptorBefore=queued;result.packets=777;
 assert(run(0)==q::Status::budgetExceeded&&same(queued,descriptorBefore)&&!writes->size()&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup(true);const auto noteBefore=queued;result.packets=777;
 assert(run(4096,0)==q::Status::budgetExceeded&&same(queued,noteBefore)&&!writes->size()&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup(true);while(writes->size()<writes->capacity()-40)assert(writes->stage(9,7));const auto kept=writes->size();const auto capacityBefore=queued;result.packets=777;
 assert(run()==q::Status::capacity&&same(queued,capacityBefore)&&writes->size()==kept&&writes->latest(9)==7&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup(true);for(unsigned i=0;i<55;++i)y.at(0x50+0x32*i+0x2c)=0x50000;const auto contextBefore=queued;result.packets=777;
 assert(engine->processTI2CanonicalNoteQueue(q::Entry::parent53C6F,queued,read,*writes,probe,result)==q::Status::missingContext&&same(queued,contextBefore)&&!writes->size()&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup(true);auto invalid=stack;invalid.size=64;const auto invalidBefore=queued;result.packets=777;
 assert(run(4096,4096,&invalid)==q::Status::invalidInput&&same(queued,invalidBefore)&&!writes->size()&&!probe.count&&!externalInvocations&&result.packets==777);
 queueSetup();x.at(cursor)=0;x.at(0x53c5c)=program;x.at(part-0x21)=0x120000;x.at(part-0x19)=0x230000;x.at(part-0x11)=0x340000;x.at(partY+0x9a)=0x450000;x.at(0x53c65)=0x560000;x.at(0x53c66)=0x670000;x.at(0x53c67)=0x780000;x.at(0x53c68)=0x190000;
 assert(run()==q::Status::applied&&!probe.count&&!externalInvocations&&writes->latest(0x53c61)==0x120000&&writes->latest(0x53c62)==0x230000&&writes->latest(0x53c63)==0x340000&&writes->latest(0x53c64)==0x450000&&writes->latest(part-0x21)==0x560000&&writes->latest(part-0x19)==0x670000&&writes->latest(part-0x11)==0x780000&&writes->latest(partY+0x9a)==0x190000&&writes->latest(cursor-27+133)==0x120000&&writes->latest(cursor-27+229)==0x450000);
 queueSetup();x.at(0x4a00b)=0;x.at(0x48293)=0;
 assert(run()==q::Status::applied&&!probe.count&&!externalInvocations&&!result.packets&&writes->latest(0x4a005)==virion::ti2::canonical_clock::detail::raw(0xedc987)&&!result.physical.noteOns);
 std::cout<<"PASS native retained parent capture/replay/resync and deferred physical/MIDI literals, actual53D85/53E0F and nested56061/51726 frames, C2 authority, no external-policy substitution, full source/peripheral/context/descriptor/note/capacity/input rollback and zero allocations\n";
}

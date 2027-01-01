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
namespace z=virion::ti2::canonical_pre_serial_frame;
struct RejectNotes {template<class Read,class Writes>virion::ti2::canonical_arpeggiator::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{return virion::ti2::canonical_arpeggiator::Status::unsupportedCall;}};
struct RejectReset {unsigned count=0;template<class Read,class Writes>virion::ti2::canonical_global_reset::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return virion::ti2::canonical_global_reset::Status::unsupportedCall;}};
int main(){
 auto engine=std::make_unique<virion::Engine>();
 constexpr unsigned part=0x72040,partY=part+0x169,program=0x79000,descriptor=0x47b51+2*17;std::vector<int>x(0xc0000),y(0x20000);auto writes=std::make_unique<c::Journal>();c::State state;c::Registers initial;initial.m.fill(0xffffff);initial.b=-c::I(0x500000)*c::unit;initial.y1=17*0x10000;initial.y0=0x400000;unsigned missing=0xffffffff,external=0,programReads=0;bool missingCode=false;Probe probe{0,&external};c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;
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
 namespace f=virion::ti2::canonical_source_midi_frame;
 const auto prefixSetup=[&](){queueSetup();x.at(0x5f54d)=0xc;x.at(0x5f22f)=0x500;x.at(0x48572)=0x140000;x.at(0x5413b)=0x800;x.at(0x5595e)=0x101;x.at(0x482c2)=0x101;x.at(0x53ecc)=0x101;x.at(0x53eb2)=1;y.at(0x2a)=0x200;y.at(0x4a)=-8;y.at(0x4b)=3;};
 virion::ti2::canonical_global_frame::Dependencies<virion::ti2::canonical_global_programs::Reject,RejectNotes,RejectReset> globals;
 const auto setupGlobals=[&](){prefixSetup();x.at(0x54131)=0;x.at(0x55248)=64;x.at(0x4c000)=123;x.at(0x4c001)=-321;y.at(0xb11)=0x4f154;y.at(0xb10)=-1;};
 const auto run=[&](const f::Budgets& budgets=f::Budgets{}){return engine->prepareTI2CanonicalMidiFrame(queued,read,code,*writes,globals,probe,result,stack,0x12345,{},budgets);};
 setupGlobals();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto ready=run();allocation_probe::trackAllocations=false;
 if(!ready)std::cerr<<"joined status="<<unsigned(ready.status)<<" entry="<<std::hex<<ready.endpoint<<" dependency="<<ready.dependencyStatus<<'\n';
 assert(ready&&ready.continuation==0x5633f&&!allocation_probe::allocations&&!external&&!probe.count&&!globals.reset.count);
 assert(result.packets==1&&result.latestMidi.controlCalls==1&&queued.transmitControl==0x42&&writes->latest(descriptor)==0x400000);
 assert(ready.serialCallerStack.size==3&&ready.serialCallerStack.top[0]==0x5384d&&ready.serialCallerStack.top[1]==0x1ef2&&result.latestMidi.handlerEntryStack.top[2]==0x53846);
 setupGlobals();missing=*virion::ti2::canonical_bus::key(c::Space::y,0xb11);const auto before=queued;result.packets=777;auto rejected=run();assert(!rejected&&rejected.status==z::Status::globalFrameRejected&&rejected.endpoint==0x25d&&same(queued,before)&&!writes->size()&&!external&&!probe.count&&!globals.reset.count&&result.packets==777);
 setupGlobals();missingCode=true;const auto beforeCode=queued;result.packets=777;rejected=run();assert(!rejected&&rejected.status==z::Status::sourceClockRejected&&same(queued,beforeCode)&&!writes->size()&&!external&&!probe.count&&result.packets==777);
 setupGlobals();const auto beforeBudget=queued;result.packets=777;rejected=run({0,4096,4096});assert(!rejected&&rejected.status==z::Status::sourceClockRejected&&same(queued,beforeBudget)&&!writes->size()&&!external&&!probe.count&&result.packets==777);
 std::cout<<"PASS native MIDI-aware pre-serial frame, actual53846/5384D stacks, explicit C2, complete prefix/global/policy/result rollback and zero allocations; original comparison remains separate\n";
}

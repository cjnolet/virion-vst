#include "virion/ti2_canonical_midi_router.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace r=virion::ti2::midi_router;namespace w=virion::ti2::wave_cache;
struct Probe {
 unsigned calls=0,lastEntry=0,lastPart=0;bool reject=false,redirect=false,invalid=false;
 template<class Read>bool operator()(unsigned entry,r::State& s,const Read& read,r::Journal& pending)noexcept {
  ++calls;lastEntry=entry;lastPart=s.registers.r[1];
  const auto marker=read(r::Space::x,0x482bb);if(!marker||*marker!=s.registers.y1)return false;
  if(redirect&&!pending.stage(0x482c5,0x48479))return false;
  if(invalid)s.registers.r[0]=0x1000000;
  if(!pending.stage(0x48000,int(calls)))return false;return !reject;
 }
};
int main(){
 std::map<unsigned,int> memory;
 const auto set=[&](r::Space s,unsigned at,int value){memory[w::key(s,at)]=value;};
 const auto read=[&](r::Space s,unsigned at)->std::optional<int>{const auto found=memory.find(w::key(s,at));return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 set(r::Space::y,0x48468,0xc40);set(r::Space::y,0x48467,1);set(r::Space::y,0x48466,0x20000);set(r::Space::x,0xd56,0x10000);set(r::Space::x,0x48353,0);set(r::Space::x,0x480c9,0x10000);set(r::Space::x,0x29,0x4ca7e);
 r::State initial;initial.registers.m.fill(0xffffff);initial.registers.b=-r::I(0x500000)*r::unit;initial.registers.y0=0x7f0000;initial.registers.y1=0x400000;initial.transmitControl=0x40;
 auto state=initial;Probe probe;r::Journal journal;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(r::process(state,read,journal,probe,0)==r::Status::applied);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 assert(!probe.calls&&state.transmitControl==0x42&&journal.latest(0x29)==0x4c802);
 assert(journal.latest(0x4ca7e)==0x1b0000&&journal.latest(0x4ca7f)==-0x4e0000&&journal.latest(0x4c800)==0x400000&&journal.latest(0x4c801)==0x7f0000);
 // Forwarded mode/channel words use the same pending epoch, not a base image.
 state=initial;journal.clear();assert(journal.stage(0x48466,0x50000));assert(r::process(state,read,journal,probe,0)==r::Status::applied&&journal.latest(0x4ca7f)==-0x4b0000);
 set(r::Space::y,0x16,1);set(r::Space::x,0x54fa1,0x55000);set(r::Space::y,0x482cd,0x53379);set(r::Space::x,0x48469,0xc40);
 set(r::Space::x,1,0);set(r::Space::x,0x54131,0x71000);set(r::Space::x,0x54133,0);set(r::Space::x,0x71001,0);set(r::Space::x,0x71002,2);set(r::Space::x,0x7103e,0xc40);set(r::Space::x,0xd66,0x71000);
 set(r::Space::x,0x48353,1);state=initial;journal.clear();probe={};probe.reject=true;
 assert(r::process(state,read,journal,probe,64)==r::Status::downstreamRejected&&!probe.calls&&!journal.size()&&state.transmitControl==0x40&&state.registers.b==initial.registers.b);
 probe.reject=false;assert(r::process(state,read,journal,probe,64)==r::Status::applied&&probe.calls==2&&probe.lastEntry==0x53379);
 auto missing=initial;missing.transmitControl.reset();r::Journal failed;const auto prior=probe.calls;assert(r::process(missing,read,failed,probe,0)==r::Status::missingWord&&!failed.size()&&probe.calls==prior);
 state=initial;state.registers.b++;assert(r::process(state,read,failed,probe,0)==r::Status::invalidInput);
 state=initial;state.registers.m[1]=63;assert(r::process(state,read,failed,probe,0)==r::Status::unsupportedAddressing);
 set(r::Space::y,0x48467,0);set(r::Space::x,0x48354,1);set(r::Space::x,0x48355,0);
 set(r::Space::y,0x482cb,0x53379); // status90 -> actual handler slot9
 for(unsigned i=0;i<16;++i){set(r::Space::x,0x48469+i,0xc40);}
 set(r::Space::x,0xd53,0);set(r::Space::y,0xd53,1);
 initial.registers.b=-r::I(0x700000)*r::unit;initial.registers.y1=0x3c0000;
 state=initial;probe={};journal.clear();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(r::process(state,read,journal,probe,16)==r::Status::applied);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&probe.calls==16&&probe.lastEntry==0x53379&&probe.lastPart==0xc40);
 assert(journal.latest(0x482bb)==0x3c0000&&journal.latest(0x482bc)==0x7f0000&&journal.latest(0x482c5)==0x48479);
 state=initial;probe={};failed.clear();assert(r::process(state,read,failed,probe,15)==r::Status::budgetExceeded&&!failed.size()&&!probe.calls&&state.registers.b==initial.registers.b);
 probe.redirect=true;assert(r::process(state,read,failed,probe,1)==r::Status::applied&&probe.calls==1&&failed.latest(0x482c5)==0x48479);
 state=initial;probe={};probe.invalid=true;failed.clear();assert(r::process(state,read,failed,probe,16)==r::Status::invalidInput&&!failed.size()&&!probe.calls);
 state=initial;probe={};failed.clear();while(failed.size()<failed.capacity()-4)assert(failed.stage(0x70000,7));const auto count=failed.size();assert(r::process(state,read,failed,probe,16)==r::Status::capacity&&failed.size()==count&&!probe.calls);
 set(r::Space::x,0x54f9f,0x55000);
 // The actual5231D entry initializes its own complete scan budget and is atomic.
 state=initial;probe={};failed.clear();
 assert(r::process(r::Entry::mirror5231D,state,read,failed,probe,0)==r::Status::budgetExceeded&&state.registers.b==initial.registers.b&&!failed.size()&&!probe.calls);
 state=initial;probe={};failed.clear();
 assert(r::process(r::Entry(0),state,read,failed,probe,16)==r::Status::invalidInput&&!failed.size()&&!probe.calls);
 auto copy=journal;assert(copy.stage(0x482bb,17)&&journal.latest(0x482bb)==0x3c0000);
 std::cout<<"PASS canonical52CAD actual channel/status, protocol wrap, retained dispatch, provisional callback words, redirect, rollback, budget/context guards, copies and zero allocations; downstream callbacks are explicit probes\n";
}

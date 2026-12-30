#include "virion/ti2_lfo_clock_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace lo=virion::ti2::lfo_clock_owner;namespace lc=virion::ti2::lfo_clock;
namespace lw=virion::ti2::lfo_words;namespace so=virion::ti2::source_owner;
int main(){
 lo::pc::PartSnapshot part;part.originalR1=0x74040;
 lw::Resources resources;resources.exponential.fill(0x1000);
 for(unsigned i=0;i<3;++i){const auto at=unsigned(lo::base(i)+0x40);
  part.x[at]=0x4000;part.x[at+1]=0x4f51a;part.x[at+3]=2;part.x[at+4]=0x10000;
  part.x[at+5]=0x400000;part.x[at+6]=0x200000;part.x[at+7]=123;
  part.y[at]=0x400000;part.y[at+3]=3;part.y[at+7]=456;
 }
 part.y[0x40-0x28]=0x1000;part.x[0x40-0x28]=0x10000;
 auto p=lo::pc::sourcePart(part,{});assert(p);
 auto initial=lo::initializationInputs(part,{1,1,0x3c0000,0,0});assert(initial);
 so::State physical,peer;peer.lfos[0].rateBasis=42;
 auto shared=lo::sharedInitialization(part,&peer);assert(shared);
 assert(!so::initializeLfos(physical,*p,*initial,resources));
 assert(so::initializeLfos(physical,*p,*initial,resources,&*shared));
 assert(peer.lfos[0].rateBasis==42&&peer.lfos[0].phase==0x201000);
 assert(physical.lfos[0].rateBasis==0x80000&&physical.lfos[0].phase==0x200000);
 assert(physical.lfos[2].unusedY0==-0x100000);
 assert(so::initializeEnvelopes(physical,*p,1));
 so::ControlOwner controlOwner;
 virion::ti2::EnvelopeTables envelope;envelope.hasVelocityGuard=true;
 virion::ti2::voice_control::PanModulationTable pan;
 const virion::ti2::voice_control::RawControls raw{0x400000,0,0x400000,0x400000,0,0};
 assert(controlOwner.initialize({},*p,raw,100,envelope,pan,*initial,resources,1,&*shared));
 virion::ti2::voice_work::Saved saved;saved.at(0x1f86)=0x7fffff;
 const auto before=physical;const auto oldPeer=peer;
 p->lfos[2].waveform=0x101;
 assert(!so::initializeLfos(physical,*p,*initial,resources,&*shared));
 assert(physical.lfos[0].phase==before.lfos[0].phase&&peer.lfos[0].phase==oldPeer.lfos[0].phase);
 p->lfos[2].waveform=0x4f51a;
 auto clocks=lo::clockInputs(part,{0x3e8000,0xc00});assert(clocks);
 assert(!so::service(physical,*p,2,resources));
 assert(so::service(physical,*p,2,resources,&*clocks));
 const auto prior=physical;p->lfos[2].clock=0x800000;
 assert(!so::service(physical,*p,2,resources,&*clocks));
 assert(physical.lfos[0].phase==prior.lfos[0].phase&&physical.envelopes[0].envelope.level48==prior.envelopes[0].envelope.level48);
 p->lfos[2].clock=3;
 lo::SharedGlobals globals;globals.originalX0=part.originalR1;globals.activePartY48468=0xc00;
 globals.service={0x3e8000,0xc00};globals.countdown={0x50000,1,0,0,0};
 assert(lo::serviceShared(part,globals,2,resources)==lo::SharedStatus::skipped);
 globals.activePartY48468=std::int32_t(part.originalR1);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned tick=0;tick<1024;++tick){
  assert(lo::serviceShared(part,globals,2,resources)==lo::SharedStatus::applied);
  clocks=lo::clockInputs(part,globals.service);assert(clocks);
  assert(so::service(physical,*p,2,resources,&*clocks));
  const auto visit=controlOwner.visit(2,saved,0,1,resources,&*clocks);assert(visit);
  assert(visit->gain.amplitudeSource==visit->sources.amplitude());
  assert(visit->gain.panModSource==visit->sources.lfo2()&&visit->gain.fade==saved.fade());
 }
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 const auto oldPart=part;const auto oldGlobals=globals;part.x[unsigned(lo::base(2)+0x41)]=0x101;
 const auto invalidPart=part;
 assert(lo::serviceShared(part,globals,2,resources)==lo::SharedStatus::unavailable);
 assert(part.x==invalidPart.x&&part.y==invalidPart.y&&globals.cache55FE0==oldGlobals.cache55FE0);
 part=oldPart;globals.originalX0=part.originalR1+1;
 assert(lo::serviceShared(part,globals,2,resources)==lo::SharedStatus::unavailable);
 // Bit23 is accepted by the original word descriptor; MOVE to Y preserves
 // its signed24 representation, including after ordinary unshared init.
 lw::State edge;lw::Descriptor d{0x1000,0x4f51a,0,0x400000,0x800000,0};
 lw::Initialization c;
 assert(lw::initializeUnshared(edge,d,c,resources)&&edge.phaseHistory==-0x800000);
 d.flags=0;c.initialPhase=123;c.priorPhase=456;
 c.partMode=0x10000;assert(lw::initializeUnshared(edge,d,c,resources)&&edge.phase==123);
 c.partMode=0x10001;assert(lw::initializeUnshared(edge,d,c,resources)&&edge.phase==456);
 c.voiceControl=1;c.partMode=0x20000;
 assert(lc::initialize(edge,d,c,resources,{&peer.lfos[0],0})&&edge.phase==123);
 c.partMode=0x20001;
 assert(lc::initialize(edge,d,c,resources,{&peer.lfos[0],0})&&edge.phase==456);
 std::cout<<"PASS clock/shared init, canonical owner projections, atomic rejection, legacy signed24 flag store and no allocation\n";
}

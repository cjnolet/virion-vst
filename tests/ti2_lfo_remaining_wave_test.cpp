#include "virion/ti2_lfo_clock_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
namespace lw=virion::ti2::lfo_words;
namespace lc=virion::ti2::lfo_clock;
namespace so=virion::ti2::source_owner;
namespace lo=virion::ti2::lfo_clock_owner;
int main(){
 lw::Resources resources;resources.extended=true;
 resources.customWords.assign(0x53be,0x400000);
 for(auto& row:resources.customRecords)row={0x1000,0x400};
 resources.inverse.fill(0x400000);resources.exponential.fill(0x100);
 lw::State state{0x400000,17,0x7fffff,0,0x700000,0x200001};
 lw::Descriptor d{0x400000,0x4f549,0,0x400000,0,0};
 lw::SourceContext input{-0x300001};
 const auto original=state;
 assert(!lw::service(state,d,0,&resources));
 assert(state.phase==original.phase&&state.randomHistory==original.randomHistory);
 auto result=lw::service(state,d,0,&resources,&input);assert(result);
 assert(state.phase==-0x7e0001&&state.waveHistory==state.phase);
 assert(state.randomHistory==input.noise4C000&&state.phaseHistory==0);
 assert(result->bipolar==-0x180001&&result->unipolar==result->bipolar);
 // A retained near-negative history suppresses a second sample at extension.
 state=original;state.waveHistory=-0x780000;
 result=lw::service(state,d,0,&resources,&input);assert(result);
 assert(state.randomHistory==original.randomHistory&&result->bipolar==0x100000);
 // Ordinary service tracks the actual phase even without taking a new sample.
 d.rate=0;state.phase=123;
 result=lw::service(state,d,0,&resources,&input);assert(result&&state.waveHistory==123);
 // Envelope branch explicitly clears the crossing status.
 state=original;d.rate=0x400000;d.flags=0x20000;
 result=lw::service(state,d,7,&resources,&input);assert(result);
 assert(state.phase==0x7fffff&&state.randomHistory==original.randomHistory);
 // Smooth random retains its interpolator slope history until a new crossing.
 d.flags=0;d.rate=0;d.waveform=0x4f55c;
 state={0x400000,17,0,123,-0x200000,0x200000};
 result=lw::service(state,d,0,&resources,&input);assert(result);
 assert(result->bipolar==0&&result->unipolar==0&&state.phaseHistory==123);
 state={0x400000,17,0x7fffff,0,0,0x200000};d.rate=0x400000;input.noise4C000=-0x400000;
 result=lw::service(state,d,0,&resources,&input);assert(result);
 assert(result->bipolar==0x200000&&state.waveHistory==0x200000&&state.randomHistory==-0x200000);
 assert(state.phaseHistory==0);
 // Neutral saw is the original descending half-amplitude ramp.
 d.rate=0;d.waveform=0x4f4eb;state.phase=0x200000;
 result=lw::service(state,d,0,&resources);assert(result&&result->bipolar==-0x100000&&result->unipolar==0x300000);
 // The custom callback indexes its private atlas, then halves the actual word.
 d.waveform=0x4f579;d.flags=63;
 result=lw::service(state,d,0,&resources);assert(result&&result->bipolar==0x200000&&result->unipolar==0x600000);
 const auto before=state;d.flags=64;
 assert(!lw::service(state,d,0,&resources)&&state.phase==before.phase&&state.phaseHistory==before.phaseHistory);
 d.flags=0;resources.customWords.clear();
 assert(!lw::service(state,d,0,&resources)&&state.phase==before.phase);
 resources.customWords.assign(0x53be,0x400000);
 // Initialization must use the real note Y1 bit5, not a made-up crossing.
 lw::Initialization init;init.initialPhase=123;init.initialWaveHistory=0x700000;
 init.initialRandomHistory=0x300000;init.noteSource=0x3c0020;
 d.waveform=0x4f549;
 assert(!lw::initializeUnshared(state,d,init,resources));
 assert(lw::initializeUnshared(state,d,init,resources,&input));
 assert(state.waveHistory==123&&state.randomHistory==input.noise4C000);
 init.noteSource=0x3c0000;
 assert(lw::initializeUnshared(state,d,init,resources,&input));
 assert(state.randomHistory==0x300000);
 // Clock retrigger passes bit5, but the following P30F clears phaseHistory.
 state=original;d.clock=3;lc::DescriptorState countdown{0,0};
 lc::ServiceInput actual{0x3e8000,0xc00,input};
 result=lc::service(state,d,countdown,actual,0,resources);assert(result);
 assert(state.phase==-0x800000&&state.randomHistory==input.noise4C000&&state.phaseHistory==0);
 // Shared initialization rolls back peer and physical state on a late lane.
 so::Part part;part.originalR1=0x74040;
 for(unsigned i=0;i<4;++i)part.envelopes[i].partR1=part.originalR1+6*i;
 for(auto& lane:part.lfos)lane={0x1000,0x4f51a,0,0x400000,0,0};
 part.lfos[2].waveform=0x4f549;
 so::State physical,peer;so::SharedInitialization shared{&peer,123};
 std::array<lw::Initialization,3> inputs{};
 for(auto& c:inputs){c.voiceControl=1;c.initialPhase=0x200000;}
 assert(!so::initializeLfos(physical,part,inputs,resources,&shared));
 assert(physical.lfos[0].phase==0&&peer.lfos[0].phase==0);
 assert(so::initializeLfos(physical,part,inputs,resources,&shared,&input));
 assert(peer.lfos[0].phase==0x20007b&&physical.lfos[2].waveHistory==0x200000);
 // Every processing/initialization branch stays allocation-free after loading.
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<4096;++i){
  d.waveform=std::array<unsigned,4>{{0x4f4eb,0x4f549,0x4f55c,0x4f579}}[i%4];
  d.flags=i%64;d.clock=0;d.contour=0x400000;d.rate=0x10000;
  assert(lw::service(state,d,i%8,&resources,&input));
  d.clock=1;assert(lc::service(state,d,countdown,actual,i%8,resources));
  assert(lc::initialize(state,d,init,resources,{},&input));
 }
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 state={-0x800000,0,-0x800000,-0x800000,0,0};
 d={0x7fffff,0x4f51a,0,0x400000,0x20000,0};
 assert(lw::service(state,d,7)&&state.phase==0x7fffff);
 // Version3 remains readable but cannot silently admit an absent atlas.
 std::ostringstream encoded;encoded<<"VirionLfoWords 3\n";
 for(unsigned i=0;i<129+110;++i)encoded<<"0\n";
 std::istringstream legacy(encoded.str());lw::Resources loaded;
 assert(lw::loadResources(legacy,loaded)&&!loaded.extended);
 d.clock=0;d.waveform=0x4f579;assert(!lw::service(state,d,0,&loaded));
 std::istringstream malformed("VirionLfoWords 4\n");
 assert(!lw::loadResources(malformed,resources)&&resources.extended&&resources.customWords.size()==0x53be);
 std::cout<<"PASS remaining LFO waveforms, actual noise context, initializer/clock status, atlas/legacy guards, rollback and no allocation\n";
}

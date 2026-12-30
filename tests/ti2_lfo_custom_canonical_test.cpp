#include "virion/ti2_canonical_source_voice_init.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_source_init;
namespace l=virion::ti2::lfo_words;
int main() {
 bool missing=false;
 const auto read=[&](c::Space space,unsigned at)->std::optional<c::Word>{
  if(space==c::Space::y&&at==0x50002)return 0x300000;
  if(space==c::Space::y&&at==0x50003)return 0;
  if(space==c::Space::x&&at==0x70000)return 0x200000;
  if(space==c::Space::x&&at==0x70001&&!missing)return -0x400000;
  if(space==c::Space::x&&at==0x70002)return 0x100000;
  return {};
 };
 c::Journal writes;c::detail::IO<decltype(read)> io{read,writes};
 c::detail::LfoResources<decltype(io)> resources(io,0x71169);
 l::Descriptor d;d.waveform=0x4f579;d.flags=0x8000;d.contour=0x400000;
 l::State state;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto first=l::dispatchWith(state,d,0,0,123,&resources);
 allocation_probe::trackAllocations=false;
 assert(!allocation_probe::allocations&&first&&first->bipolar==0x100000&&state.phaseHistory==123);
 assert(writes.size()==0);
 // Provisional sample and descriptor words are read in the same epoch.
 assert(writes.stage(virion::ti2::wave_cache::key(c::Space::x,0x70000),-0x200000));
 const auto changed=l::dispatchWith(state,d,0,0,456,&resources);
 assert(changed&&changed->bipolar==-0x100000&&state.phaseHistory==456);
 assert(*read(c::Space::x,0x70000)==0x200000);
 auto copied=writes;
 assert(copied.stage(virion::ti2::wave_cache::key(c::Space::y,0x50002),0x300010));
 c::detail::IO<decltype(read)> secondIO{read,copied};
 c::detail::LfoResources<decltype(secondIO)> secondResources(secondIO,0x71169);
 const auto second=l::dispatchWith(state,d,0,0,789,&secondResources);
 assert(second&&second->bipolar==-0x200000&&second->bipolar!=changed->bipolar);
 assert(writes.size()==1&&copied.size()==2);
 missing=true;const auto saved=state.phaseHistory;const auto count=writes.size();
 assert(!l::dispatchWith(state,d,0,0,999,&resources));
 assert(state.phaseHistory==saved&&io.status==c::Status::missingWord&&writes.size()==count);
 // Frozen decoded resources stay bounded; no padding or synthetic records.
 l::Resources frozen;frozen.extended=true;frozen.customWords.resize(0x53be);
 assert(!l::dispatchWith(state,d,0,0,999,&frozen));
 std::cout<<"PASS canonical custom LFO: live descriptors/samples, pending reads, copies, missing-word rejection, zero allocations\n";
}

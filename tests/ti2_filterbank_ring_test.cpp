#include "virion/ti2_filterbank_ring.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace r=virion::ti2_filterbank::ring;
static r::Resources fixture() {
 r::Resources t;t.limit=8388607;t.carrier=4194304;t.mixLow=4194304;t.mixHigh=5931642;t.zeroDecay=512;t.rateWords={1,2};
 for(unsigned i=0;i<33;++i)t.frequency[i]=int(i)*8192;
 for(unsigned i=0;i<65;++i)t.exponential[i]=4194304+int(i)*32768;
 for(unsigned i=0;i<34;++i)t.mix[i]=int(std::min(i,32u))*200000;
 for(unsigned i=0;i<1025;++i)t.wave[i]=i<512?int(i)*2048-524288:1572864-int(i)*2048;
 return t;
}
int main(int argc,char**argv) {
 auto resources=fixture();
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto t=r::Resources::parse(b.data(),b.size());assert(t);resources=*t;assert(!r::Resources::parse(b.data(),b.size()-1));b.push_back(0);assert(!r::Resources::parse(b.data(),b.size()));b.pop_back();b[4]^=1;assert(!r::Resources::parse(b.data(),b.size()));}
 assert(resources.valid());
 virion::ti2_filterbank::StoredControls raw{65536,0,0x600000,0x400000,0,0,0};
 const auto baseline=r::controls(resources,raw,resources.rateWords[1]);assert(baseline);
 auto ignored=raw;ignored.shapeLeft=0x7fffffff;ignored.shapeRight=-2147483647;ignored.slope=-2147483647;
 const auto equal=r::controls(resources,ignored,resources.rateWords[1]);assert(equal&&equal->phaseRate==baseline->phaseRate&&equal->dry==baseline->dry);
 for(auto* axis:{&raw.mix,&raw.frequency,&raw.resonance}){const auto saved=*axis;*axis=0x800000;assert(!r::controls(resources,raw,resources.rateWords[1]));*axis=saved;}
 r::Graph graph;assert(graph.construct());r::Context context{1,12345,-34567};const r::Layout layout{{true,false}};
 assert(graph.begin(resources,raw,resources.rateWords[1],64,6,context,layout)&&graph.skipped());
 assert(!graph.construct()&&!graph.begin(resources,raw,resources.rateWords[1],64,6,context,layout));
 for(unsigned i=0;i<64;++i){const auto out=graph.step(resources,{3,4},{7,8});assert(out&&(*out)[0]==3&&(*out)[1]==8);}
 assert(!graph.active()&&graph.phase()==-0x600000);
 raw.mix=0x7fffff;
 const auto frozen=context;auto invalid=context;invalid.randomY4B=0x800000;
 assert(!graph.begin(resources,raw,resources.rateWords[1],64,6,invalid,layout)&&graph.phase()==-0x600000);
 assert(context.randomY4A==frozen.randomY4A);
 assert(graph.begin(resources,raw,resources.rateWords[1],64,6,context,layout)&&!graph.skipped());
 const auto position=graph.dryHistory()[0].previousTarget;
 assert(!graph.step(resources,{1,0x800000},{7,8})&&graph.dryHistory()[0].previousTarget==position);
 for(unsigned i=0;i<64;++i)assert(graph.step(resources,{123456,-98765},{7,8}));
 raw.mix=0;assert(graph.begin(resources,raw,resources.rateWords[1],64,6,context,layout)&&!graph.skipped());for(unsigned i=0;i<64;++i)assert(graph.step(resources,{1,2},{3,4}));
 const auto heldPhase=graph.phase(),heldA=context.randomY4A,heldB=context.randomY4B;
 assert(graph.begin(resources,raw,resources.rateWords[1],64,6,context,layout)&&graph.skipped());for(unsigned i=0;i<64;++i)assert(graph.step(resources,{1,2},{3,4}));
 assert(graph.phase()==heldPhase&&context.randomY4A==heldA&&context.randomY4B==heldB);
 // P5AF90 first MPYR rounds before ASL1; later MPY retains its fraction.
 virion::ti2::character::GainHistory h;virion::ti2::character::GainVector gain;
 assert(gain.begin(4194304,h,4,2,false));assert(*gain.stepShifted(1,1)==0);assert(*gain.stepShifted(1,1)==1);
 assert(*gain.stepShifted(1,1)==1&&*gain.stepShifted(1,1)==1);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned test=0;test<1024;++test) {
  raw.mix=test%5?int((test*113179u)&0x7fffff):0;raw.frequency=int((test*333331u)&0x7fffff);raw.resonance=int((test*281771u)&0x7fffff);
  context.stamp54146=int(test/16);assert(graph.begin(resources,raw,resources.rateWords[test%2],64,6,context,layout));
  for(unsigned i=0;i<64;++i)assert(graph.step(resources,{int(i)*7919-200000,300000-int(i)*2311},{17,-19}));
 }
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS Ring1 controls/resources, retained guard/shared phase, dry first-word rounding, alias outputs, rollback and zero allocations\n";
}

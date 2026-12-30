#include "virion/ti2_filterbank_vowel.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <vector>
namespace v=virion::ti2_filterbank::vowel;
static v::Resources tables() {
 v::Resources r;r.denominator.resonance.fill(-0x100000);r.denominator.frequency.fill(0x200000);r.denominator.rateWords={1,2};
 r.formant[0].fill(0x200000);r.formant[1].fill(0x400000);r.attenuation.fill(0x10000);
 for(unsigned i=0;i<34;++i)r.mix[i]=int(std::min(i,32u)*0x3ffffu);
 r.resonanceScale=0x20000;r.slopeGain=0x7fffff;r.slopeScale=0x200000;r.weightScale=0x100000;r.shapeGain=0x400000;r.mixGain=0x7fffff;
 return r;
}
int main(int argc,char** argv) {
 auto r=tables();assert(r.valid());
 if(argc==2) {
  std::ifstream input(argv[1],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)),{});
  const auto loaded=v::Resources::parse(bytes.data(),bytes.size());assert(loaded);r=*loaded;
  assert(!v::Resources::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!v::Resources::parse(bytes.data(),bytes.size()));bytes.pop_back();
  bytes[0]^=1;assert(!v::Resources::parse(bytes.data(),bytes.size()));
 }
 assert(!v::Resources::parse(nullptr,v::Resources::byteSize));
 virion::ti2::character::GainHistory gainHistory{0x400000};virion::ti2::character::GainVector gain;
 assert(gain.begin(0x400000,gainHistory,2,1,false));
 assert(gain.stepAdd(1,1)==2&&gain.stepAdd(-1,1)==0);
 const auto rate=r.denominator.rateWords[1];auto raw=*virion::ti2_filterbank::storedControls({3,64,64,64,64,64,64});
 const auto c=v::controls(r,raw,rate);assert(c);
 auto null=raw;null.shapeLeft=-8388608;null.shapeRight=8388607;
 const auto nc=v::controls(r,null,rate);assert(nc);
 for(unsigned i=0;i<4;++i)assert(c->coefficients[i].b0==nc->coefficients[i].b0&&c->coefficients[i].f1==nc->coefficients[i].f1);
 for(auto& axis:{&raw.mix,&raw.frequency,&raw.resonance,&raw.slope}) {*axis=0x7fffff;assert(v::controls(r,raw,rate));*axis=0x400000;}
 raw.type=4*65536;assert(!v::controls(r,raw,rate));raw.type=3*65536;
 v::Graph graph;assert(!graph.begin(*c,64,6,{}));assert(graph.construct());assert(graph.begin(*c,64,6,{}));
 assert(!graph.construct()&&!graph.begin(*c,64,6,{}));
 const auto original=graph;assert(!graph.step({1,8388608}));auto expected=original;assert(graph.step({1,2})==expected.step({1,2}));
 for(unsigned i=1;i<64;++i)assert(graph.step({int(i),-int(i)}));assert(!graph.step({1,2}));
 const auto saved=graph;auto bad=*c;bad.coefficients[3].f2=8388608;assert(!graph.begin(bad,64,6,{}));
 auto reference=saved;assert(graph.begin(*c,64,6,{})&&reference.begin(*c,64,6,{}));
 for(unsigned i=0;i<64;++i)assert(graph.step({12345,-67890})==reference.step({12345,-67890}));
 assert(!graph.begin(*c,0,6,{})&&!graph.begin(*c,129,6,{})&&!graph.begin(*c,63,6,{}));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned vector=0;vector<1024;++vector) {
  raw.mix=int((vector*871u)&0x7fffff);raw.frequency=int((vector*65537u)&0x7fffff);raw.resonance=int((vector*991u)&0x7fffff);raw.slope=int((vector*2017u)&0x7fffff);
  const auto control=v::controls(r,raw,rate);assert(control&&graph.begin(*control,64,6,{{bool(vector&1),bool(vector&2)}}));
  for(unsigned i=0;i<64;++i)assert(graph.step({int((i*371u+vector*19u)&0x7fffff),-int((i*751u+vector*11u)&0x7fffff)}));
 }
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS Vowel resources, full-range controls, ignored shapes, lifecycle/rollback and zero allocations\n";
}

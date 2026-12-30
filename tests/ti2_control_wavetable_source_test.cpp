#include "virion/ti2_wavetable_word_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
namespace w=virion::ti2::wavetable_word;
namespace pc=virion::ti2::part_control;
static bool same(w::State a,w::State b){return a.initialize==b.initialize&&a.phase==b.phase&&a.previousAmount==b.previousAmount;}
static virion::ti2::WaveLibrary fixture(){
 virion::ti2::WaveLibrary waves;for(unsigned i=0;i<33;++i)waves.indexSharpness[i]=32768+int(i)*10000;
 auto& wave=waves.waves[2];wave.frames=3;wave.stride=16;wave.resample=true;wave.bands={{1000,2,2,true},{0x7fffff,1,2,true}};wave.samples.resize(40);for(unsigned i=0;i<40;++i)wave.samples[i]=int((i*11717)%0x3fffff)-0x1fffff;return waves;
}
int main(int argc,char** argv){
 auto library=fixture();std::array<w::Word,65> exponential{};for(unsigned i=0;i<65;++i)exponential[i]=0x400000+int(i)*65535;
 if(argc==3){std::ifstream input(argv[1]);assert(virion::ti2::loadWaveLibrary(input,library));std::ifstream bytes(argv[2],std::ios::binary);const std::vector<unsigned char> data{std::istreambuf_iterator<char>(bytes),{}};const auto control=w::ControlResources::parse(data.data(),data.size());assert(control);exponential=control->exponential;assert(control->sharpnessScale==32);assert(!w::ControlResources::parse(data.data(),data.size()-1));auto corrupt=data;corrupt[4]=99;assert(!w::ControlResources::parse(corrupt.data(),corrupt.size()));}else assert(argc==1);
 assert(!w::ControlResources::parse(nullptr,0));
 const auto r=w::Resources::bind(library,exponential,32);assert(r&&r->valid());auto badLibrary=fixture();badLibrary.waves[2].bands[0].scale=0;assert(!w::Resources::bind(badLibrary,exponential,32));
 std::array<w::Word,512> input{},output{},copyOutput{};for(unsigned i=0;i<512;++i)input[i]=int(i)*313-10000;
 w::Visit visit;visit.identity=2;visit.frames=64;visit.decodedSampleBase=0x80000;visit.actualPhaseTail=std::array<w::Word,2>{{-12345,67891}};visit.pitch=-0x280000;visit.position=0x371289;visit.sharpness=0x398718;visit.rateY43=0x18b4ec;visit.unityY17=0x7fffff;visit.rateScaleY59219=65536;
 std::array<w::Word,2> random{{-7123,998123}};w::Word flags=-778;w::Result result;w::Shared scratch;virion::ti2::primary_word::Globals globals;virion::ti2::primary_control::Scratch primaryScratch;
 w::Graph graph;assert(graph.process(*r,visit,input,random,flags,scratch,globals,primaryScratch,output,result)==w::Status::uninitialized);assert(!graph.construct(1));assert(graph.construct(2));assert(graph.state().initialize==0x10000&&graph.state().phase==0&&graph.state().previousAmount==-8388608);
 auto untouched=graph.state();auto beforeRandom=random;auto beforeFlags=flags;output.fill(88);auto invalid=visit;invalid.identity=100;assert(graph.process(*r,invalid,input,random,flags,scratch,globals,primaryScratch,output,result)==w::Status::missingResource);assert(same(untouched,graph.state())&&random==beforeRandom&&flags==beforeFlags&&output[0]==88);
 invalid=visit;invalid.frames=63;assert(graph.process(*r,invalid,input,random,flags,scratch,globals,primaryScratch,output,result)==w::Status::invalidInput);invalid=visit;invalid.unityY17=0x800000;assert(graph.process(*r,invalid,input,random,flags,scratch,globals,primaryScratch,output,result)==w::Status::invalidInput);assert(same(untouched,graph.state())&&random==beforeRandom);
 w::Graph copied=graph;auto copyRandom=random;auto copyFlags=flags;auto copyScratch=scratch;auto copyGlobals=globals;auto copyPrimaryScratch=primaryScratch;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned test=0;test<1024;++test){
  visit.frames=2u<<(test%9);visit.fmMode=std::array<int,7>{{0,1,2,65536,131072,3,-1}}[test%7];visit.fmAmount=test%11?int(test)*3001:0;visit.phaseControl=test%5?-0x800000:0;visit.cacheServiceY545FD=test%2;
  visit.position=int(test%128)*65535;visit.sharpness=int((test*3)%128)*65535;output.fill(99);copyOutput.fill(99);
  assert(graph.process(*r,visit,input,random,flags,scratch,globals,primaryScratch,output,result)==w::Status::applied);assert(copied.process(*r,visit,input,copyRandom,copyFlags,copyScratch,copyGlobals,copyPrimaryScratch,copyOutput,result)==w::Status::applied);assert(output==copyOutput&&random==copyRandom&&flags==copyFlags&&same(graph.state(),copied.state()));for(unsigned i=visit.frames;i<512;++i)assert(output[i]==99);
 }
 auto inplace=graph;auto inPlaceRandom=random;auto inPlaceFlags=flags;auto inPlaceScratch=scratch;auto inPlaceGlobals=globals;auto inPlacePrimaryScratch=primaryScratch;auto inplaceWords=input;assert(graph.process(*r,visit,input,random,flags,scratch,globals,primaryScratch,output,result)==w::Status::applied);assert(inplace.process(*r,visit,inplaceWords,inPlaceRandom,inPlaceFlags,inPlaceScratch,inPlaceGlobals,inPlacePrimaryScratch,inplaceWords,result)==w::Status::applied);for(unsigned i=0;i<visit.frames;++i)assert(inplaceWords[i]==output[i]);
 // Both retained graphs consume the caller's same executing-DSP RNG, rather
 // than manufacturing one per source. Duplicating the complete owner pair is
 // deterministic and does not alias either graph's private histories.
 w::Graph first,second,referenceFirst,referenceSecond;assert(first.construct(2)&&second.construct(2)&&referenceFirst.construct(2)&&referenceSecond.construct(2));auto shared=random,referenceShared=random;auto sharedFlags=flags,referenceFlags=flags;auto sharedScratch=scratch,referenceScratch=scratch;auto sharedGlobals=globals,referenceGlobals=globals;auto sharedPrimaryScratch=primaryScratch,referencePrimaryScratch=primaryScratch;visit.phaseControl=0;
 for(unsigned i=0;i<64;++i){auto& a=i%2?first:second;auto& b=i%2?referenceFirst:referenceSecond;assert(a.process(*r,visit,input,shared,sharedFlags,sharedScratch,sharedGlobals,sharedPrimaryScratch,output,result)==w::Status::applied);assert(b.process(*r,visit,input,referenceShared,referenceFlags,referenceScratch,referenceGlobals,referencePrimaryScratch,copyOutput,result)==w::Status::applied);assert(shared==referenceShared&&output==copyOutput&&same(a.state(),b.state()));}
 const auto keptRandom=shared;const auto keptFlags=sharedFlags;assert(first.construct(2));assert(shared==keptRandom&&sharedFlags==keptFlags);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 pc::PartSnapshot part;part.originalR1=0x70040;part.x[0x40+0x127]=part.y[0x40+0x127]=0x20000;virion::ti2::primary_control::Scratch descriptorScratch;const auto set=[&](unsigned at,int value){descriptorScratch.x566B2[at-0x566b2]=value;};set(0x566b5,127<<16);set(0x566bc,2<<16);set(0x566b2,123);set(0x566b9,456);set(0x566c3,0x20000);
 const w::Context context{64,123,0x7fffff,65536,0,0x80000,std::array<w::Word,2>{{0,0}}};auto lane0=w::bindVisit(part,descriptorScratch,0,context),lane1=w::bindVisit(part,descriptorScratch,1,context);assert(lane0&&lane1&&lane0->identity==99&&lane1->identity==2&&lane0->pitch==123&&lane1->pitch==456&&lane0->fmMode==0x20000);assert(!w::bindVisit(part,descriptorScratch,2,context));part.x[0x40+0x127]=0x30000;assert(!w::bindVisit(part,descriptorScratch,0,context));
 std::array<unsigned,13> ports{};for(unsigned i=0;i<13;++i)ports[i]=0x70000+i;const auto construction=w::constructPorts(ports,0x78000,0x78001,0x79000);assert(construction&&construction->phase[0]==0x10000&&construction->phase[1]==ports[11]&&construction->phase[6]==0x79000&&construction->sample[1]==ports[12]);ports[4]=0x1000000;assert(!w::constructPorts(ports,0,0,0));
 std::cout<<(argc==1?"Synthetic contract fixture; ":"Private decoded resource fixture; ")<<"PASS exact Wavetable source ownership, model2 descriptor ports, preserved tails, in-place/copy/reset, canonical RNG, invalid atomicity and zero processing allocations\n";
}

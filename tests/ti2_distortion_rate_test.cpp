#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace r=virion::ti2::distortion_rate_word;
namespace c=virion::ti2::distortion_classic_word;
namespace wo=virion::ti2::word_output;
static std::vector<unsigned char> read(const char* path){std::ifstream f(path,std::ios::binary);return {(std::istreambuf_iterator<char>(f)),{}};}
static wo::Resources resources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};return r;}
static wo::Setup setup(){wo::Setup s;s.sampleRate=48000;s.owner=71;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.highpass={4194304,0,0};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;}
static wo::Visit visit(){wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};v.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};v.owner=71;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=0x33ae;v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};return v;}
int main(int argc,char** argv){
 assert(argc==1||argc==5);
 std::optional<c::Resources> curves=distortion_native_fixture::legacy();std::optional<c::ControlResources> controls=distortion_native_fixture::controls();r::Resources resource;
 resource.oldBit.fill(0x400000);resource.oldRate.fill(0x400000);resource.rate.fill(0x400000);resource.rate[0]=32;resource.bit.fill(0x400000);resource.bit[0]=8;
 std::optional<virion::ti2::main_graph::Resources> plan;
 if(argc==5){auto a=read(argv[1]),b=read(argv[2]),d=read(argv[3]),e=read(argv[4]);const auto parsed=r::Resources::parse(a.data(),a.size());assert(parsed);resource=*parsed;controls=c::ControlResources::parse(b.data(),b.size());curves=c::Resources::parse(d.data(),d.size());plan=virion::ti2::main_graph::Resources::parse(e.data(),e.size());assert(controls&&curves&&plan);assert(!r::Resources::parse(a.data(),a.size()-1));a[0]^=1;assert(!r::Resources::parse(a.data(),a.size()));}
 assert(!r::Resources::parse(nullptr,0));assert(resource.valid());auto invalidResource=resource;invalidResource.rate[1]=0x800000;assert(!invalidResource.valid());
 assert(r::legacyOwner(0x45404,0,0)->selector==9);assert(r::legacyOwner(0x1453e4,0,0)->selector==1);
 auto res=resources();res.classicDistortion=wo::ClassicDistortionResources{*controls,*curves,std::nullopt,resource};
 wo::Stereo input{};for(unsigned i=0;i<64;++i){input[0][i]=int(i)*7777;input[1][i]=-int(i)*17171;}
 for(unsigned selector:{8u,9u,10u,11u,18u,19u}){
  auto s=setup();s.rateWord=controls->firstOrder.rateWords[1];s.graph.distortion=wo::Branch::present;s.graph.distortionSelector=selector;assert(wo::admit(res,s)==wo::Status::applied);
  auto missing=res;missing.classicDistortion->rate.reset();assert(wo::admit(missing,s)==wo::Status::missingResource);
  wo::Runtime runtime,baseline;wo::SingleOutputOwner owner,baseOwner;assert(runtime.construct(res,s)==wo::Status::applied);assert(owner.construct(res,s.single,{})==wo::Status::applied);auto off=s;off.graph.distortion=wo::Branch::absent;assert(baseline.construct(res,off)==wo::Status::applied);assert(baseOwner.construct(res,s.single,{})==wo::Status::applied);
  c::CommonLegacyState actual;actual.history={{{{131,219}},{{-310,527}}}};if(selector>=9&&selector<=11){auto unavailable=visit();r::GraphVisit rawUnavailable;rawUnavailable.rate=s.rateWord;rawUnavailable.legacySelector=selector;unavailable.rateDistortion=rawUnavailable;wo::Result unchanged;assert(runtime.process(input,unavailable,owner,unchanged)==wo::Status::sourceUnavailable);}
  assert(owner.publishLegacyDistortionHistory(actual));
  r::Graph graph;assert(graph.construct(selector));r::GraphVisit raw;raw.mix=0x358187;raw.unity=0x7fffff;raw.legacySelector=selector<18?selector:0;raw.legacy={0x200000,0x671893};raw.legacyRateScale=0x7fffff;raw.rate=s.rateWord;raw.drive=0x400000;raw.smoothing=0x200000;raw.tableOffset=1;raw.cutoffHigh=-1241210;raw.bitUnity=0x7fffff;raw.bitLimit=0xc0000;raw.reload=128;
  auto v=visit();wo::Result result,expected;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned t=0;t<64;++t){raw.mix=t%7==0?0x7fffff:0x358187;raw.drive=t%11?0x400000:0;raw.actualLegacyHistory=actual;auto prepared=input;assert(graph.processOriginal(resource,*controls,*curves,nullptr,raw,prepared));if(graph.legacyHistory())actual=*graph.legacyHistory();v.rateDistortion=raw;v.rateDistortion->actualLegacyHistory.reset();assert(runtime.process(input,v,owner,result)==wo::Status::applied);assert(baseline.process(prepared,v,baseOwner,expected)==wo::Status::applied);assert(result.words==expected.words);}
  auto retry=runtime;auto retryOwner=owner;const auto before=*owner.legacyDistortionHistory();auto bad=v;bad.coefficients.values[0].address=0;wo::Result unchanged;unchanged.words[0].fill(77);assert(retry.process(input,bad,retryOwner,unchanged)==wo::Status::missingCoefficient);assert(unchanged.words[0][0]==77);assert(retryOwner.legacyDistortionHistory()->history==before.history);assert(retry.process(input,v,retryOwner,result)==wo::Status::applied);assert(runtime.process(input,v,owner,expected)==wo::Status::applied);assert(result.words==expected.words);
  auto dormant=runtime;auto dormantOwner=owner;auto silent=v;silent.silence.countdown=0;assert(dormant.process(input,silent,dormantOwner,result)==wo::Status::applied);const auto history=dormant.rateDistortionGraph().dryHistory();silent.rateDistortion.reset();assert(dormant.process(input,silent,dormantOwner,result)==wo::Status::applied);assert(dormant.rateDistortionGraph().dryHistory()[0].previousTarget==history[0].previousTarget);
  auto rollback=input;const auto saved=graph.rateHistory();auto badRaw=raw;badRaw.mix=0x800000;assert(!graph.processOriginal(resource,*controls,*curves,nullptr,badRaw,rollback));assert(rollback==input&&graph.rateHistory()[0].phase==saved[0].phase);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
  auto selected=distortion_native_fixture::plan(selector);selected.owner=71;selected.selections[2].choice.body=0x56bd5;for(unsigned i=0;i<2;++i)selected.selections[2].choice.ports[i]=0x980000u|(0x56bd5+i);if(plan)selected.selections[2].choice=plan->row(virion::ti2::main_graph::Module::distortion).choices[selector];auto bound=setup();assert(wo::bindPlan(selected,bound)==wo::Status::applied);selected.selections[2].choice.body=0x56b80;for(unsigned i=0;i<2;++i)selected.selections[2].choice.ports[i]=0x980000u|(0x56b80+i);assert(wo::bindPlan(selected,bound)==wo::Status::unsupportedDistortion);
 }

 // Two independently retained graphs consume and return one canonical PART
 // owner. Interleaving must see the last graph's actual cells, with no reset.
 auto sharedSetup=setup();sharedSetup.rateWord=controls->firstOrder.rateWords[1];sharedSetup.graph.distortion=wo::Branch::present;sharedSetup.graph.distortionSelector=9;
 wo::Runtime first,second,base;wo::SingleOutputOwner shared,baseShared;assert(first.construct(res,sharedSetup)==wo::Status::applied);sharedSetup.graph.distortionSelector=10;assert(second.construct(res,sharedSetup)==wo::Status::applied);sharedSetup.graph.distortion=wo::Branch::absent;assert(base.construct(res,sharedSetup)==wo::Status::applied);assert(shared.construct(res,sharedSetup.single,{})==wo::Status::applied);assert(baseShared.construct(res,sharedSetup.single,{})==wo::Status::applied);
 c::CommonLegacyState canonical;canonical.history={{{{310,917}},{{-210,781}}}};assert(shared.publishLegacyDistortionHistory(canonical));r::Graph firstGraph,secondGraph;assert(firstGraph.construct(9)&&secondGraph.construct(10));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<128;++i){r::GraphVisit raw;raw.rate=sharedSetup.rateWord;raw.mix=0x7fffff;raw.unity=0x7fffff;raw.legacySelector=i%2?10:9;raw.legacy={0x200000,0x551893};raw.legacyRateScale=0x400000;raw.actualLegacyHistory=canonical;auto& graph=i%2?secondGraph:firstGraph;auto prepared=input;assert(graph.processOriginal(resource,*controls,*curves,nullptr,raw,prepared));canonical=*graph.legacyHistory();auto v=visit();v.rateDistortion=raw;v.rateDistortion->actualLegacyHistory.reset();wo::Result actual,expected;auto& runtime=i%2?second:first;assert(runtime.process(input,v,shared,actual)==wo::Status::applied);assert(base.process(prepared,v,baseShared,expected)==wo::Status::applied);assert(actual.words==expected.words);assert(shared.legacyDistortionHistory()->history==canonical.history);}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 std::cout<<(argc==1?"Synthetic native fixture: ":"Explicit original resources: ")<<"PASS six rate-family selectors, typed before-HP composition, canonical PART history, rollback/copy/dormant state and zero allocations\n";
}

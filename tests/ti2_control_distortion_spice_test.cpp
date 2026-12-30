#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace spice=virion::ti2::distortion_spice_word;
namespace c=virion::ti2::distortion_classic_word;
namespace wo=virion::ti2::word_output;
static std::vector<unsigned char> read(const char* path){std::ifstream f(path,std::ios::binary);return {(std::istreambuf_iterator<char>(f)),{}};}
static wo::Resources resources(){
 wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}
 r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};return r;
}
static wo::Setup setup(){
 wo::Setup s;s.sampleRate=48000;s.owner=67;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.highpass={4194304,0,0};
 s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;
}
static wo::Visit visit(){wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};v.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};v.owner=67;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=0x33ae;v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};return v;}
int main(int argc,char** argv){
 c::Resources legacy;c::ControlResources controls;spice::Resources resource;resource.known.fill(1);resource.words[0x55860-spice::Resources::base]=0x5581f;resource.words[0x55861-spice::Resources::base]=64;
 std::optional<virion::ti2::main_graph::Resources> plan;
 if(argc==4){auto a=read(argv[1]),b=read(argv[2]),p=read(argv[3]);const auto r=spice::Resources::parse(a.data(),a.size());const auto ct=c::ControlResources::parse(b.data(),b.size());plan=virion::ti2::main_graph::Resources::parse(p.data(),p.size());assert(r&&ct&&plan);resource=*r;controls=*ct;assert(!spice::Resources::parse(a.data(),a.size()-1));auto corrupt=a;corrupt[4]=99;assert(!spice::Resources::parse(corrupt.data(),corrupt.size()));}
 else assert(argc==1);
 assert(resource.valid()&&controls.valid());assert(!spice::Resources::parse(nullptr,0));
 wo::Stereo input{};for(unsigned i=0;i<64;++i){input[0][i]=int(i)*7777-0x40000;input[1][i]=0x70000-int(i)*17171;}
 for(unsigned selected=20;selected<=25;++selected){
  auto r=resources();r.classicDistortion.emplace();r.classicDistortion->controls=controls;r.classicDistortion->legacy=legacy;r.classicDistortion->spice=resource;
  auto s=setup();s.highpass={0x280000,-0x100000,0x200000};s.graph.distortion=wo::Branch::present;s.graph.distortionSelector=selected;s.rateWord=controls.firstOrder.rateWords[1];
  assert(wo::admit(r,s)==wo::Status::applied);auto bad=s;bad.rateWord++;assert(wo::admit(r,bad)==wo::Status::invalidInput);auto missing=r;missing.classicDistortion->spice.reset();assert(wo::admit(missing,s)==wo::Status::missingResource);
  wo::Runtime runtime,baseline;wo::SingleOutputOwner output,baseOutput;assert(runtime.construct(r,s)==wo::Status::applied);assert(output.construct(r,s.single,{})==wo::Status::applied);auto base=s;base.graph.distortion=wo::Branch::absent;assert(baseline.construct(r,base)==wo::Status::applied);assert(baseOutput.construct(r,s.single,{})==wo::Status::applied);
  c::CommonLegacyState canonical;canonical.history={{{{11111,-33333}},{{77777,-99999}}}};assert(output.publishLegacyDistortionHistory(canonical));
  spice::Graph reference;assert(reference.construct(selected));spice::Visit raw;raw.source={0x5f9123,0x371289,0x7fffff,s.rateWord,1,0xc0000,0x7fffff};raw.mix=0x358187;raw.highcut=0x6c2311;raw.reload=128;
  auto v=visit();v.spiceDistortion=raw;wo::Result result,expected;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned test=0;test<128;++test){raw.mix=test%7==0?0x7fffff:0x358187;raw.highcut=test%13==0?0:0x6c2311;raw.source.tone=int(test)*65535;v.spiceDistortion=raw;auto prepared=input;assert(reference.processOriginal(resource,controls,raw,prepared));assert(runtime.process(input,v,output,result)==wo::Status::applied);assert(baseline.process(prepared,v,baseOutput,expected)==wo::Status::applied);assert(result.words==expected.words&&output.legacyDistortionHistory()->history==canonical.history);}
  auto failed=runtime;auto failedOutput=output;auto invalid=v;invalid.coefficients.values[0].address=0;wo::Result unchanged;unchanged.words[0].fill(77);const auto dry=failed.spiceDistortionGraph().dryHistory();assert(failed.process(input,invalid,failedOutput,unchanged)==wo::Status::missingCoefficient&&unchanged.words[0][0]==77&&failed.spiceDistortionGraph().dryHistory()[0].previousTarget==dry[0].previousTarget);assert(failed.process(input,v,failedOutput,result)==wo::Status::applied&&runtime.process(input,v,output,expected)==wo::Status::applied&&result.words==expected.words);
  invalid=v;invalid.spiceDistortion.reset();assert(runtime.process(input,invalid,output,result)==wo::Status::invalidInput);
  auto rejected=runtime;auto rejectedOutput=output;invalid=v;invalid.spiceDistortionResources=resource;invalid.spiceDistortionResources->known[0]=2;assert(rejected.process(input,invalid,rejectedOutput,unchanged)==wo::Status::invalidInput);assert(rejected.process(input,v,rejectedOutput,result)==wo::Status::applied&&runtime.process(input,v,output,expected)==wo::Status::applied&&result.words==expected.words);
  auto dormant=runtime;auto dormantOutput=output;auto silent=v;silent.silence.countdown=0;assert(dormant.process(input,silent,dormantOutput,result)==wo::Status::applied);const auto history=dormant.spiceDistortionGraph().dryHistory();silent.spiceDistortion.reset();assert(dormant.process(input,silent,dormantOutput,result)==wo::Status::applied&&dormant.spiceDistortionGraph().dryHistory()[0].previousTarget==history[0].previousTarget);
  runtime=wo::Runtime{};baseline=wo::Runtime{};output=wo::SingleOutputOwner{};baseOutput=wo::SingleOutputOwner{};reference=spice::Graph{};assert(runtime.construct(r,s)==wo::Status::applied&&baseline.construct(r,base)==wo::Status::applied&&output.construct(r,s.single,{})==wo::Status::applied&&baseOutput.construct(r,s.single,{})==wo::Status::applied&&reference.construct(selected));assert(output.publishLegacyDistortionHistory(canonical));
  auto secondSetup=s;secondSetup.generation=2;wo::Runtime second;assert(second.construct(r,secondSetup)==wo::Status::applied);spice::Graph secondReference;assert(secondReference.construct(selected));auto secondBase=base;secondBase.generation=2;wo::Runtime secondBaseline;assert(secondBaseline.construct(r,secondBase)==wo::Status::applied);
  for(unsigned test=0;test<64;++test){auto current=v;current.generation=test%2?2:1;auto& currentGraph=test%2?second:runtime;auto& currentBase=test%2?secondBaseline:baseline;auto& currentReference=test%2?secondReference:reference;auto prepared=input;
   // Rebase the first reference after prior contract-only visits.
   if(test==0){reference=runtime.spiceDistortionGraph();}
   assert(currentReference.processOriginal(resource,controls,*current.spiceDistortion,prepared));assert(currentGraph.process(input,current,output,result)==wo::Status::applied&&currentBase.process(prepared,current,baseOutput,expected)==wo::Status::applied&&result.words==expected.words&&output.legacyDistortionHistory()->history==canonical.history);
  }
  spice::Graph graph;assert(graph.construct(selected));auto copy=graph;auto first=input,secondAudio=input;assert(graph.processOriginal(resource,controls,raw,first)&&copy.processOriginal(resource,controls,raw,secondAudio)&&first==secondAudio);auto badResource=resource;badResource.known.fill(0);badResource.words.fill(0);secondAudio=input;assert(!graph.processOriginal(badResource,controls,raw,secondAudio)&&secondAudio==input);auto badInput=input;badInput[0][63]=0x800000;secondAudio=badInput;assert(!graph.processOriginal(resource,controls,raw,secondAudio)&&secondAudio==badInput);
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 }
 if(plan)for(unsigned selected=20;selected<=25;++selected){virion::ti2::main_graph::Plan p;p.owner=67;p.generation=1;for(unsigned i=0;i<7;++i){const auto m=virion::ti2::main_graph::Module(i);p.selections[i]={m,0,plan->row(m).choices[0]};}const auto m=virion::ti2::main_graph::Module::distortion;p.selections[2]={m,selected,plan->row(m).choices[selected]};auto bound=setup();assert(wo::bindPlan(p,bound)==wo::Status::applied);p.selections[2].choice.body=0x56b80;assert(wo::bindPlan(p,bound)!=wo::Status::applied);}
 std::cout<<"PASS six spice typed graphs: before-HP composition, late rollback/retry, copied/interleaved owners, canonical PART preserved, dormant prefixes, invalid/missing memory and zero render allocations; no-argument mode uses synthetic contract resources\n";
}

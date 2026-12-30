#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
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
 c::Resources curveValue;for(auto& row:curveValue.curve)for(unsigned i=0;i<row.size();++i)row[i]=int(i)*8192-0x400000;for(auto& row:curveValue.initialized)row.fill(1);curveValue.drive.fill(0x100000);for(auto& row:curveValue.gain)row.fill(0x400000);
 c::ControlResources controlValue;c::CommonResources commonValue;for(unsigned i=0;i<258;++i){commonValue.wave[i]=int(i)*16384-0x200000;commonValue.waveKnown[i]=1;}for(unsigned i=0;i<518;++i){commonValue.folding[i]=int(i)*8192-0x200000;commonValue.foldingKnown[i]=1;}for(auto& row:commonValue.gain)row.fill(0x300000);for(unsigned i=0;i<64;i+=2){commonValue.rectifier[i]=0x3f0000;commonValue.rectifier[i+1]=0x10000;}
 for(auto& row:commonValue.record)row={0x5c014,64,0x60000};
 std::optional<virion::ti2::main_graph::Resources> plan;
 if(argc==5){const auto a=read(argv[1]),b=read(argv[2]),x=read(argv[3]),p=read(argv[4]);const auto cv=c::Resources::parse(a.data(),a.size());const auto ct=c::ControlResources::parse(b.data(),b.size());const auto cm=c::CommonResources::parse(x.data(),x.size());plan=virion::ti2::main_graph::Resources::parse(p.data(),p.size());assert(cv&&ct&&cm&&plan);curveValue=*cv;controlValue=*ct;commonValue=*cm;assert(!c::CommonResources::parse(x.data(),x.size()-1));auto corrupt=x;corrupt[4]=99;assert(!c::CommonResources::parse(corrupt.data(),corrupt.size()));}
 else assert(argc==1);
 const auto* curve=&curveValue;const auto* control=&controlValue;const auto* common=&commonValue;
 assert(curve->valid()&&control->valid()&&common->valid());assert(!c::CommonResources::parse(nullptr,0));
 for(unsigned i=0;i<3;++i){const auto owner=std::array<int,3>{{0x3453f4,0x7453f8,0x453fc}}[i];assert(c::commonLegacyOwner(owner,1,2)->selector==i+5);assert(!c::commonLegacyOwner(owner^0x100000,1,2));}
 assert(!c::commonLegacyOwner(0x800000,0,0));
 for(unsigned selector:std::array<unsigned,9>{{5,6,7,12,13,14,15,16,17}}){
 auto r=resources();r.classicDistortion=wo::ClassicDistortionResources{*control,*curve,*common};auto s=setup();s.rateWord=control->firstOrder.rateWords[1];s.graph.distortion=wo::Branch::present;s.graph.distortionSelector=selector;
 assert(wo::admit(r,s)==wo::Status::applied);auto bad=s;bad.rateWord++;assert(wo::admit(r,bad)==wo::Status::invalidInput);bad=s;bad.graph.distortionSelector=8;assert(wo::admit(r,bad)==wo::Status::missingResource);bad=s;bad.graph.preHighpass=wo::Branch::present;assert(wo::admit(r,bad)==wo::Status::unsupportedPreHighpass);
 wo::Runtime runtime,baseline;wo::SingleOutputOwner output,baseOutput;assert(runtime.construct(r,s)==wo::Status::applied);assert(output.construct(r,s.single,{})==wo::Status::applied);auto baseSetup=s;baseSetup.graph.distortion=wo::Branch::absent;assert(baseline.construct(r,baseSetup)==wo::Status::applied);assert(baseOutput.construct(r,s.single,{})==wo::Status::applied);
 wo::Stereo input{};for(unsigned i=0;i<64;++i){input[0][i]=int(i)*7777;input[1][i]=-int(i)*17171;}
 c::Graph reference;assert(reference.construct(selector));c::GraphVisit raw;raw.mix=0x358187;raw.treble=0x5f9173;raw.highcut=0x6c2311;raw.unity=0x7fffff;raw.reload=128;raw.rate=s.rateWord;raw.legacySelector=selector<=7?selector:0;raw.commonDrive=0x5f9123;raw.controlOffset=0xc0000;raw.controlCoordinate=0x7fffff;raw.rectifierRateOffset=0x10e76;raw.legacy={0x200000,0x471893};raw.legacyHistory=c::CommonLegacyState{};
 auto v=visit();v.classicDistortion=raw;wo::Result result,baseResult;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned test=0;test<128;++test){
  if(test)raw.legacyHistory.reset();raw.mix=test%7==0?0x7fffff:raw.mix;raw.treble=test%11==0?0:raw.treble;raw.highcut=test%13==0?0:raw.highcut;v.classicDistortion=raw;
  auto prepared=input;auto actual=raw;if(selector==7)actual.legacyHistory=test?reference.legacyHistory():c::CommonLegacyState{};assert(reference.processOriginal(*curve,*control,actual,prepared,common));assert(runtime.process(input,v,output,result)==wo::Status::applied);assert(baseline.process(prepared,v,baseOutput,baseResult)==wo::Status::applied);assert(result.words==baseResult.words);
 }
 auto failed=runtime;auto failedOutput=output;const auto countdown=failed.classicDistortionGraph().trebleCountdown();auto invalid=v;invalid.coefficients.values[0].address=0;wo::Result unchanged;unchanged.words[0].fill(77);
 assert(failed.process(input,invalid,failedOutput,unchanged)==wo::Status::missingCoefficient);assert(unchanged.words[0][0]==77&&failed.classicDistortionGraph().trebleCountdown()==countdown);
 assert(failed.process(input,v,failedOutput,result)==wo::Status::applied);assert(runtime.process(input,v,output,baseResult)==wo::Status::applied);assert(result.words==baseResult.words);
 invalid=v;invalid.classicDistortion.reset();assert(runtime.process(input,invalid,output,result)==wo::Status::invalidInput);
 invalid=v;invalid.classicDistortion->legacySelector=8;if(selector<=7)assert(runtime.process(input,invalid,output,result)==wo::Status::invalidInput);
 auto rejected=runtime;auto rejectedOutput=output;auto invalidMemory=v;invalidMemory.commonDistortionResources=*common;invalidMemory.commonDistortionResources->waveKnown[0]=2;wo::Result notWritten;notWritten.words[0].fill(123);assert(rejected.process(input,invalidMemory,rejectedOutput,notWritten)==wo::Status::invalidInput&&notWritten.words[0][0]==123);assert(rejected.process(input,v,rejectedOutput,result)==wo::Status::applied);assert(runtime.process(input,v,output,baseResult)==wo::Status::applied&&result.words==baseResult.words);
 auto dormant=runtime;auto dormantOutput=output;auto silent=v;silent.silence.countdown=0;assert(dormant.process(input,silent,dormantOutput,result)==wo::Status::applied);const auto history=dormant.classicDistortionGraph().dryHistory();silent.classicDistortion.reset();assert(dormant.process(input,silent,dormantOutput,result)==wo::Status::applied);assert(dormant.classicDistortionGraph().dryHistory()[0].previousTarget==history[0].previousTarget);
 raw.legacyHistory=c::CommonLegacyState{};c::Graph graph;assert(graph.construct(selector));auto copy=graph;auto first=input,second=input;assert(graph.processOriginal(*curve,*control,raw,first,common)&&copy.processOriginal(*curve,*control,raw,second,common)&&first==second);raw.treble=-1;second=input;assert(!graph.processOriginal(*curve,*control,raw,second,common)&&second==input);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 auto missing=r;missing.classicDistortion->common.reset();assert(wo::admit(missing,s)==wo::Status::missingResource);
 auto reject=commonValue;reject.waveKnown.fill(0);reject.wave.fill(0);auto retry=input;c::CommonLegacyState h;const auto h0=h;assert(!c::processCommonLegacy(*curve,reject,6,{0x200000,0x471893},0,h,retry)&&retry==input&&h.history==h0.history);
 auto invalidCommon=commonValue;invalidCommon.waveKnown[0]=2;assert(!invalidCommon.valid());
 }
 {
 auto r=resources();r.classicDistortion=wo::ClassicDistortionResources{*control,*curve,*common};auto a=setup();a.rateWord=control->firstOrder.rateWords[1];a.graph.distortion=wo::Branch::present;a.graph.distortionSelector=7;auto b=a;b.generation=2;auto ba=a;ba.graph.distortion=wo::Branch::absent;auto bb=b;bb.graph.distortion=wo::Branch::absent;
 wo::Runtime oldGraph,newGraph,baseOld,baseNew;wo::SingleOutputOwner actualOutput,referenceOutput;assert(actualOutput.construct(r,a.single,{})==wo::Status::applied&&referenceOutput.construct(r,a.single,{})==wo::Status::applied);
 wo::Runtime unbound;assert(unbound.construct(r,a)==wo::Status::applied);auto absent=visit();c::GraphVisit initial;initial.rate=a.rateWord;initial.mix=0x7fffff;initial.unity=0x7fffff;initial.legacySelector=7;absent.classicDistortion=initial;wo::Result unavailable;assert(unbound.process({},absent,actualOutput,unavailable)==wo::Status::sourceUnavailable);
 c::CommonLegacyState canonical;canonical.history={{{{11111,-33333}},{{77777,-99999}}}};assert(actualOutput.publishLegacyDistortionHistory(canonical));const auto before=actualOutput.legacyDistortionHistory();assert(oldGraph.construct(r,a)==wo::Status::applied&&newGraph.construct(r,b)==wo::Status::applied&&baseOld.construct(r,ba)==wo::Status::applied&&baseNew.construct(r,bb)==wo::Status::applied);assert(actualOutput.legacyDistortionHistory()->history==before->history);
 c::Graph first,second;assert(first.construct(7)&&second.construct(7));wo::Stereo input{};for(unsigned i=0;i<64;++i){input[0][i]=int(i)*13131-0x40000;input[1][i]=0x70000-int(i)*11717;}
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned test=0;test<256;++test){auto v=visit();v.generation=test%2?2:1;c::GraphVisit raw;raw.rate=a.rateWord;raw.mix=0x471837;raw.unity=0x7fffff;raw.legacySelector=7;raw.legacy={0x200000,int(test*32767)};raw.rectifierRateOffset=0x10e76;v.classicDistortion=raw;auto& graph=test%2?newGraph:oldGraph;auto& baseline=test%2?baseNew:baseOld;auto& ref=test%2?second:first;
  if(test%19==0){canonical={};assert(actualOutput.publishLegacyDistortionHistory(canonical));}
  wo::Result result,expected;auto fail=v;fail.coefficients.values[0].address=0;const auto history=*actualOutput.legacyDistortionHistory();assert(graph.process(input,fail,actualOutput,result)==wo::Status::missingCoefficient&&actualOutput.legacyDistortionHistory()->history==history.history);
  raw.legacyHistory=canonical;auto prepared=input;assert(ref.processOriginal(*curve,*control,raw,prepared,common));canonical=ref.legacyHistory();assert(graph.process(input,v,actualOutput,result)==wo::Status::applied&&baseline.process(prepared,v,referenceOutput,expected)==wo::Status::applied&&result.words==expected.words&&actualOutput.legacyDistortionHistory()->history==canonical.history);
 }
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 }
 if(plan)for(unsigned selector=1;selector<=25;++selector){virion::ti2::main_graph::Plan selected;selected.owner=67;selected.generation=1;for(unsigned i=0;i<7;++i){const auto m=virion::ti2::main_graph::Module(i);selected.selections[i]={m,0,plan->row(m).choices[0]};}const auto m=virion::ti2::main_graph::Module::distortion;selected.selections[2]={m,selector,plan->row(m).choices[selector]};auto bound=setup();assert(wo::bindPlan(selected,bound)==((c::commonSelector(selector)||virion::ti2::distortion_rate_word::selector(selector)||virion::ti2::distortion_spice_word::selector(selector))?wo::Status::applied:wo::Status::unsupportedDistortion));}
 std::cout<<"PASS additional common distortion typed plan, before-HP composition, retained/copy/retry state, invalid guards and zero allocations; no-argument mode uses synthetic contract resources\n";
}

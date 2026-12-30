#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <tuple>
namespace v=virion::ti2_filterbank::varislope;namespace wo=virion::ti2::word_output;
static v::Resources synthetic(){
 v::Resources r;r.constants={0,0,0x7fffff,0x20000,-0x200000,0,0x300000,0x200000};
 for(unsigned i=0;i<17;++i)r.pole[i]=int(std::int64_t(i)*0x7fffff/16);
 r.slope.fill(0x400000);r.resonance.fill(0x20000);r.stage={{{{0,0x7fffff,0x7fffff}},{{0,0,0x7fffff}}}};
 r.nonlinear.fill(0x200000);r.denominator.resonance.fill(-0x200000);r.denominator.frequency.fill(0);r.denominator.rateWords={0,0};return r;
}
static wo::Resources outputResources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};return r;}
static wo::Setup setup(unsigned model,v::Word rate){wo::Setup s;s.sampleRate=48000;s.owner=79;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.highpass={4194304,0,0};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};s.filterbank={int(model*65536),0x300000,0x400000,0x400000,0x300000,0x200000,0x500000};s.rateWord=rate;return s;}
static wo::Visit visit(const wo::Setup& s){wo::Visit x;x.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{};x.owner=s.owner;x.generation=s.generation;x.commonGain=0x400000;x.silence.countdown=1;x.program.voices=1;x.program.deadline=x.program.reload=0x33ae;x.patchVolumeCoordinate=0x500000;x.decrement=64;x.coefficients.values[0]={0x520b7,0};x.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};x.filterbank=s.filterbank;x.filterbankVariSlopeContext=v::Context{1,128};return x;}
static bool sameWrites(const virion::ti2_filterbank::CoefficientWrites& a,const virion::ti2_filterbank::CoefficientWrites& b){const auto& x=a.row;const auto& y=b.row;return a.shapeY34==b.shapeY34&&std::tie(x.b0,x.b1,x.b2,x.f1,x.f2)==std::tie(y.b0,y.b1,y.b2,y.f1,y.f2);}
static bool same(const v::Graph& a,const v::Graph& b){
 if(a.selected()!=b.selected()||a.executed()!=b.executed())return false;
 for(unsigned stage=0;stage<3;++stage)for(unsigned ch=0;ch<2;++ch){const auto& x=a.histories()[stage][ch];const auto& y=b.histories()[stage][ch];if(std::tie(x.input1,x.input2,x.output1,x.output2)!=std::tie(y.input1,y.input2,y.output1,y.output2))return false;}
 for(unsigned i=0;i<2;++i)if(a.gates()[i].remaining!=b.gates()[i].remaining)return false;
 const auto& left=a.producedScratch();const auto& right=b.producedScratch();if(bool(left)!=bool(right))return false;if(!left)return true;
 return sameWrites(*left,*right);
}
int main(int argc,char** argv){
 assert(argc==1||argc==2);auto resource=synthetic();
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});const auto loaded=v::Resources::parse(bytes.data(),bytes.size());assert(loaded);resource=*loaded;for(unsigned i=0;i<32;++i){auto bad=bytes;bad[i]^=1;assert(!v::Resources::parse(bad.data(),bad.size()));}for(unsigned i=0;i<bytes.size();++i)assert(!v::Resources::parse(bytes.data(),i));bytes.push_back(0);assert(!v::Resources::parse(bytes.data(),bytes.size()));}
 assert(!v::Resources::parse(nullptr,0)&&resource.valid());v::Graph unvisited;assert(!unvisited.producedScratch()&&unvisited.construct(9)&&!unvisited.producedScratch());
 for(unsigned model=9;model<=11;++model){
  auto r=outputResources();r.filterbankVariSlope=resource;auto s=setup(model,resource.denominator.rateWords[1]);
  assert(wo::admit(r,s)==wo::Status::applied);auto missing=r;missing.filterbankVariSlope.reset();assert(wo::admit(missing,s)==wo::Status::missingResource);auto invalid=s;invalid.rateWord++;assert(wo::admit(r,invalid)==wo::Status::invalidInput);
  auto plan=distortion_native_fixture::plan(0);plan.owner=79;plan.selections[2].choice.empty=true;plan.selections[2].choice.ports[0]=plan.selections[2].choice.ports[1]=0x980000;
  auto& selected=plan.selections[1];selected.selector=model;selected.choice.wrapper=std::array<unsigned,3>{{0x57a85,0x57b32,0x57bdf}}[model-9];selected.choice.body=std::array<unsigned,3>{{0x57a8b,0x57b38,0x57be5}}[model-9];selected.choice.empty=false;for(unsigned i=0;i<4;++i)selected.choice.ports[i]=(i<2?0x980000:0xa80000)|(selected.choice.body+i);
  auto mapped=s;assert(wo::bindPlan(plan,mapped)==wo::Status::applied&&mapped.graph.filterbank==wo::Branch::present);selected.choice.body++;assert(wo::bindPlan(plan,mapped)==wo::Status::unsupportedFilterBank||wo::bindPlan(plan,mapped)==wo::Status::invalidInput);
  wo::Runtime runtime,bare;wo::SingleOutputOwner owner,bareOwner;assert(runtime.construct(r,s)==wo::Status::applied);auto off=s;off.graph.filterbank=wo::Branch::absent;assert(bare.construct(r,off)==wo::Status::applied);assert(owner.construct(r,s.single,{})==wo::Status::applied&&bareOwner.construct(r,s.single,{})==wo::Status::applied);
  auto x=visit(s);wo::Result actual,expected;wo::Stereo source;for(unsigned i=0;i<64;++i){source[0][i]=int(i*17177u)-300000;source[1][i]=200000-int(i*7919u);}
  auto bad=x;bad.filterbankVariSlopeContext.reset();const auto prior=runtime.variSlopeGraph();actual.words[0].fill(731);actual.filterbankCoefficientWrites=virion::ti2_filterbank::CoefficientWrites{731,{}};assert(runtime.process(source,bad,owner,actual)==wo::Status::invalidInput&&actual.words[0][0]==731&&actual.filterbankCoefficientWrites&&actual.filterbankCoefficientWrites->shapeY34==731&&same(runtime.variSlopeGraph(),prior));
  bad=x;bad.filterbankVariSlopeContext->tableOffsetY16=0;assert(runtime.process(source,bad,owner,actual)==wo::Status::invalidInput&&same(runtime.variSlopeGraph(),prior));
  bad=x;bad.coefficients.values[0].address=0;assert(runtime.process(source,bad,owner,actual)==wo::Status::missingCoefficient&&same(runtime.variSlopeGraph(),prior)&&actual.words[0][0]==731&&actual.filterbankCoefficientWrites&&actual.filterbankCoefficientWrites->shapeY34==731);
  v::Graph prefix;assert(prefix.construct(model));auto independent=runtime;auto independentOwner=owner;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned vector=0;vector<256;++vector){
   x.filterbank.shapeLeft=vector%8<3?0:vector%8<6?0x7fffff:int((vector*17039u)&0x7fffff);x.filterbank.shapeRight=int((vector*571919u)&0x7fffff);x.filterbank.slope=int((vector*791979u)&0x7fffff);
   auto prepared=source;assert(prefix.process(resource,*x.filterbankVariSlopeContext,x.filterbank,s.rateWord,prepared));auto b=x;b.filterbankVariSlopeContext.reset();assert(bare.process(prepared,b,bareOwner,expected)==wo::Status::applied);assert(runtime.process(source,x,owner,actual)==wo::Status::applied&&actual.words==expected.words&&same(runtime.variSlopeGraph(),prefix)&&!expected.filterbankCoefficientWrites&&actual.filterbankCoefficientWrites&&prefix.producedScratch()&&sameWrites(*actual.filterbankCoefficientWrites,*prefix.producedScratch()));wo::Stereo epoch;assert(owner.finishEpoch(epoch)==wo::Status::applied&&bareOwner.finishEpoch(epoch)==wo::Status::applied);
  }
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&same(independent.variSlopeGraph(),prior));assert(independent.process(source,visit(s),independentOwner,expected)==wo::Status::applied);
  auto dormant=x;dormant.silence.countdown=0;assert(runtime.process(source,dormant,owner,actual)==wo::Status::applied);const auto held=runtime.variSlopeGraph();dormant.filterbankVariSlopeContext.reset();assert(runtime.process(source,dormant,owner,actual)==wo::Status::applied&&same(runtime.variSlopeGraph(),held)&&!actual.filterbankCoefficientWrites);
  auto nullA=prefix,nullB=prefix;auto first=source,second=source;auto ignored=x.filterbank;ignored.mix=-8388608;ignored.resonance=-123;assert(nullA.process(resource,*x.filterbankVariSlopeContext,x.filterbank,s.rateWord,first)&&nullB.process(resource,*x.filterbankVariSlopeContext,ignored,s.rateWord,second)&&first==second&&same(nullA,nullB));
 }
 std::cout<<(argc==1?"Synthetic contract fixture: ":"Authenticated resource fixture: ")<<"PASS VariSlope9–11 exact typed composition, conditional retained stages, copy/retry/dormancy, ignored controls and zero allocations\n";
}

#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
namespace c=virion::ti2::classic_chorus_word;namespace wo=virion::ti2::word_output;
static wo::Resources resources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};c::Resources control;control.mix={{{{0x400000,0x400000}},{{-0x400000,0x400000}},{{-0x400000,0x400000}}}};control.waveformCallbacks.fill(0x334);r.classicChorus=control;return r;}
static wo::Setup setup(){wo::Setup s;s.sampleRate=48000;s.owner=74;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.graph.chorus=wo::Branch::present;s.graph.chorusSelector=1;s.highpass={4194304,0,0};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;}
static wo::Visit visit(){wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{};v.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};v.owner=74;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};v.classicChorusContext=c::Context{};v.classicChorusContext->rampYB48=1024;return v;}
int main(int argc,char** argv){assert(argc==1||argc==2);auto r=resources();if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});r.classicChorus=c::Resources::parse(bytes.data(),bytes.size());assert(r.classicChorus);for(unsigned i=0;i<32;++i){auto bad=bytes;bad[i]^=1;assert(!c::Resources::parse(bad.data(),bad.size()));}assert(!c::Resources::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!c::Resources::parse(bytes.data(),bytes.size()));}assert(!c::Resources::parse(nullptr,0));
 auto s=setup();auto selected=distortion_native_fixture::plan(0);selected.owner=74;selected.selections[2].choice.empty=true;selected.selections[2].choice.ports[0]=selected.selections[2].choice.ports[1]=0x980000;auto& choice=selected.selections[3];choice.selector=1;choice.choice={0x56e30,0x56e36,4,false,{{0x980000,0x980000,0xa80000,0xa80000,0,0}}};auto bound=setup();assert(wo::bindPlan(selected,bound)==wo::Status::applied&&bound.graph.chorus==wo::Branch::present&&bound.graph.chorusSelector==1);choice.selector=2;for(unsigned i=0;i<4;++i)choice.choice.ports[i]|=choice.choice.body+i;assert(wo::bindPlan(selected,bound)==wo::Status::unsupportedPreHighpass);
 auto missing=r;missing.classicChorus.reset();assert(wo::admit(missing,s)==wo::Status::missingResource);auto bad=s;bad.graph.chorusSelector=2;assert(wo::admit(r,bad)==wo::Status::missingResource);
 std::array<c::Ring,2> rings;for(unsigned ch=0;ch<2;++ch){rings[ch].cursor=37+ch*11;for(unsigned i=0;i<1024;++i)rings[ch].words[i]=int((i*71731u+ch*123u)&0xffffffu)-8388608;}const std::array<unsigned,2> bases{{0x78000,0x78400}};
 c::State state;state.baseDelayX5A=0x300000;state.depthX5B=0x180000;state.rawDepthY5B=0x300000;state.dryX5C=0x600000;state.wetY5C=0x200000;state.delayHistory={0x300000,0x300000};state.feedbackY5A=0x280000;state.phase.rateBasis=0x80000;state.oscillator.rate=0x10000;state.oscillator.waveform=0x4f51a;state.oscillator.contour=0x400000;
 virion::ti2::lfo_words::Resources waves;wo::Runtime runtime,baseline;auto off=s;off.graph.chorus=wo::Branch::absent;assert(runtime.construct(r,s)==wo::Status::applied);assert(baseline.construct(r,off)==wo::Status::applied);wo::SingleOutputOwner owner,baseOwner;assert(owner.construct(r,s.single,{})==wo::Status::applied);assert(baseOwner.construct(r,s.single,{})==wo::Status::applied);auto v=visit();wo::Result actual,expected;wo::Stereo input;for(unsigned i=0;i<64;++i){input[0][i]=int(i)*13017;input[1][i]=-int(i)*9517;}
 assert(runtime.process(input,v,owner,actual)==wo::Status::missingResource);auto nullRuntime=runtime;auto nullOwner=owner;auto null=v;null.classicChorusContext.reset();null.classicChorusNull=c::ImmediateNull{0,0};assert(nullRuntime.process(input,null,nullOwner,actual)==wo::Status::applied);null.classicChorusNull->actualWetY5C=1;assert(nullRuntime.process(input,null,nullOwner,actual)==wo::Status::sourceUnavailable);
 assert(owner.restoreClassicChorus(waves,rings,bases,state)==wo::Status::applied);c::Graph graph,scratch;assert(graph.restore(rings,bases,state));auto failure=v;failure.coefficients.values[0].address=0;actual.words[0].fill(87);const auto before=owner.classicChorus()->rings()[0].cursor;assert(runtime.process(input,failure,owner,actual)==wo::Status::missingCoefficient&&actual.words[0][0]==87&&owner.classicChorus()->rings()[0].cursor==before);
 auto independent=owner;auto successor=s;successor.owner=75;wo::Runtime second;assert(second.construct(r,successor)==wo::Status::applied);const auto copied=independent.classicChorus()->rings()[0].cursor;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<256;++i){auto prepared=input;auto context=*v.classicChorusContext;assert(graph.process(scratch,waves,context,prepared)==c::Status::applied);graph=scratch;auto current=v;current.owner=i%2?75:74;auto& live=i%2?second:runtime;assert(live.process(input,current,owner,actual)==wo::Status::applied);auto bare=v;bare.classicChorusContext.reset();assert(baseline.process(prepared,bare,baseOwner,expected)==wo::Status::applied);assert(actual.words==expected.words);assert(owner.classicChorus()->state().phase.phase==graph.state().phase.phase);wo::Stereo epoch;assert(owner.finishEpoch(epoch)==wo::Status::applied);assert(baseOwner.finishEpoch(epoch)==wo::Status::applied);}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);assert(independent.classicChorus()->rings()[0].cursor==copied);
 auto dormant=v;dormant.silence.countdown=0;assert(runtime.process(input,dormant,owner,actual)==wo::Status::applied);const auto dormantPhase=owner.classicChorus()->state().phase.phase;dormant.classicChorusContext.reset();assert(runtime.process(input,dormant,owner,actual)==wo::Status::applied&&owner.classicChorus()->state().phase.phase==dormantPhase);
 std::vector<int> heap(0x18000);for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)heap[ch*1024+i]=rings[ch].words[i];c::Owner staged;assert(staged.restore(rings,bases,state));c::Context context;context.memory=virion::ti2::classic_delay::Memory{heap.data(),0x78000,heap.size()};const auto saved=heap;auto pending=input;assert(staged.stage(waves,context,pending)==c::Status::applied&&heap==saved);staged.commit();assert(heap!=saved);

 // Canonical Chorus writes feed a later Delay visit; neither staged owner
 // publishes heap words, pointers or histories before successful POSTMIX.
 namespace d=virion::ti2::classic_delay;std::vector<int> actualHeap(0x20000);for(unsigned i=0;i<actualHeap.size();++i)actualHeap[i]=int((i*194741u)&0xffffffu)-8388608;
 for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)actualHeap[0x8000+ch*1024+i]=rings[ch].words[i];
 d::Ring delayRing;delayRing.cursor=64;for(unsigned i=0;i<d::Ring::count;++i)delayRing.words[i]=actualHeap[0x10000+i];d::State delayState;delayState.modeX64=1;delayState.wetX63=0x300000;delayState.dryY63=0x7fffff;delayState.timeX65=0x200000;delayState.maximumY65=0x7f0000;delayState.currentY66=delayState.targetX66=0x200000;delayState.history[0].delayHigh=32768;delayState.history[1].delayHigh=32768;delayState.filter.feedback=0x400000;delayState.oscillator.waveform=0x4f51a;
 auto jointSetup=s;jointSetup.graph.postWatch=wo::Branch::present;wo::Runtime joint;wo::SingleOutputOwner jointOwner;assert(joint.construct(r,jointSetup)==wo::Status::applied);assert(jointOwner.construct(r,s.single,{})==wo::Status::applied);assert(jointOwner.restoreClassicChorus(waves,rings,bases,state)==wo::Status::applied);assert(jointOwner.restoreClassicDelay(waves,delayRing,0x80000,delayState)==wo::Status::applied);
 auto jointVisit=visit();jointVisit.classicChorusContext->rampYB48=0;jointVisit.classicChorusContext->memory=d::Memory{actualHeap.data(),0x70000,actualHeap.size()};jointVisit.classicDelayContext=d::Context{};jointVisit.classicDelayContext->enabled46D91=1;jointVisit.classicDelayContext->rate484B5=0x400000;jointVisit.classicDelayContext->memory=jointVisit.classicChorusContext->memory;
 const auto heapBefore=actualHeap;auto lateFailure=jointVisit;lateFailure.coefficients.values[0].address=0;const auto chorusCursor=jointOwner.classicChorus()->rings()[0].cursor;const auto delayCursor=jointOwner.classicDelay()->ring().cursor;assert(joint.process(input,lateFailure,jointOwner,actual)==wo::Status::missingCoefficient&&actualHeap==heapBefore&&jointOwner.classicChorus()->rings()[0].cursor==chorusCursor&&jointOwner.classicDelay()->ring().cursor==delayCursor);
 auto badAperture=jointVisit;badAperture.classicDelayContext->memory.reset();assert(joint.process(input,badAperture,jointOwner,actual)==wo::Status::missingMemory&&actualHeap==heapBefore);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;for(unsigned i=0;i<64;++i){assert(joint.process(input,jointVisit,jointOwner,actual)==wo::Status::applied);assert(actual.classicDelayContext&&actual.classicDelayContext->priorWrites==nullptr);for(unsigned ch=0;ch<2;++ch)for(unsigned j=0;j<1024;++j)assert(jointOwner.classicChorus()->rings()[ch].words[j]==actualHeap[bases[ch]-0x70000+j]);wo::Stereo epoch;assert(jointOwner.finishEpoch(epoch)==wo::Status::applied);}allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&actualHeap!=heapBefore);
 // Raw511 must see Chorus directly when both Delay and Reverb are absent.
 // The golden path publishes the independent Chorus prefix before executing
 // an otherwise identical no-Chorus runtime, so it needs no staged forwarding.
 {
  namespace late=virion::ti2::raw511_late_delay;
  std::vector<int> liveHeap(2048),goldHeap(2048);
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)liveHeap[ch*1024+i]=rings[ch].words[i];goldHeap=liveHeap;
  late::State lateState;for(unsigned ch=0;ch<2;++ch)lateState.channels[ch]={0x64000+ch*16,{{int(bases[ch]+rings[ch].cursor),1023,int(bases[ch]),1024,0,0,0,0}}};
  auto fullSetup=s;fullSetup.graph.raw511LateDelay=wo::Branch::present;fullSetup.raw511LateDelay=lateState;
  auto goldSetup=fullSetup;goldSetup.graph.chorus=wo::Branch::absent;
  auto fullRuntime=std::make_unique<wo::Runtime>(),goldRuntime=std::make_unique<wo::Runtime>();
  auto fullOwner=std::make_unique<wo::SingleOutputOwner>(),goldOwner=std::make_unique<wo::SingleOutputOwner>();
  assert(fullRuntime->construct(r,fullSetup)==wo::Status::applied&&goldRuntime->construct(r,goldSetup)==wo::Status::applied);
  assert(fullOwner->construct(r,s.single,{})==wo::Status::applied&&goldOwner->construct(r,s.single,{})==wo::Status::applied);
  assert(fullOwner->restoreClassicChorus(waves,rings,bases,state)==wo::Status::applied);
  c::Owner goldPrefix;assert(goldPrefix.restore(rings,bases,state));
  auto fullVisit=visit();fullVisit.classicChorusContext->memory=d::Memory{liveHeap.data(),0x78000,liveHeap.size()};fullVisit.raw511LateDelayGate=0x2000;fullVisit.raw511LateDelayContext=late::Context{};fullVisit.raw511LateDelayContext->memory=*fullVisit.classicChorusContext->memory;
  const auto untouched=liveHeap;const auto cCursor=fullOwner->classicChorus()->rings()[0].cursor;auto broken=fullVisit;broken.coefficients.values[0].address=0;
  assert(fullRuntime->process(input,broken,*fullOwner,actual)==wo::Status::missingCoefficient&&liveHeap==untouched&&fullOwner->classicChorus()->rings()[0].cursor==cCursor);
  broken=fullVisit;broken.raw511LateDelayContext->memory={goldHeap.data(),0x78000,goldHeap.size()};
  assert(fullRuntime->process(input,broken,*fullOwner,actual)==wo::Status::missingMemory&&liveHeap==untouched);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned vector=0;vector<64;++vector){
   auto prepared=input;auto prefixContext=*fullVisit.classicChorusContext;prefixContext.memory=d::Memory{goldHeap.data(),0x78000,goldHeap.size()};
   assert(goldPrefix.stage(waves,prefixContext,prepared)==c::Status::applied);goldPrefix.commit();
   auto goldVisit=fullVisit;goldVisit.classicChorusContext.reset();goldVisit.raw511LateDelayContext->memory=*prefixContext.memory;
   assert(goldRuntime->process(prepared,goldVisit,*goldOwner,expected)==wo::Status::applied);
   assert(fullRuntime->process(input,fullVisit,*fullOwner,actual)==wo::Status::applied);
   assert(actual.words==expected.words&&liveHeap==goldHeap&&actual.classicChorusContext);
   assert(fullRuntime->raw511LateDelayState().channels[0].descriptor==goldRuntime->raw511LateDelayState().channels[0].descriptor);
   assert(goldPrefix.refreshOwnedMemory(*prefixContext.memory));
   for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)assert(fullOwner->classicChorus()->rings()[ch].words[i]==liveHeap[ch*1024+i]);
   wo::Stereo epoch;assert(fullOwner->finishEpoch(epoch)==wo::Status::applied&&goldOwner->finishEpoch(epoch)==wo::Status::applied);
  }
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 }

 // Phaser writes that alias Chorus rings must be visible before publication.
 // The independent golden prefix commits first and refreshes the Chorus cache.
 {
  namespace eq=virion::ti2::classic_eq_phaser;
  eq::Resources eqResource;
  for(unsigned i=0;i<6;++i){const unsigned at=0x46d79+4*i-eqResource.base;eqResource.curve[at]=0x10000;eqResource.curve[at+1]=int(i?0x50acc-7*(i-1):0x50ad3);eqResource.curve[at+2]=int(i?0x50b01-7*(i-1):0x50b08);eqResource.curve[at+3]=int(0xc0c+2*i);}
  for(unsigned i=0;i<17;++i){eqResource.curve[0x46d44-eqResource.base+i]=(int(i)-8)*0x40000;eqResource.curve[0x46d55-eqResource.base+i]=0x400000;eqResource.curve[0x46d66-eqResource.base+i]=0x100000;}
  eq::State es;es.X(0x37)=es.Y(0x37)=es.Y(0x3d)=0x400000;es.X(0x43)=0x40000;es.Y(0x46)=0x400000;es.X(0x47)=0x334;es.X(0x4a)=0x78002;es.Y(0x4a)=0x7801a;es.X(0x4b)=0x200000;es.Y(0x4b)=0x100000;es.X(0x4c)=es.X(0x4d)=0x100000;es.Y(0x4d)=0x400000;
  std::vector<int> liveHeap(2048),goldHeap;
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)liveHeap[ch*1024+i]=rings[ch].words[i];goldHeap=liveHeap;
  auto full=std::make_unique<wo::Runtime>(),gold=std::make_unique<wo::Runtime>();
  auto fo=std::make_unique<wo::SingleOutputOwner>(),go=std::make_unique<wo::SingleOutputOwner>();
  assert(full->construct(r,s)==wo::Status::applied&&gold->construct(r,off)==wo::Status::applied);
  for(auto* o:{fo.get(),go.get()}){assert(o->construct(r,s.single,{})==wo::Status::applied);assert(o->restoreClassicChorus(waves,rings,bases,state)==wo::Status::applied);}
  assert(fo->restoreClassicEqPhaser(eqResource,waves,s.single.partYAddress,es)==wo::Status::applied);
  eq::Owner prefix;assert(prefix.restore(es));c::Owner goldChorus,staleChorus;assert(goldChorus.restore(rings,bases,state)&&staleChorus.restore(rings,bases,state));
  auto fv=visit();fv.classicEqPhaserNull.reset();fv.classicEqPhaserContext=eq::Context{};fv.classicEqPhaserContext->lfoShift4856B=4;fv.classicEqPhaserContext->memory=d::Memory{liveHeap.data(),0x78000,liveHeap.size()};fv.classicChorusContext->memory=fv.classicEqPhaserContext->memory;
  auto bad=fv;bad.coefficients={};const auto oldHeap=liveHeap;const auto oldCursor=fo->classicChorus()->rings()[0].cursor;
  assert(full->process(input,bad,*fo,actual)==wo::Status::missingCoefficient&&liveHeap==oldHeap&&fo->classicChorus()->rings()[0].cursor==oldCursor&&fo->classicEqPhaserState()->x==es.x);
  bad=fv;bad.classicChorusContext->memory=d::Memory{goldHeap.data(),0x78000,goldHeap.size()};assert(full->process(input,bad,*fo,actual)==wo::Status::missingMemory&&liveHeap==oldHeap);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned vector=0;vector<64;++vector){
   auto prepared=input;auto pc=*fv.classicEqPhaserContext;pc.memory=d::Memory{goldHeap.data(),0x78000,goldHeap.size()};assert(prefix.stage(eqResource,waves,pc,prepared)==eq::Status::applied);prefix.commit();
   // Synchronize only the independent golden cache with its committed prefix.
   assert(goldChorus.refreshOwnedMemory(*pc.memory));auto gc=*fv.classicChorusContext;gc.memory=pc.memory;if(vector==0){auto negative=prepared;auto nc=gc;nc.memory=fv.classicChorusContext->memory;assert(staleChorus.stage(waves,nc,negative)==c::Status::applied);}
   assert(goldChorus.stage(waves,gc,prepared)==c::Status::applied);goldChorus.commit();if(vector==0)assert(staleChorus.stagedGraph()->rings()[0].words!=goldChorus.graph()->rings()[0].words);
   auto gv=visit();gv.classicChorusContext->memory=pc.memory;
   assert(gold->process(prepared,gv,*go,expected)==wo::Status::applied);
   assert(full->process(input,fv,*fo,actual)==wo::Status::applied&&actual.words==expected.words&&liveHeap==goldHeap);
   assert(actual.classicChorusContext&&!actual.classicChorusContext->priorEqPhaserWrites);
   assert(fo->classicEqPhaserState()->x==prefix.state()->x&&fo->classicEqPhaserState()->y==prefix.state()->y);
   for(unsigned ch=0;ch<2;++ch)assert(fo->classicChorus()->rings()[ch].words==goldChorus.graph()->rings()[ch].words);
   wo::Stereo epoch;assert(fo->finishEpoch(epoch)==wo::Status::applied&&go->finishEpoch(epoch)==wo::Status::applied);
  }
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 }
 virion::ti2::part_control::PartSnapshot part;part.originalR1=0x10000;part.x[0x40+0x58]=0x78000;part.y[0x40+0x58]=0x78400;const auto preservedY=part.y;assert(c::construct(part)&&part.x[0x40+0x58]==0&&part.y==preservedY);
 std::cout<<(argc==1?"Synthetic contract fixture: ":"Original resource fixture: ")<<"PASS Classic Chorus typed pre-HP admission, retained canonical PART, retries, old/new graph sharing, independent copies, dormancy and zero processing allocations\n";
}

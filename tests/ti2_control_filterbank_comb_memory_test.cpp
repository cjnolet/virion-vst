#include "virion/ti2_word_output_runtime.hpp"
#include "ti2_filterbank_comb_memory_fixture.hpp"
#include "allocation_probe.hpp"
#include "ti2_modern_chorus_native_fixture.hpp"
#include <cassert>
#include <iostream>
namespace wo=virion::ti2::word_output;namespace c=virion::ti2_filterbank::comb::canonical;
namespace cd=virion::ti2::classic_delay;namespace ch=virion::ti2::classic_chorus_word;
namespace eq=virion::ti2::classic_eq_phaser;namespace rv=virion::ti2::classic_reverb;
namespace late=virion::ti2::raw511_late_delay;
static wo::Resources resources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};ch::Resources cc;cc.waveformCallbacks.fill(0x334);r.classicChorus=cc;return r;}
static wo::Setup setup(){wo::Setup s;s.sampleRate=48000;s.owner=80;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.highpass={4194304,0,0};s.rateWord=1;s.filterbank={4*65536,0x300000,0x400000,0x400000,0,0,0x200000};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;}
static wo::Visit visit(){wo::Visit v;v.owner=80;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};v.classicEqPhaserNull=eq::ImmediateNull{};v.classicReverbNull=rv::ImmediateNull{0,0};v.filterbank=setup().filterbank;return v;}
static eq::Resources equalizer(){eq::Resources r;for(unsigned i=0;i<6;++i){const unsigned at=0x46d79+4*i-r.base;r.curve[at]=0x10000;r.curve[at+1]=int(i?0x50acc-7*(i-1):0x50ad3);r.curve[at+2]=int(i?0x50b01-7*(i-1):0x50b08);r.curve[at+3]=int(0xc0c+2*i);}for(unsigned i=0;i<17;++i){r.curve[0x46d44-r.base+i]=(int(i)-8)*0x40000;r.curve[0x46d55-r.base+i]=0x400000;r.curve[0x46d66-r.base+i]=0x100000;}return r;}
static rv::Resources reverb(){rv::Resources r;for(auto& g:r.geometry){g.fill(1);g[35]=0;g[36]=5;g[37]=-8;g[38]=17;g[39]=29;g[40]=41;g[41]=53;g[42]=6000;}for(auto& row:r.curve)for(unsigned i=0;i<row.size();++i)row[i]=int(std::min(i*0x100000u,0x7fffffu));for(unsigned i=0;i<r.dampingCurve.size();++i)r.dampingCurve[i]=int(i*0x3ffffu);return r;}
int main(){
 for(unsigned scenario=0;scenario<7;++scenario){
  comb_memory_fixture::Fixture fixture;fixture.context.y[0x43]=1;
  // An actual external delayed-buffer window is authoritative after later
  // owners overwrite it; retained small caches must refresh after publication.
  fixture.snapshot.buffers[4].base=0x80030;for(unsigned i=0;i<136;++i)fixture.snapshot.buffers[4].words[i]=fixture.context.memory.at(0x80030+i);
  for(auto& record:fixture.snapshot.records)for(unsigned i=0;i<record.count;++i)if(record.words[i]==0x7a00)record.words[i]=0x80030;
  auto rr=resources();rr.filterbankComb=fixture.resource;auto ss=setup();ss.filterbankCombMemory=&fixture.snapshot;
  const bool chorus=scenario>=1&&scenario<=3,modern=scenario>=5,phaser=(scenario>=2&&scenario<=3)||scenario==6,classic=scenario==3;
  if(chorus){ss.graph.chorus=wo::Branch::present;ss.graph.chorusSelector=1;}
  if(modern){rr.modernChorus=modern_chorus_fixture::controls();const unsigned model=scenario==5?2:6;auto& program=rr.modernChorus->programs[model-2];for(unsigned ch=0;ch<2;++ch)program.nodes[ch].args[0]=scenario==5?0x78000:0x80002;ss.graph.chorus=wo::Branch::present;ss.graph.chorusSelector=model;ss.modernChorusSnapshot=modern_chorus_fixture::snapshot(program);const auto& compiled=*ss.modernChorusSnapshot;
   const auto publish=[&](const virion::ti2::modern_chorus::Record& record){for(unsigned i=0;i<record.count;++i)fixture.context.memory.at(record.base+i)=record.words[i];fixture.context.memory.at(record.base+record.count)=int(record.continuation);};
   for(unsigned i=0;i<compiled.recordCount;++i)publish(compiled.records[i]);for(unsigned i=0;i<compiled.nestedCount;++i)publish(compiled.nested[i]);}
  if(classic)ss.graph.postWatch=wo::Branch::present;
  ss.graph.raw511LateDelay=wo::Branch::present;late::State raw;
  for(unsigned ch=0;ch<2;++ch)raw.channels[ch]={0x64000+ch*16,{{int((scenario==4?0xa0000:0x80000)+ch*0x10000),1021,int((scenario==4?0xa0000:0x80000)+ch*0x10000),1022,0,0,0,0}}};ss.raw511LateDelay=raw;
  auto gs=ss;gs.graph.filterbank=wo::Branch::absent;gs.filterbankCombMemory=nullptr;
  auto full=std::make_unique<wo::Runtime>(),gold=std::make_unique<wo::Runtime>();auto fo=std::make_unique<wo::SingleOutputOwner>(),go=std::make_unique<wo::SingleOutputOwner>();
  assert(full->construct(rr,ss)==wo::Status::applied&&gold->construct(rr,gs)==wo::Status::applied);assert(fo->construct(rr,ss.single,{})==wo::Status::applied&&go->construct(rr,ss.single,{})==wo::Status::applied);
  auto goldHeap=fixture.heap;c::Owner prefix;assert(prefix.restore(fixture.snapshot));
  cd::Memory actual{fixture.heap.data(),fixture.context.memory.base,fixture.heap.size()},reference{goldHeap.data(),fixture.context.memory.base,goldHeap.size()};
  virion::ti2::lfo_words::Resources waves;auto fv=visit();fv.filterbankCombMemoryContext=fixture.context;fv.raw511LateDelayGate=7680;fv.raw511LateDelayContext=late::Context{};fv.raw511LateDelayContext->memory=actual;
  if(modern){fv.modernChorusContext=modern_chorus_fixture::context(fixture.heap);fv.modernChorusContext->memory=actual;fv.modernChorusContext->y[0x43]=ss.rateWord;}
  if(chorus){std::array<ch::Ring,2> rings;for(unsigned channel=0;channel<2;++channel){rings[channel].cursor=37+11*channel;for(unsigned i=0;i<1024;++i)rings[channel].words[i]=actual.at(0x80000+channel*1024+i);}ch::State state;state.baseDelayX5A=0x300000;state.depthX5B=0x180000;state.dryX5C=0x600000;state.wetY5C=0x200000;state.delayHistory={0x300000,0x300000};state.feedbackY5A=0x280000;state.phase.rateBasis=0x80000;state.oscillator.rate=0x10000;state.oscillator.waveform=0x4f51a;state.oscillator.contour=0x400000;
   for(auto* owner:{fo.get(),go.get()})assert(owner->restoreClassicChorus(waves,rings,{0x80000,0x80400},state)==wo::Status::applied);fv.classicChorusContext=ch::Context{};fv.classicChorusContext->memory=actual;}
  if(phaser){eq::State state;state.X(0x37)=state.Y(0x37)=state.Y(0x3d)=0x400000;state.X(0x43)=0x40000;state.Y(0x46)=0x400000;state.X(0x47)=0x334;state.X(0x4a)=0x80002;state.Y(0x4a)=0x8001a;state.X(0x4b)=0x200000;state.Y(0x4b)=0x100000;state.X(0x4c)=state.X(0x4d)=0x100000;state.Y(0x4d)=0x400000;
   for(auto* owner:{fo.get(),go.get()})assert(owner->restoreClassicEqPhaser(equalizer(),waves,ss.single.partYAddress,state)==wo::Status::applied);fv.classicEqPhaserNull.reset();fv.classicEqPhaserContext=eq::Context{};fv.classicEqPhaserContext->lfoShift4856B=4;fv.classicEqPhaserContext->memory=actual;}
  if(classic){cd::Ring ring;ring.cursor=64;for(unsigned i=0;i<cd::Ring::count;++i)ring.words[i]=actual.at(0x90000+i);cd::State state;state.modeX64=1;state.wetX63=0x300000;state.dryY63=0x7fffff;state.timeX65=0x200000;state.maximumY65=0x7f0000;state.currentY66=state.targetX66=0x200000;state.history[0].delayHigh=state.history[1].delayHigh=32768;state.filter.feedback=0x400000;state.oscillator.waveform=0x4f51a;
   for(auto* owner:{fo.get(),go.get()})assert(owner->restoreClassicDelay(waves,ring,0x90000,state)==wo::Status::applied);fv.classicDelayContext=cd::Context{};fv.classicDelayContext->enabled46D91=1;fv.classicDelayContext->rate484B5=0x400000;fv.classicDelayContext->memory=actual;
   rv::Ring reverbRing;for(unsigned i=0;i<rv::Ring::count;++i)reverbRing.words[i]=actual.at(0x80000+i);rv::State reverbState;reverbState.common.wetX63=0x300000;reverbState.common.dryY63=0x7fffff;reverbState.common.modeX64=-1;reverbState.common.timeX65=0x200000;reverbState.common.stampY6F=1;reverbState.common.filter.feedback=0x400000;reverbState.cursorY64=13;const auto resource=reverb();assert(rv::profile(reverbState,resource,1)&&rv::decay(reverbState,resource,0x500000)&&rv::damping(reverbState,resource,0x400000));
   for(auto* owner:{fo.get(),go.get()})assert(owner->restoreClassicReverb(resource,reverbRing,0x80000,ss.single.partYAddress+0x1b,reverbState)==wo::Status::applied);fv.classicReverbNull.reset();fv.classicReverbContext=rv::Context{};fv.classicReverbContext->common.rate484B5=0x400000;fv.classicReverbContext->common.rampYB48=1024;fv.classicReverbContext->common.memory=actual;fv.classicReverbContext->enabled46D92=1;fv.classicReverbContext->coefficients={0,0x400000,0,0,0x400000,0,0,7,3};}
  wo::Stereo input{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<64;++i)input[ch][i]=fixture.input[ch][i];wo::Result got,want;
  const auto untouched=fixture.heap;auto bad=fv;bad.coefficients={};got.words[0].fill(977);assert(full->process(input,bad,*fo,got)==wo::Status::missingCoefficient&&fixture.heap==untouched&&got.words[0][0]==977&&full->combMemoryGraph()->snapshot().records[14].words[2]==0);
  bad=fv;bad.raw511LateDelayContext->memory=reference;assert(full->process(input,bad,*fo,got)==wo::Status::missingMemory&&fixture.heap==untouched);
  bad=fv;bad.filterbankCombMemoryContext.reset();assert(full->process(input,bad,*fo,got)==wo::Status::invalidInput&&fixture.heap==untouched);
  bad=fv;bad.filterbankCombMemoryContext->precedingOwner=&fixture;assert(full->process(input,bad,*fo,got)==wo::Status::invalidInput&&fixture.heap==untouched);
  bad=fv;bad.filterbankCombMemoryContext->precedingWord=[](const void*,unsigned)noexcept->std::optional<int>{return {};};assert(full->process(input,bad,*fo,got)==wo::Status::invalidInput&&fixture.heap==untouched);
  auto negative=std::make_unique<wo::Runtime>(*gold);auto no=std::make_unique<wo::SingleOutputOwner>(*go);auto staleHeap=fixture.heap;cd::Memory stale{staleHeap.data(),actual.base,staleHeap.size()};
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned vector=0;vector<16;++vector){
   auto context=fixture.context;context.memory=reference;for(unsigned i=0;i<context.liveXCount;++i)if(context.liveX[i].address==0x1f48)context.liveX[i].value=fv.program.reload;
   c::Audio prepared{};assert(prefix.stage(fixture.resource,context,fixture.input,prepared)==c::Status::applied);prefix.commit();wo::Stereo expectedInput{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<64;++i)expectedInput[ch][i]=prepared[ch][i];
   auto gv=fv;gv.filterbankCombMemoryContext.reset();gv.raw511LateDelayContext->memory=reference;if(gv.modernChorusContext)gv.modernChorusContext->memory=reference;if(gv.classicChorusContext)gv.classicChorusContext->memory=reference;if(gv.classicEqPhaserContext)gv.classicEqPhaserContext->memory=reference;if(gv.classicDelayContext)gv.classicDelayContext->memory=reference;if(gv.classicReverbContext)gv.classicReverbContext->common.memory=reference;
   for(unsigned i=0;i<context.liveXCount;++i)if(context.liveX[i].address==0x1f48)gv.program.reload=context.liveX[i].value;
   assert(gold->process(expectedInput,gv,*go,want)==wo::Status::applied);
   if(vector==0){auto nv=gv;nv.raw511LateDelayContext->memory=stale;if(nv.modernChorusContext)nv.modernChorusContext->memory=stale;if(nv.classicChorusContext)nv.classicChorusContext->memory=stale;if(nv.classicEqPhaserContext)nv.classicEqPhaserContext->memory=stale;if(nv.classicDelayContext)nv.classicDelayContext->memory=stale;if(nv.classicReverbContext)nv.classicReverbContext->common.memory=stale;wo::Result nr;assert(negative->process(expectedInput,nv,*no,nr)==wo::Status::applied);assert((nr.words!=want.words)==(scenario!=4));}
   assert(full->process(input,fv,*fo,got)==wo::Status::applied);assert(got.words==want.words&&fixture.heap==goldHeap&&got.program.reload==want.program.reload);assert(got.filterbankCombMemoryContext&&!got.filterbankCombMemoryContext->precedingWord);if(got.modernChorusContext)assert(!got.modernChorusContext->precedingWord&&!got.modernChorusContext->precedingOwner);
   if(got.classicChorusContext)assert(!got.classicChorusContext->priorCombWrites&&!got.classicChorusContext->priorEqPhaserWrites);if(got.classicEqPhaserContext)assert(!got.classicEqPhaserContext->priorCombWrites);if(got.classicDelayContext)assert(!got.classicDelayContext->priorCombWrites);if(got.classicReverbContext)assert(!got.classicReverbContext->common.priorCombWrites);
   assert(prefix.refreshOwnedMemory(reference));for(unsigned i=0;i<c::nodes;++i)assert(full->combMemoryGraph()->snapshot().records[i].words==prefix.graph()->snapshot().records[i].words);assert(full->combMemoryGraph()->snapshot().buffers[4].words==prefix.graph()->snapshot().buffers[4].words);
   wo::Stereo epoch;assert(fo->finishEpoch(epoch)==wo::Status::applied&&go->finishEpoch(epoch)==wo::Status::applied);
  }
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 }
 std::cout<<"PASS canonical Comb→EQ/Phaser→Classic/modern Chorus→Delay→Reverb→Raw511 serialized publication equivalence, all heap aliases, context lifetimes, rollback and allocation-free processing\n";
}

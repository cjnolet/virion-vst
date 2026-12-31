#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_main_graph_plan.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace r=virion::ti2::classic_reverb;namespace wo=virion::ti2::word_output;
static wo::Resources outputResources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};return r;}
static wo::Setup setup(){wo::Setup s;s.sampleRate=48000;s.owner=32;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.highpass={4194304,0,0};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;}
static wo::Visit visit(){wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};v.owner=32;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=0x33ae;v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};return v;}
static r::Resources syntheticContractFixture(){r::Resources r;for(auto& g:r.geometry){g.fill(1);g[35]=0;g[36]=5;g[37]=-8;g[38]=17;g[39]=29;g[40]=41;g[41]=53;g[42]=6000;}for(auto& c:r.curve)for(unsigned i=0;i<c.size();++i)c[i]=int(std::min(i*0x100000u,0x7fffffu));for(unsigned i=0;i<r.dampingCurve.size();++i)r.dampingCurve[i]=int(i*0x3ffffu);return r;}
int main(int argc,char** argv){assert(argc==1||argc==2);auto resources=syntheticContractFixture();
 if(argc==2){std::ifstream file(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});const auto parsed=r::Resources::parse(bytes.data(),bytes.size());assert(parsed);resources=*parsed;
 assert(!r::Resources::parse(nullptr,bytes.size()));assert(!r::Resources::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!r::Resources::parse(bytes.data(),bytes.size()));bytes.pop_back();bytes[4]^=1;assert(!r::Resources::parse(bytes.data(),bytes.size()));}
 auto ring=std::make_unique<r::Ring>();for(unsigned i=0;i<r::Ring::count;++i)ring->words[i]=int(i*377u%2000000)-1000000;
 r::State state;state.common.wetX63=0x300000;state.common.dryY63=0x7fffff;state.common.modeX64=-1;state.common.timeX65=0x200000;state.common.stampY6F=1;state.common.filter.feedback=0x400000;state.cursorY64=13;
 assert(r::profile(state,resources,1));assert(r::decay(state,resources,0x500000));assert(r::damping(state,resources,0x400000));
 r::Context context;context.common.rate484B5=0x400000;context.common.rampYB48=1024;context.enabled46D92=1;context.coefficients={0,0x400000,0,0,0x400000,0,0,7,3};
 r::Owner owner;assert(owner.restore(*ring,0x80000,state));r::Owner independent=owner;r::Stereo audio{};for(unsigned i=0;i<64;++i){audio[0][i]=int(i)*513-13000;audio[1][i]=int(i)*-323+7000;}const auto input=audio;
 assert(owner.stage(resources,context,audio)==r::Status::applied);assert(owner.stagedGraph()&&owner.stagedGraph()->allWrites().size()==736);assert(owner.graph()->state().cursorY64==state.cursorY64);const auto staged=audio;auto invalid=context;invalid.common.rampYB48=0x800000;const auto before=audio;
 assert(owner.stage(resources,invalid,audio)==r::Status::invalidInput&&audio==before);owner.commit();assert(owner.graph()->state().cursorY64==state.cursorY64);
 auto retryContext=context;audio=input;auto expected=input;assert(owner.stage(resources,context,audio)==r::Status::applied);assert(independent.stage(resources,retryContext,expected)==r::Status::applied);assert(audio==expected&&audio==staged);owner.commit();assert(independent.graph()->state().cursorY64==state.cursorY64);independent.commit();assert(owner.graph()->state().cursorY64==(state.cursorY64+r::Ring::count-32)%r::Ring::count);
 auto badState=state;badState.tapX77=r::Ring::count;assert(!owner.publishActualState(badState));auto invalidRing=std::make_unique<r::Ring>(*ring);invalidRing->words[3]=0x800000;assert(!owner.restore(*invalidRing,0x80000,state));assert(!owner.restore(*ring,0x80001,state));
 const auto current=owner.graph()->state();auto nullState=current;nullState.common.modeX64=0;assert(owner.publishActualState(nullState));audio=input;assert(owner.stage(resources,context,audio)==r::Status::applied&&audio==input);assert(owner.stagedGraph()->allWrites().size()==0);owner.commit();assert(owner.graph()->allWrites().size()==0);assert(owner.graph()->ring().words==independent.graph()->ring().words);assert(owner.publishActualState(current));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<1024;++i){audio=input;assert(owner.stage(resources,context,audio)==r::Status::applied);owner.commit();}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 auto output=std::make_unique<wo::SingleOutputOwner>();auto runtime=std::make_unique<wo::Runtime>();auto rr=outputResources();auto ss=setup();assert(output->construct(rr,ss.single,{})==wo::Status::applied);assert(runtime->construct(rr,ss)==wo::Status::applied);
 static_assert(wo::Status::unsupportedRaw511LateDelay==wo::Status::unsupportedDelayReverb);static_assert(unsigned(wo::Status::unsupportedRaw511LateDelay)==11);static_assert(unsigned(virion::ti2::main_graph::Stage::raw511LateDelay)==14);static_assert(virion::ti2::main_graph::Stage::delayReverb==virion::ti2::main_graph::Stage::raw511LateDelay);
 auto raw511=visit();raw511.raw511LateDelayGate=1;wo::Result raw511Result;assert(runtime->process(input,raw511,*output,raw511Result)==wo::Status::unsupportedRaw511LateDelay);
 auto observedNull=visit();observedNull.postWatchX63=0;observedNull.postWatchY64=0;wo::Result nullResult;assert(runtime->process(input,observedNull,*output,nullResult)==wo::Status::invalidInput);observedNull.classicReverbNull=r::ImmediateNull{1,0};assert(runtime->process(input,observedNull,*output,nullResult)==wo::Status::unsupportedPostWatch);observedNull.classicReverbNull=r::ImmediateNull{0,0};assert(runtime->process(input,observedNull,*output,nullResult)==wo::Status::applied);
 assert(output->restoreClassicReverb(resources,*ring,0x80000,ss.single.partYAddress,state)==wo::Status::ownerMismatch);assert(output->restoreClassicReverb(resources,*ring,0x80000,ss.single.partYAddress+0x1b,state)==wo::Status::applied);
 auto delayRing=std::make_unique<virion::ti2::classic_delay::Ring>();virion::ti2::classic_delay::State delayState;delayState.modeX64=1;delayState.dryY63=0x7fffff;delayState.timeX65=0x200000;delayState.maximumY65=0x7f0000;delayState.stampY6F=1;delayState.oscillator.waveform=0x334;virion::ti2::lfo_words::Resources waves;
 assert(output->restoreClassicDelay(waves,*delayRing,0x88000,delayState)==wo::Status::applied);auto v=visit();v.classicReverbContext=context;v.classicDelayContext=context.common;
 wo::Result result;result.words[0][0]=713;auto failure=v;failure.coefficients={};const auto reverbBefore=output->classicReverb()->ring().words;assert(runtime->process(input,failure,*output,result)==wo::Status::missingCoefficient&&result.words[0][0]==713);assert(output->classicReverb()->ring().words==reverbBefore&&output->classicReverb()->state().cursorY64==state.cursorY64&&output->classicDelay()->ring().cursor==0);
 assert(runtime->process(input,v,*output,result)==wo::Status::applied);assert(result.classicReverbContext&&result.classicDelayContext);assert(output->classicReverb()->state().cursorY64==(state.cursorY64+r::Ring::count-32)%r::Ring::count&&output->classicDelay()->ring().cursor==virion::ti2::classic_delay::Ring::count-64);
 auto successor=std::make_unique<wo::Runtime>();ss.generation=2;assert(successor->construct(rr,ss)==wo::Status::applied);v.generation=2;assert(successor->process(input,v,*output,result)==wo::Status::applied);assert(output->classicReverb()->state().cursorY64==(state.cursorY64+r::Ring::count-64)%r::Ring::count);
 // Ordered transactions cover real physical aliases, including writes from
 // the first owner's neighboring AGU region into the second owner's ring.
 // The later raw511 graph aliases both earlier effect allocations. Its
 // journal must read actual Reverb stores, then Delay stores, and its commit
 // must refresh both caches even when the Reverb visit takes its null path.
 ss.graph.raw511LateDelay=wo::Branch::present;ss.raw511LateDelay.emplace();
 ss.raw511LateDelay->channels[0]={0x78000,{{0x7c000,1021,0x7c000,1022,0,0,0,0}}};
 ss.raw511LateDelay->channels[1]={0x78010,{{0x80000,1021,0x80000,1022,0,0,0,0}}};
 auto aliasOutput=std::make_unique<wo::SingleOutputOwner>();auto aliasRuntime=std::make_unique<wo::Runtime>();ss.generation=1;assert(aliasOutput->construct(rr,ss.single,{})==wo::Status::applied&&aliasRuntime->construct(rr,ss)==wo::Status::applied);
 std::vector<int> heap(0x20000);for(unsigned i=0;i<heap.size();++i)heap[i]=int(i*919u%4000000)-2000000;
 for(const auto& allocation:ss.raw511LateDelay->channels)for(unsigned i=0;i<8;++i)heap[allocation.identity-0x70000+i]=allocation.descriptor[i];
 for(unsigned i=0;i<delayRing->count;++i)delayRing->words[i]=heap[0x10000+i];for(unsigned i=0;i<ring->count;++i)ring->words[i]=heap[0xc000+i];
 delayState.history[0].delayHigh=40000;delayState.history[1].delayHigh=40000;delayState.stampY6F=0;delayState.currentY66=0x200000;delayState.targetX66=0x200000;delayState.wetX63=0x300000;delayState.filter.feedback=0x400000;delayState.oscillator.waveform=0x4f51a;
 assert(aliasOutput->restoreClassicDelay(waves,*delayRing,0x80000,delayState)==wo::Status::applied);assert(aliasOutput->restoreClassicReverb(resources,*ring,0x7c000,ss.single.partYAddress+0x1b,state)==wo::Status::applied);
 v=visit();auto aliasContext=context;aliasContext.common.rampYB48=0;aliasContext.common.enabled46D91=1;aliasContext.common.memory=virion::ti2::classic_delay::Memory{heap.data(),0x70000,heap.size()};v.classicDelayContext=aliasContext.common;v.classicReverbContext=aliasContext;v.raw511LateDelayGate=0x10000;virion::ti2::raw511_late_delay::Context raw511Context;raw511Context.memory=*aliasContext.common.memory;v.raw511LateDelayContext=raw511Context;failure=v;failure.coefficients={};const auto beforeHeap=heap;
 assert(aliasRuntime->process(input,failure,*aliasOutput,result)==wo::Status::missingCoefficient&&heap==beforeHeap);assert(aliasOutput->classicDelay()->ring().cursor==0&&aliasOutput->classicReverb()->state().cursorY64==state.cursorY64);
 assert(aliasRuntime->process(input,v,*aliasOutput,result)==wo::Status::applied);
 for(unsigned i=0;i<delayRing->count;++i)assert(aliasOutput->classicDelay()->ring().words[i]==heap[0x10000+i]);for(unsigned i=0;i<ring->count;++i)assert(aliasOutput->classicReverb()->ring().words[i]==heap[0xc000+i]);
 auto nullReverb=aliasOutput->classicReverb()->state();nullReverb.common.modeX64=0;assert(aliasOutput->publishClassicReverbState(nullReverb));assert(aliasRuntime->process(input,v,*aliasOutput,result)==wo::Status::applied);for(unsigned i=0;i<ring->count;++i)assert(aliasOutput->classicReverb()->ring().words[i]==heap[0xc000+i]);
 auto copiedOutput=std::make_unique<wo::SingleOutputOwner>(*aliasOutput);heap[0xc000]^=1;assert(copiedOutput->classicReverb()->ring().words[0]!=heap[0xc000]);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;for(unsigned i=0;i<128;++i)assert(aliasRuntime->process(input,v,*aliasOutput,result)==wo::Status::applied);allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 virion::ti2::part_control::PartSnapshot constructed;constructed.originalR1=ss.single.partYAddress-0x169;constructed.x[0x40+0x63]=31;assert(copiedOutput->constructClassicCells(constructed));assert(!copiedOutput->classicDelay()&&!copiedOutput->classicReverb());assert(aliasOutput->classicDelay()&&aliasOutput->classicReverb());assert(constructed.y[0x40+0x64]==0&&constructed.y[0x40+0x7f]==0&&constructed.x[0x40+0x63]==31);

 // A failed full refresh may partially replace scratch, but must preserve the
 // published owner and permit an exact retry against a fresh scratch owner.
 r::Owner retried,fresh;assert(retried.restore(*ring,0x80000,state)&&fresh.restore(*ring,0x80000,state));
 std::vector<int> backing(ring->words.begin(),ring->words.end());auto retry=context;
 retry.common.memory=r::Memory{backing.data(),0x80000,backing.size()};
 auto rejected=input;const auto last=backing.back();backing.back()=0x800000;
 assert(retried.stage(resources,retry,rejected)==r::Status::invalidInput&&rejected==input);
 retried.commit();assert(retried.graph()->ring().words==ring->words&&retried.graph()->state().cursorY64==state.cursorY64);
 backing.back()=last;auto freshContext=retry;auto retriedAudio=input;auto freshAudio=input;
 assert(retried.stage(resources,retry,retriedAudio)==r::Status::applied);
 assert(fresh.stage(resources,freshContext,freshAudio)==r::Status::applied&&retriedAudio==freshAudio);
 retried.commit();fresh.commit();assert(retried.graph()->ring().words==fresh.graph()->ring().words);
 assert(retry.coefficients==freshContext.coefficients);
 std::cout<<(argc==2?"Original private resources; ":"Synthetic contract fixture; ")<<"PASS Reverb resources, actual subregion guards, retained histories, independent copies, shared part owner, simultaneous Delay/Reverb, late POSTMIX and full-refresh rollback/retry and1024 allocation-free visits; Graph bytes="<<sizeof(r::Graph)<<" Owner bytes="<<sizeof(r::Owner)<<'\n';
}

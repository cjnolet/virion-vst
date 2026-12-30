#include "virion/ti2_word_output_runtime.hpp"
#include <memory>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <vector>
namespace n=virion::ti2::raw511_late_delay;
namespace wo=virion::ti2::word_output;
static wo::Resources outputResources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};return r;}
static wo::Setup setup(){wo::Setup s;s.sampleRate=48000;s.owner=32;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::present,0};s.highpass={4194304,0,0};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;}
static wo::Visit visit(){wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};v.owner=32;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=0x33ae;v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};return v;}

int main(){
 const auto p=n::produce(1849688,0);assert(p&&p->delay==0&&p->capacity>0);assert(!n::produce(8388608,0));
 std::vector<int> heap(0x20000,17);n::State state;for(unsigned ch=0;ch<2;++ch)state.channels[ch]={0x74000+ch*16,{{int(0x80000+ch*0x8000),1021,int(0x80000+ch*0x8000),1022,0,0,0,0}}};
 n::Transaction owner,next;assert(owner.restore(state));n::Context context;context.memory={heap.data(),0x80000,heap.size()};n::Stereo audio{};for(auto& ch:audio)ch.fill(23);const auto initial=heap;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto done=owner.process(next,context,0,audio);assert(done==n::Status::applied);allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);assert(heap==initial);for(const auto& ch:audio)for(auto v:ch)assert(v==23);next.commit();assert(heap!=initial);assert(context.activity1F48==0x89d);
 n::State null;n::Transaction nullOwner;assert(nullOwner.restore(null));for(auto& ch:audio)ch.fill(42);assert(nullOwner.process(next,context,0,audio)==n::Status::applied);for(const auto& ch:audio)for(auto v:ch)assert(v==0);assert(!next.writes().size());
 context.memory={};assert(owner.process(next,context,0,audio)==n::Status::invalidInput);
 auto rr=outputResources();auto ss=setup();ss.raw511LateDelay=state;
 auto runtime=std::make_unique<wo::Runtime>();auto output=std::make_unique<wo::SingleOutputOwner>();
 assert(runtime->construct(rr,ss)==wo::Status::applied&&output->construct(rr,ss.single,{})==wo::Status::applied);
 auto v=visit();v.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};v.raw511LateDelayGate=0x10000;context.memory={heap.data(),0x80000,heap.size()};v.raw511LateDelayContext=context;
 wo::Result result;result.words[0][0]=731;auto failure=v;failure.coefficients={};const auto frozen=heap;
 assert(runtime->process(audio,failure,*output,result)==wo::Status::missingCoefficient&&heap==frozen&&result.words[0][0]==731);assert(runtime->raw511LateDelayState().channels[0].descriptor==state.channels[0].descriptor);
 assert(runtime->process(audio,v,*output,result)==wo::Status::applied&&heap!=frozen&&result.raw511LateDelayContext);
 assert(runtime->raw511LateDelayState().channels[0].descriptor[0]==state.channels[0].descriptor[0]+64);
 v.raw511LateDelayGate=0;assert(runtime->process(audio,v,*output,result)==wo::Status::applied&&result.raw511LateDelayContext);const auto afterTrailing=heap;v.raw511LateDelayContext.reset();assert(runtime->process(audio,v,*output,result)==wo::Status::applied&&heap==afterTrailing&&!result.raw511LateDelayContext);

 // Actual allocation descriptors in the aperture override stale snapshots;
 // all256 audio stores plus four cursor stores remain unpublished together.
 {
  std::vector<int> physicalHeap(0x20000,17);n::State physicalState;
  for(unsigned ch=0;ch<2;++ch){auto& a=physicalState.channels[ch];a.identity=0x9f000+ch*16;const int base=int(0x80000+ch*0x8000),second=int(0x90000+ch*0x4000);a.descriptor={base,32765,base,32766,second,1021,second,1022};for(unsigned i=0;i<8;++i)physicalHeap[a.identity-0x80000+i]=a.descriptor[i];physicalHeap[a.identity-0x80000]+=64;}
  n::Transaction physicalOwner,pending;assert(physicalOwner.restore(physicalState));n::Context current;current.memory={physicalHeap.data(),0x80000,physicalHeap.size()};n::Stereo words;for(auto& channel:words)channel.fill(29);const auto frozen=physicalHeap;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(physicalOwner.process(pending,current,0,words)==n::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&pending.writes().size()==260&&physicalHeap==frozen);
  for(unsigned ch=0;ch<2;++ch)assert(pending.state().channels[ch].descriptor[0]==physicalState.channels[ch].descriptor[0]+128);
  pending.commit();for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<8;++i)assert(physicalHeap[physicalState.channels[ch].identity-0x80000+i]==pending.state().channels[ch].descriptor[i]);
  auto partial=current;partial.memory={physicalHeap.data()+0x1f004,0x9f004,4};const auto unchanged=words;assert(physicalOwner.process(pending,partial,0,words)==n::Status::missingMemory&&words==unchanged);
 }
 std::cout<<"PASS synthetic Raw511 contract; no original-resource claim\n";
}

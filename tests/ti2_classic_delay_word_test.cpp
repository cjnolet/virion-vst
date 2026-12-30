#include "virion/ti2_word_output_runtime.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <fstream>
#include <vector>
namespace c=virion::ti2::classic_delay;namespace wo=virion::ti2::word_output;
static wo::Resources resources(){wo::Resources r;r.volume.hasSustainSlope=true;for(unsigned i=0;i<33;++i){r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);r.postmix.master[i]=int(std::int64_t(i)*8388607/32);}r.postmix.descriptorCount=2;r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:r.postmix.route)route={0x451ec4,0,1};return r;}
static wo::Setup setup(){wo::Setup s;s.sampleRate=48000;s.owner=32;s.generation=1;s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};s.highpass={4194304,0,0};s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};return s;}
int main(int argc,char** argv){
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});assert(c::Resources::parse(bytes.data(),bytes.size()));for(unsigned i=0;i<32;++i){auto bad=bytes;bad[i]^=1;assert(!c::Resources::parse(bad.data(),bad.size()));}assert(!c::Resources::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!c::Resources::parse(bytes.data(),bytes.size()));}

 auto ring=std::make_unique<c::Ring>();ring->cursor=17;for(unsigned i=0;i<c::Ring::count;++i)ring->words[i]=int((i*71423u)&0xffffffu)-8388608;
 c::State state;state.modeX64=0x10000;state.wetX63=0x300000;state.dryY63=0x7fffff;state.timeX65=0x400000;state.maximumY65=0x7f0000;state.stampY6F=1;state.rightY6B=0x400000;state.filter={0x100000,0x100000,0x200000};state.oscillator.waveform=0x4f51a;state.oscillator.contour=0x400000;
 const auto initialState=state;
 virion::ti2::lfo_words::Resources lfo;c::Context context{1,0x400000,0,0,0,1024,0,4,{}};
 auto owner=std::make_unique<c::Owner>();assert(owner->restore(*ring,0x80000,state));auto copy=std::make_unique<c::Owner>(*owner);const auto first=owner->graph()->ring().cursor;c::Stereo audio{};audio[0].fill(1000000);audio[1].fill(-500000);auto input=audio;
 assert(owner->stage(lfo,context,audio)==c::Status::applied);assert(owner->graph()->ring().cursor==first);assert(owner->stagedGraph()&&owner->stagedGraph()->allWrites().size()==128);owner->commit();assert(!owner->stagedGraph());assert(owner->graph()->ring().cursor!=first&&copy->graph()->ring().cursor==first);
 const auto after=owner->graph()->ring().cursor;auto invalidLfo=lfo;invalidLfo.sine[1]=8388608;auto invalidAudio=input;assert(owner->stage(invalidLfo,context,invalidAudio)==c::Status::invalidInput&&invalidAudio==input);
auto badContext=context;badContext.lfoShift4856B=8;auto bad=audio;assert(owner->stage(lfo,badContext,bad)==c::Status::invalidInput&&bad==audio);owner->commit();assert(owner->graph()->ring().cursor==after);
 auto invalid=*ring;invalid.cursor=c::Ring::count;assert(!copy->restore(invalid,0x80000,state));assert(!copy->restore(*ring,0x80001,state));state.modeX64=-1;assert(copy->restore(*ring,0x80000,state));bad=input;assert(copy->stage(lfo,context,bad)==c::Status::unsupportedReverb&&bad==input);state.modeX64=0;assert(copy->restore(*ring,0x80000,state));assert(copy->stage(lfo,context,bad)==c::Status::applied&&bad==input);

 // Neighbor writes and the owned payload publish in the same delayed commit.
 std::vector<int> aperture(0x18000,0);for(unsigned i=0;i<c::Ring::count;++i)aperture[0x8000+i]=ring->words[i];
 auto physical=context;physical.memory=c::Memory{aperture.data(),0x78000,aperture.size()};state.modeX64=0x10000;state.timeX65=1;state.rightY6B=0;state.depthX69=0x7fffff;state.targetX66=state.currentY66=0x7f0000;state.stampY6F=0;state.history[0].delayHigh=40000;state.history[1].delayHigh=40000;
 assert(copy->restore(*ring,0x80000,state));const auto unchanged=aperture;auto pending=input;const auto neighborStatus=copy->stage(lfo,physical,pending);assert(neighborStatus==c::Status::applied||neighborStatus==c::Status::missingMemory);assert(aperture==unchanged);
 // Explicit receiver publications preserve the retained audio owner.
 auto updated=owner->graph()->state();updated.feedbackY6A=123;assert(owner->publishActualState(updated));assert(owner->graph()->ring().cursor==after&&owner->graph()->state().feedbackY6A==123);
 state=initialState;
 auto r=resources();auto s=setup();auto runtime=std::make_unique<wo::Runtime>();auto output=std::make_unique<wo::SingleOutputOwner>();assert(runtime->construct(r,s)==wo::Status::applied);assert(output->construct(r,s.single,{})==wo::Status::applied);state.modeX64=0x10000;assert(output->restoreClassicDelay(lfo,*ring,0x80000,state)==wo::Status::applied);
 wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};v.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};v.owner=32;v.generation=1;v.commonGain=0x400000;v.silence.countdown=1;v.program.voices=1;v.program.deadline=v.program.reload=0x33ae;v.patchVolumeCoordinate=0x500000;v.decrement=64;v.coefficients.values[0]={0x520b7,0};v.classicDelayContext=context;
 wo::Result result;const auto before=output->classicDelay()->ring().cursor;auto failure=v;failure.patchVolumeCoordinate.reset();assert(runtime->process(input,failure,*output,result)==wo::Status::invalidInput);assert(output->classicDelay()->ring().cursor==before);
 failure=v;failure.coefficients.values[0].address=0x520b8; // late POSTMIX coefficient failure after Delay stage
 assert(runtime->process(input,failure,*output,result)==wo::Status::missingCoefficient);assert(output->classicDelay()->ring().cursor==before);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<256;++i){assert(runtime->process(input,v,*output,result)==wo::Status::applied);wo::Stereo epoch;assert(output->finishEpoch(epoch)==wo::Status::applied);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);assert(result.classicDelayContext);
 auto outputCopy=std::make_unique<wo::SingleOutputOwner>(*output);const auto copied=outputCopy->classicDelay()->ring().cursor;assert(runtime->process(input,v,*output,result)==wo::Status::applied);assert(outputCopy->classicDelay()->ring().cursor==copied);
 auto second=s;second.owner=33;auto successor=std::make_unique<wo::Runtime>();assert(successor->construct(r,second)==wo::Status::applied);v.owner=33;const auto sharedBefore=output->classicDelay()->ring().cursor;assert(successor->process(input,v,*output,result)==wo::Status::applied&&output->classicDelay()->ring().cursor!=sharedBefore);
 std::cout<<"PASS Classic Delay retained physical part, old/new graph sharing, staged/late rollback, copy isolation and no processing allocations\n";
}

#pragma once
#include "ti2_canonical_source_init.hpp"
#include "ti2_oscillator_source_init.hpp"
#include "ti2_shared_noise_owner.hpp"
#include "ti2_filter_coefficient_owner.hpp"
#include "ti2_canonical_control_receivers.hpp"

namespace virion::ti2::canonical_source_init {
namespace detail {
template<class Read>struct IO {
 const Read& original;Journal& writes;Status status=Status::applied;
 std::optional<Word> read(Space space,unsigned at)noexcept {
  if(status!=Status::applied)return {};if(at>0xbffff){status=Status::invalidAddress;return {};}
  if(auto value=writes.latest(wave_cache::key(space,at)))return value;
  const auto value=original(space,at);if(!value||!wave_cache::word(*value)){status=Status::missingWord;return {};}return value;
 }
 Word get(Space space,unsigned at)noexcept {const auto value=read(space,at);return value?*value:0;}
 bool put(Space space,unsigned at,Word value)noexcept {
  if(status!=Status::applied)return false;if(at>0xbffff||!wave_cache::word(value)){status=Status::invalidAddress;return false;}
  if(!writes.stage(wave_cache::key(space,at),value)){status=Status::capacity;return false;}return true;
 }
 std::optional<I> curve(unsigned atY,I coordinate)noexcept {
  const auto at=dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);
  if(at<0||at>=0xbffff){status=Status::invalidAddress;return {};}
  if(!put(Space::y,0x4847a,Word(atY)))return {};
  const auto first=read(Space::y,unsigned(at)),second=read(Space::y,unsigned(at)+1);if(!first||!second)return {};
  return dsp_lab::runtime::interpolateSigned24Accumulator(*first,*second,Word((std::uint64_t(coordinate)&0xffffffu)>>1));
 }
};
template<class Access,unsigned Count>struct CurveView {
 Access* io=nullptr;unsigned first=0,partY=0;Space space=Space::y;bool interpolation=true;
 constexpr std::size_t size()const noexcept{return Count;}
 Word operator[](std::size_t index)const noexcept {
  if(index>=Count){io->status=Status::invalidAddress;return 0;}
  if(interpolation)io->put(Space::y,0x4847a,Word(partY));
  return io->get(space,first+unsigned(index));
 }
};
template<class Access>struct LfoResources {
 CurveView<Access,129> sine;CurveView<Access,110> exponential;CurveView<Access,5> inverse;
 Access* access=nullptr;bool extended=true;
 LfoResources(Access& io,unsigned partY)noexcept:
  sine{&io,0x40082,partY},exponential{&io,0x4696d,partY},inverse{&io,0x48481,partY},
  access(&io){}
 // P4F579 uses the current low16 selector as a physical descriptor index.
 // Matrix aliases can select beyond the loader's ordinary64 records. Read
 // both descriptor and sample words from this transaction's canonical epoch.
 std::optional<I> customSample(unsigned wave,Word warped)const noexcept {
  if(!access||wave>0xffff)return {};
  const auto first=access->read(Space::y,0x40002+2*wave),second=access->read(Space::y,0x40003+2*wave);
  if(!first||!second)return {};
  const auto coordinate=lfo_words::customCoordinate({{*first,*second}},warped);
  const auto address=dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);
  if(address<0||address>=0xbffff){access->status=Status::invalidAddress;return {};}
  const auto a=access->read(Space::x,unsigned(address)),b=access->read(Space::x,unsigned(address)+1);
  if(!a||!b)return {};
  return dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(coordinate)&0xffffffu)>>1));
 }
};
struct LfoReturn {I accumulator=0;unsigned r5=0,n5=0;};
// P359/P360/P376 and P4F7C2/P4F7CA. The final two calls target retained
// shared part-state cells rather than physical voice cells. This preserves
// their distinct trigger gates, output accumulators and scratch stores.
template<class Read>bool initializeLfo(IO<Read>& io,unsigned part,unsigned partY,unsigned physical,
 unsigned lane,bool shared,I& accumulator,unsigned& actualR5,unsigned& actualN5)noexcept {
 const unsigned offset=shared?0:12+3*lane,baseX=shared?part-0x22+8*lane:physical+offset,
  baseY=shared?partY-0x22+8*lane:physical+offset,descriptor=part-0x27+8*lane,descriptorY=partY-0x27+8*lane;
 if(!shared&&lane==2&&!io.put(Space::y,physical+0x12,-0x100000))return false;
 const auto trigger=io.get(Space::x,0x49238);if(io.status!=Status::applied)return false;
 if(!shared&&trigger<0)return true;
 lfo_words::State state{io.get(Space::x,baseX),io.get(Space::y,baseY),io.get(Space::x,baseX+1),io.get(Space::y,baseY+1),io.get(Space::x,baseX+2),io.get(Space::y,baseY+2)};
 const auto flags=io.get(Space::y,descriptorY+1),clock=io.get(Space::y,descriptorY+3);
 if(!shared){
  const auto peer=io.get(Space::x,physical+0x30),control=io.get(Space::y,physical+0x30);
  if(control>=0){
   const auto mode=io.get(Space::x,part+0x118),previous=io.get(Space::y,physical+0x2e),initial=io.get(Space::x,descriptor+6);
   state.phase=mode<=(control>0?0x20000:0x10000)||(bits(flags)&0x40000u)||clock?initial:previous;
   state.phaseHistory=io.get(Space::y,descriptorY+6);state.waveHistory=io.get(Space::x,descriptor+7);state.randomHistory=io.get(Space::y,descriptorY+7);
   if(!io.put(Space::x,baseX+1,state.phase)||!io.put(Space::y,baseY+1,state.phaseHistory)||!io.put(Space::x,baseX+2,state.waveHistory)||!io.put(Space::y,baseY+2,state.randomHistory))return false;
   if(control>0&&!(bits(flags)&0x30000u)){
    const auto phase=wrap(I(state.phase)+io.get(Space::y,partY-0x28));const auto target=bits(peer)+offset;
    if(!io.put(Space::y,target+1,state.phaseHistory)||!io.put(Space::x,target+1,phase)||!io.put(Space::x,target+2,state.waveHistory)||!io.put(Space::y,target+2,state.randomHistory))return false;
   }
  }
 }
 const auto note=shared?Word(0x3c0000):io.get(Space::x,3),key=io.get(Space::x,part-8);
 actualN5=offset;actualR5=shared?baseY:physical;
 if(clock)accumulator=I(0x80000)*0x1000000;
 else if(bits(flags)&0x20000u)accumulator=I(0x7fffff)*0x1000000;
 else if(bits(flags)&0x40000u)accumulator=I(0x80000)*0x1000000;
 else {
  const auto depth=io.get(Space::y,descriptorY+4);
  const auto coordinate=I(0x469b0)*0x1000000+dsp_lab::runtime::detail::floorShiftI64<18>(2*I(depth)*(I(key)+2*I(note)-2*0x3c0000));
  const auto value=io.curve(partY+8*lane,coordinate);if(!value)return false;accumulator=*value;
  if(!(bits(flags)&0x10000u))accumulator+=32768*I(io.get(Space::x,0x4923a));
 }
 state.rateBasis=transfer(accumulator);if(!io.put(Space::x,baseX,state.rateBasis))return false;
 const bool special=(bits(flags)&0x10000u)||(bits(flags)&0x20000u);
 if(!(bits(flags)&0x10000u)&&(bits(flags)&0x20000u)&&clock)return io.status==Status::applied;
 if(special&&trigger<0)return io.status==Status::applied;
 if(special){
  if(!io.put(Space::x,0xe,Word(shared?baseX:physical))||!io.put(Space::y,0xe,Word(shared?baseY:physical)))return false;
  state.phase=-0x800000;if(!io.put(Space::x,baseX+1,state.phase))return false;
 }else if(!io.put(Space::y,0xe,Word(shared?baseX:physical)))return false;
 lfo_words::Descriptor source;source.waveform=bits(io.get(Space::x,descriptor+1));source.contour=io.get(Space::y,descriptorY);source.flags=bits(flags);
 if(source.waveform==0x4f579)source.flags=(source.flags&0xff0000u)|(bits(io.get(Space::y,partY+8*lane+1))&0xffffu);
 LfoResources<IO<Read>> resources(io,partY+8*lane);lfo_words::SourceContext noise;
 if(source.waveform==0x4f549||source.waveform==0x4f55c)noise.noise4C000=io.get(Space::x,0x4c000);
 const auto result=lfo_words::dispatchWith(state,source,state.phase,bits(note)|(special?0x20u:0),flags,&resources,&noise);
 if(!result||!result->bipolarAccumulator||io.status!=Status::applied)return false;
 accumulator=*result->bipolarAccumulator;
 if(!io.put(Space::y,baseY+1,state.phaseHistory)||!io.put(Space::x,baseX+2,state.waveHistory)||!io.put(Space::y,baseY+2,state.randomHistory))return false;
 if(!special){
  actualR5=baseY+1;
  if(source.waveform==0x4f549)++actualR5;
  if(source.waveform==0x4f55c)actualR5+=(bits(note)&0x20u)?1:2;
 }
 return io.status==Status::applied;
}

struct PhysicalWord {unsigned offset;Word oscillator_init::Physical::* member;};
inline constexpr PhysicalWord pitchX[]={{0x17,&oscillator_init::Physical::x17},{0x19,&oscillator_init::Physical::x19},{0x1a,&oscillator_init::Physical::x1A},{0x1d,&oscillator_init::Physical::x1D},{0x1e,&oscillator_init::Physical::x1E},{0x27,&oscillator_init::Physical::x27},{0x28,&oscillator_init::Physical::x28},{0x29,&oscillator_init::Physical::x29}};
inline constexpr PhysicalWord pitchY[]={{0x18,&oscillator_init::Physical::y18},{0x19,&oscillator_init::Physical::y19},{0x1e,&oscillator_init::Physical::y1E},{0x20,&oscillator_init::Physical::y20},{0x23,&oscillator_init::Physical::y23},{0x26,&oscillator_init::Physical::y26},{0x27,&oscillator_init::Physical::y27},{0x28,&oscillator_init::Physical::y28},{0x29,&oscillator_init::Physical::y29},{0x2c,&oscillator_init::Physical::y2C},{0x2e,&oscillator_init::Physical::y2E}};
struct QualityWord {unsigned offset;Word quality_owner::Physical::* member;Space space;};
inline constexpr QualityWord qualityWords[]={{0x26,&quality_owner::Physical::x26,Space::x},{0x18,&quality_owner::Physical::x18,Space::x},{0x15,&quality_owner::Physical::x15,Space::x},{0x15,&quality_owner::Physical::y15,Space::y},{0x16,&quality_owner::Physical::x16,Space::x},{0x16,&quality_owner::Physical::y16,Space::y},{0x23,&quality_owner::Physical::x23,Space::x}};
struct VoiceState {quality_owner::Physical quality;oscillator_init::Physical physical;oscillator_init::Expanded expanded;};
template<class Read>bool loadVoice(IO<Read>& io,unsigned physical,unsigned expanded,VoiceState& state)noexcept {
 if(physical>0x1ffff-0x30||expanded<0x20000||expanded>0xbffff-0x3b){io.status=Status::invalidAddress;return false;}
 for(auto field:qualityWords)state.quality.*field.member=io.get(field.space,physical+field.offset);
 for(auto field:pitchX)state.physical.*field.member=io.get(Space::x,physical+field.offset);
 for(auto field:pitchY)state.physical.*field.member=io.get(Space::y,physical+field.offset);
 for(unsigned i=0;i<state.expanded.wordCount;++i)state.expanded.at(i)=io.get(Space::x,expanded+i);
 return io.status==Status::applied;
}
template<class Read>bool storeVoice(IO<Read>& io,unsigned physical,unsigned expanded,const VoiceState& before,const VoiceState& state)noexcept {
 for(auto field:qualityWords)if(before.quality.*field.member!=state.quality.*field.member&&!io.put(field.space,physical+field.offset,state.quality.*field.member))return false;
 for(auto field:pitchX)if(before.physical.*field.member!=state.physical.*field.member&&!io.put(Space::x,physical+field.offset,state.physical.*field.member))return false;
 for(auto field:pitchY)if(before.physical.*field.member!=state.physical.*field.member&&!io.put(Space::y,physical+field.offset,state.physical.*field.member))return false;
 for(unsigned i=0;i<state.expanded.wordCount;++i)if(before.expanded.at(i)!=state.expanded.at(i)&&!io.put(Space::x,expanded+i,state.expanded.at(i)))return false;
 return io.status==Status::applied;
}
template<class Read>bool initializePitchAndNoise(IO<Read>& io,unsigned part,unsigned partY,unsigned physical,unsigned expanded,Word pitch,Word velocity)noexcept {
 namespace oi=oscillator_init;VoiceState state,peer;const auto peerPhysical=bits(io.get(Space::x,physical+0x30));
 oi::Inputs in;
 in.partX111=io.get(Space::x,part+0x111);in.partXF=io.get(Space::x,part+0xf);in.partXMinusB=io.get(Space::x,part-0xb);in.partXMinus8=io.get(Space::x,part-8);in.partXMinusA=io.get(Space::x,part-0xa);
 in.partY118=io.get(Space::y,partY+0x118);in.partYC=io.get(Space::y,partY+0xc);in.partY12=io.get(Space::y,partY+0x12);
 in.partX0=io.get(Space::x,part);in.partX1=io.get(Space::x,part+1);in.partX6=io.get(Space::x,part+6);in.partX12=io.get(Space::x,part+0x12);in.partXMinus40=io.get(Space::x,part-0x40);
 in.partY0=io.get(Space::y,partY);in.partY1=io.get(Space::y,partY+1);in.partY6=io.get(Space::y,partY+6);in.partX20=bits(io.get(Space::x,part+0x20));
 in.rateX484B7=io.get(Space::x,0x484b7);in.globalX48159=io.get(Space::x,0x48159);in.globalX4815D=io.get(Space::x,0x4815d);in.globalX48161=io.get(Space::x,0x48161);in.globalX48165=io.get(Space::x,0x48165);
 in.triggerX49238=io.get(Space::x,0x49238);in.previousX49239=io.get(Space::x,0x49239);in.sharedY30=io.get(Space::y,physical+0x30);in.registerY1=pitch;
 if(!loadVoice(io,physical,expanded,state))return false;const auto before=state;
 const bool needsPeer=in.sharedY30>0&&in.partX111!=0x20000;unsigned peerExpanded=0;
 if(needsPeer){peerExpanded=bits(io.get(Space::x,peerPhysical+0x2b));if(!loadVoice(io,peerPhysical,peerExpanded,peer))return false;}
 const auto beforePeer=peer;
 struct LiveTables {IO<Read>* io;unsigned partY;std::optional<I> lookup(I coordinate)const noexcept{return io->curve(partY,coordinate);}} tables{&io,partY};
 oi::PartState partState{io.get(Space::y,partY-0xb)};oi::Global global{io.get(Space::y,0x46ac1),io.get(Space::y,0x46ac2)};const auto beforePart=partState;const auto beforeGlobal=global;
 oi::Voice peerView;if(needsPeer)peerView={&peer.quality,&peer.physical,&peer.expanded};
 if(oi::initializePitchWith({&state.quality,&state.physical,&state.expanded},partState,in,tables,peerView)!=oi::Status::applied||io.status!=Status::applied)return false;
 if(oi::initializeNoiseWith(state.expanded,global,in,tables)!=oi::Status::applied||io.status!=Status::applied)return false;
 const bool noiseCurve=!(in.partXF==0&&beforeGlobal.y46AC1>1)&&in.triggerX49238>0&&in.partX111==0&&in.partX20!=0x50201;
 if(noiseCurve&&(!io.put(Space::x,0xe,pitch)||!io.put(Space::y,0xe,velocity)))return false;
 if(beforePart.yMinusB!=partState.yMinusB&&!io.put(Space::y,partY-0xb,partState.yMinusB))return false;
 if(beforeGlobal.y46AC1!=global.y46AC1&&!io.put(Space::y,0x46ac1,global.y46AC1))return false;
 if(!storeVoice(io,physical,expanded,before,state))return false;
 return !needsPeer||storeVoice(io,peerPhysical,peerExpanded,beforePeer,peer);
}
template<class Read>bool amplitudeVelocity(IO<Read>& io,unsigned part,unsigned partY,unsigned expanded,Word& velocity)noexcept {
 const auto depth=io.get(Space::x,part+0x2c);
 I accumulator=I(0x7f0000-(depth>=0?depth:0))*0x1000000+2*I(velocity)*depth;
 accumulator+=I(transfer(accumulator))*132096;velocity=transfer(accumulator);
 const auto curve=io.curve(partY,I(0x46d05)*0x1000000+64*I(velocity));if(!curve)return false;
 const auto lookup=I(transfer(*curve))*0x1000000;
 accumulator=dsp_lab::runtime::detail::floorShiftI64<2>(I(velocity)*0x1000000)+dsp_lab::runtime::detail::floorShiftI64<1>(lookup)+dsp_lab::runtime::detail::floorShiftI64<2>(lookup);
 if(!io.put(Space::x,expanded+0x23,transfer(accumulator)))return false;
 velocity=io.get(Space::y,3);
 if(io.get(Space::x,0x49238)>0&&!io.put(Space::x,expanded+0x2a,io.get(Space::y,0x17)))return false;
 return io.status==Status::applied;
}
} // namespace detail
// Matrix is the actual C79-only owner. It receives the current part, physical,
// expanded, forwarding read and same provisional journal, plus actual context.
// P37B per-LFO target service is a distinct call and must not run at this join.
template<class Call,class Read,class Matrix>bool initializeVoice(Call& invocation,const Read& original,Journal& output,Matrix& matrix)noexcept {
 if(invocation.entry!=0x564cb||!invocation.context.m0||!invocation.context.m1||!invocation.context.m5)return false;
 const auto linear=[](Word value){return (bits(value)&0xffffu)==0xffffu;};
 if(!linear(*invocation.context.m0)||!linear(*invocation.context.m1)||!linear(*invocation.context.m5))return false;
 auto pending=output;auto next=invocation;auto nextMatrix=matrix;detail::IO<Read> io{original,pending};
 unsigned part=bits(io.get(Space::x,0)),partY=bits(io.get(Space::y,0)),physical=bits(io.get(Space::x,2)),expanded=bits(io.get(Space::y,2));
 const auto valid=[&](){return part>=0x40&&part<=0xbffff-0x126&&partY>=0x40&&partY<=0xbffff-0x126&&physical<=0x1ffff-0x32&&expanded>=0x20000&&expanded<=0xbffff-0x3b;};
 if(!valid()||physical!=invocation.physical||io.status!=Status::applied)return false;
 std::array<Word,4> noise{};for(unsigned i=0;i<4;++i)noise[i]=io.get(Space::x,0x4c000+i);I accumulator=0;
 const auto seed=shared_noise::randomizeFilterSeed(noise,&accumulator);if(!seed)return false;
 for(unsigned i=0;i<4;++i)if(!io.put(Space::x,0x4c000+i,noise[i]))return false;
 if(!io.put(Space::y,0x46ac3,*seed)||!io.put(Space::x,expanded+0xe,*seed)||!io.put(Space::x,0x4923a,io.get(Space::y,physical+0x2e)))return false;
 unsigned r5=expanded,n5=next.context.n5?bits(*next.context.n5):0;
 for(unsigned lane=0;lane<3;++lane){if(!detail::initializeLfo(io,part,partY,physical,lane,false,accumulator,r5,n5)||!io.put(Space::y,0xb+lane,transfer(accumulator)))return false;}
 for(unsigned i=7;i<=10;++i)if(!io.put(Space::y,i,0))return false;
 const auto read=[&](Space space,unsigned at){return io.read(space,at);};
 if(io.get(Space::x,part+0xb2)&&!nextMatrix(part,partY,physical,expanded,read,pending,next.context))return false;
 if(!next.context.m0||!next.context.m1||!next.context.m5||!linear(*next.context.m0)||!linear(*next.context.m1)||!linear(*next.context.m5))return false;
 part=bits(io.get(Space::x,0));partY=bits(io.get(Space::y,0));physical=bits(io.get(Space::x,2));expanded=bits(io.get(Space::y,2));if(!valid())return false;
 Word pitch=io.get(Space::x,3),velocity=io.get(Space::y,3);
 if(bits(io.get(Space::x,0x53104))!=0x00000c)return false;
 if(!detail::initializePitchAndNoise(io,part,partY,physical,expanded,pitch,velocity)||!detail::amplitudeVelocity(io,part,partY,expanded,velocity))return false;
 filter_owner::InitialState filter;for(unsigned i=0;i<14;++i)filter.expandedX11[i]=io.get(Space::x,expanded+0x11+i);
 const auto trigger=io.get(Space::x,0x49238);
 const filter_owner::Initialization controls{velocity,pitch,io.get(Space::y,partY+0x19),io.get(Space::y,partY+0x22),io.get(Space::x,part-8),io.get(Space::y,partY+0x15),io.get(Space::x,part+0x19),io.get(Space::y,partY+0x14),trigger};
 if(!filter_owner::initialize(filter,controls))return false;
 for(unsigned i=0;i<(trigger>0?14u:4u);++i)if(!io.put(Space::x,expanded+0x11+i,filter.expandedX11[i]))return false;
 if(trigger>0&&(!io.put(Space::x,expanded+0x21,0)||!io.put(Space::x,expanded+0x22,0)))return false;
 if(trigger>=0)for(unsigned lane=0;lane<4;++lane){
  if(!io.put(Space::x,physical+3*lane+1,Word(part-0x40+6*lane))||!io.put(Space::y,physical+3*lane+1,0))return false;
  if(trigger>0&&!io.put(Space::x,physical+3*lane,lane?0:0x1000))return false;
 }
 for(unsigned lane=0;lane<2;++lane)if(!detail::initializeLfo(io,part,partY,physical,lane,true,accumulator,r5,n5))return false;
 if(bits(io.get(Space::x,0x50c42))!=0x00000c||bits(io.get(Space::x,0x50b3c))!=0x00000c)return false;
 if(!io.put(Space::y,partY+0x126,Word(physical))||io.status!=Status::applied)return false;
 next.program=part;next.pitch=io.get(Space::x,3);next.velocity=io.get(Space::y,3);next.context.r5=Word(r5);next.context.n5=Word(n5);
 if(io.status!=Status::applied)return false;output=pending;invocation=next;matrix=nextMatrix;return true;
}
template<class Matrix=canonical_control::DynamicMatrixOwner>struct VoiceOwner {
 Matrix matrix{};
 // Setup binds the original C79 producer and destination receiver bank. The
 // default source owner executes it directly; no rejecting placeholder or
 // portable modulation implementation is selected for an enabled matrix.
 bool initialize(const canonical_control::Receiver& receiver,const matrix_words::Resources& resources)noexcept {
  auto next=matrix;if(!next.initialize(receiver,resources))return false;matrix=next;return true;
 }
 bool initialize(const canonical_control::Resources& resources,const ti2_control_receivers::Metadata& metadata,
                 const matrix_words::Resources& matrixResources)noexcept {
  canonical_control::Receiver receiver;if(!receiver.initialize(resources,metadata,matrixResources))return false;
  return initialize(receiver,matrixResources);
 }
 template<class Call,class Read>bool operator()(Call& invocation,const Read& read,Journal& journal)noexcept {
  return invocation.entry==0x56119?ClockOwner{}(invocation,read,journal):initializeVoice(invocation,read,journal,matrix);
 }
};
} // namespace virion::ti2::canonical_source_init

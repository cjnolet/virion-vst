#pragma once
#include "ti2_grain.hpp"
#include "ti2_wavetable_word_source.hpp"

namespace virion::ti2::grain_word {
namespace w=wavetable_word;namespace rt=dsp_lab::runtime;
using Word=w::Word;using I=w::I;using Buffer=std::array<Word,512>;
constexpr I unit=I{1}<<24;
struct ControlResources {
 std::array<Word,13> pitchWarp{};std::array<Word,129> window{};std::array<Word,33> spread{};
 static constexpr unsigned byteSize=16+175*3;
 static std::optional<ControlResources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};constexpr std::array<unsigned,4> header{{0x47525343,1,175,2}};
  for(unsigned i=0;i<4;++i)if(dsp_lab::read_unsigned_word(bytes,16,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  ControlResources r;unsigned at=0;const auto read=[&](){return Word(dsp_lab::read_signed_word(bytes+16,175*3,at++,{3,24,dsp_lab::ByteOrder::little}));};
  for(auto& v:r.pitchWarp)v=read();for(auto& v:r.window)v=read();for(auto& v:r.spread)v=read();return r;
 }
};
struct Resources {
 w::Resources wave;
 std::array<Word,13> pitchWarp{};
 std::array<Word,129> window{};
 std::array<Word,33> spread{};
 static std::optional<Resources> bind(const w::Resources& wave,const ControlResources& controls)noexcept {Resources r{wave,controls.pitchWarp,controls.window,controls.spread};if(!r.valid())return {};return r;}
 bool valid()const noexcept{if(!wave.valid())return false;for(auto v:pitchWarp)if(!w::word(v))return false;for(auto v:window)if(!w::word(v))return false;for(auto v:spread)if(!w::word(v))return false;return true;}
};
// Literal P12D exponential, called by P592D2 with exponent7 and scale2AAAAA.
inline std::optional<std::array<Word,2>> ratio(const std::array<Word,65>& exponential,Word center,Word increment)noexcept {
 if(!w::word(center)||!w::word(increment))return {};
 const I b=rt::detail::floorShiftI64<18>(2*I(center)*0x2aaaaa);
 const I exponent=rt::detail::floorShiftI64<24>(b);const auto fraction=std::uint32_t(std::uint64_t(b)&0xffffffu);
 const unsigned index=fraction>>18;for(auto v:exponential)if(!w::word(v))return {};
 I a=rt::interpolateSigned24Accumulator(exponential[index],exponential[index+1],Word((fraction&0x3ffffu)<<5));
 const unsigned shift=unsigned(14-exponent)&63u;a=shift==63?(a<0?-1:0):filterFloor(a,I{1}<<shift);a=w::wrap(a*256);
 const Word r=w::transfer(a);const Word f=w::transfer(w::wrap(256*I(r)*increment));return std::array<Word,2>{{r,f}};
}
inline Word center(const std::array<Word,13>& table,Word control,bool complex)noexcept {
 const I coordinate=2*I(0x7fffff)*control-I(complex?0x340000:0x400000)*unit;
 constexpr I octave=0xc0000;const I coarse=filterFloor(coordinate,octave*unit);const I residual=filterFloor(coordinate-coarse*octave*unit,65536);
 const unsigned index=unsigned(residual>>24);const auto fraction=Word((std::uint64_t(residual)&0xffffffu)>>1);
 return w::transfer(w::wrap(coarse*octave*unit+rt::interpolateSigned24Accumulator(table[index],table[index+1],fraction)));
}
inline Word window(const std::array<Word,129>& table,Word phase,Word first,Word second)noexcept {
 const I coordinate=64*unit+128*I(phase);const unsigned index=unsigned(filterFloor(coordinate,unit));
 const Word fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 const Word gain=w::transfer(rt::interpolateSigned24Accumulator(table[index],table[index+1],fraction));
 return w::transfer(w::wrap(I(second)*unit+2*I(gain)*(I(first)-second)));
}
struct Addresses {
 unsigned increment=0,sharpness=0,spread=0,drift=0,phase=0,half=0;
 std::array<unsigned,2> center{},ratio{},grainIncrement{},scaled{},audio{};
};
struct Construction {
 std::array<unsigned,2> pitch{};std::array<unsigned,3> shift{},sharpness{},separation{},sum{},difference{},spread{},negateSpread{};
 std::array<std::array<unsigned,5>,2> center{},ratio{},scale{},drift{};
 std::array<unsigned,9> phase{};std::array<unsigned,4> half{},window{};
 std::array<std::array<unsigned,4>,2> phaseShift{},selection{};
 std::array<std::array<unsigned,2>,2> sample{};std::array<unsigned,2> fill{};
};
inline std::optional<Construction> constructPorts(unsigned model,const std::array<unsigned,13>& ports,const Addresses& a,Word actualFillArgument)noexcept {
 if((model!=4&&model!=5)||!w::word(actualFillArgument))return {};
 for(auto at:ports)if(at>0xffffffu)return {};for(auto at:{a.increment,a.sharpness,a.spread,a.drift,a.phase,a.half})if(at>0xffffffu)return {};
 for(const auto& row:{a.center,a.ratio,a.grainIncrement,a.scaled,a.audio})for(auto at:row)if(at>0xffffffu)return {};
 Construction c;c.pitch={ports[0],a.increment};c.shift={a.increment,0xffffff,a.increment};c.sharpness={ports[8],0x590a0,a.sharpness};
 c.separation={ports[5],0x1e77,a.spread};c.sum={a.spread,ports[6],a.center[0]};c.difference={a.spread,ports[6],a.center[1]};
 c.phase={0x10000,ports[11],ports[9],a.increment,0x566c3,ports[10],a.phase,0,0x800000};c.half={a.increment,0x1f04,a.phase,a.half};
 c.spread={ports[7],0x5bc41,a.spread};c.negateSpread={a.spread,a.spread,0};c.fill={unsigned(actualFillArgument)&0xffffffu,a.audio[1]};c.window={a.phase,a.audio[0],a.audio[1],ports[12]};
 for(unsigned i=0;i<(model==5?2u:1u);++i){c.center[i]={model==4?ports[6]:a.center[i],0x1f03,a.center[i],model==4?0x400000u:0x340000u,0x7fffff};
 c.ratio[i]={a.center[i],a.increment,a.ratio[i],7,a.grainIncrement[i]};c.scale[i]={a.ratio[i],i?a.half:a.phase,a.scaled[i],0x800000,7};c.drift[i]={a.spread,a.grainIncrement[i],a.drift,0,0};c.phaseShift[i]={a.drift,a.scaled[i],a.scaled[i],0x800000};c.selection[i]={ports[3],ports[1],a.grainIncrement[i],a.sharpness};c.sample[i]={a.scaled[i],a.audio[i]};}
 return c;
}
struct State {
 w::State phase;
 std::array<Word,2> scalePrevious{{-8388608,-8388608}};
 std::array<Word,2> driftInitialize{},driftPhase{},shiftPrevious{{-8388608,-8388608}};
 bool valid()const noexcept{for(auto v:{phase.initialize,phase.phase,phase.previousAmount})if(!w::word(v))return false;for(const auto& row:{scalePrevious,driftInitialize,driftPhase,shiftPrevious})for(auto v:row)if(!w::word(v))return false;return true;}
};
struct Visit {
 unsigned identity=0,frames=0;
 std::optional<unsigned> decodedSampleBase;
 std::optional<std::array<std::array<Word,2>,2>> actualPhaseTails;
 Word pitch=0,position=0,sharpness=0,center=0,separation=0,detune=0,phaseControl=0,fmAmount=0,fmMode=0;
 Word rateY43=0,unityY17=0,rateScaleY59219=0,cacheServiceY545FD=0;
 std::optional<Word> actualFillArgument;
 std::optional<Word> formantPitchConstant,formantBaseX1E70;
 Word zeroX1F03=0,unityX1F04=0,separationScaleX1E77=0,detuneScaleX5CCAA=0,driftTokenX54146=0;
};
struct Result {
 Word increment=0,sharpness=0;
 std::array<Word,2> center{},ratio{},grainIncrement{};
 Buffer phases{},half{};
 std::array<Buffer,2> scaled{},sampled{};
 std::array<Word,2> drift{};
 std::array<w::Controls,2> selection{};
 unsigned frames=0;
};
enum class Status {applied,uninitialized,invalidInput,missingResource,missingSample};
class Graph final {
public:
 bool construct(unsigned model)noexcept{if(model<4||model>7)return false;*this=Graph{};model_=model;return true;}
 bool restore(State state)noexcept{if(!model_||!state.valid())return false;state_=state;return true;}
 unsigned model()const noexcept{return model_;}const State& state()const noexcept{return state_;}
 Status process(const Resources& resources,const Visit& v,const Buffer& input,std::array<Word,2>& actualRandom,Word& actualCacheFlags,
        w::Shared& shared,primary_word::Globals& globals,primary_control::Scratch& primaryScratch,Buffer& output,Result& result)noexcept {
  if(!model_)return Status::uninitialized;if(!resources.valid())return Status::missingResource;
  if(v.frames<2||v.frames>512||(v.frames&(v.frames-1))||!v.decodedSampleBase||!v.actualPhaseTails||
     ((model_==4||model_==6)&&(!v.actualFillArgument||!w::word(*v.actualFillArgument)))||*v.decodedSampleBase>0x7fffffu||
     v.zeroX1F03!=0||v.unityX1F04!=0x7fffff||v.unityY17!=0x7fffff||!state_.valid()||!shared.valid()||!primaryScratch.valid())return Status::invalidInput;
  for(auto a:{v.pitch,v.position,v.sharpness,v.center,v.separation,v.detune,v.phaseControl,v.fmAmount,v.fmMode,v.rateY43,v.rateScaleY59219,v.cacheServiceY545FD,v.separationScaleX1E77,v.detuneScaleX5CCAA,v.driftTokenX54146,actualRandom[0],actualRandom[1],actualCacheFlags,globals.sourceSelectorE})if(!w::word(a))return Status::invalidInput;
  for(unsigned i=0;i<v.frames;++i)if(!w::word(input[i]))return Status::invalidInput;
  for(const auto& tails:*v.actualPhaseTails)for(auto a:tails)if(!w::word(a))return Status::invalidInput;
  const auto* wave=resources.wave.wave(v.identity);if(!wave)return Status::missingResource;
  auto inc=w::increment(resources.wave,v.pitch,v.rateY43,v.unityY17);const auto sharp=w::sharpness(resources.wave,v.sharpness);if(!inc||!sharp)return Status::invalidInput;
  const bool formant=model_>=6;
  if(formant&&(!v.formantPitchConstant||!v.formantBaseX1E70||!w::word(*v.formantPitchConstant)||!w::word(*v.formantBaseX1E70)))return Status::invalidInput;
  const bool complex=model_==5||model_==7;const unsigned voices=complex?2:1;
  auto next=state_;auto publication=result;auto scratch=shared;auto canonicalGlobals=globals;auto canonicalScratch=primaryScratch;auto flags=actualCacheFlags;
  if(complex)*inc=w::transfer(I(*inc)*unit/2);
  publication.increment=*inc;publication.sharpness=*sharp;publication.frames=v.frames;
  const Word depth=complex?waveRound(2*I(v.separation)*v.separationScaleX1E77):0;
  Word centerControl=v.center;
  if(formant){centerControl=w::transfer((I(*v.formantPitchConstant)-v.pitch)*unit);centerControl=w::transfer((I(*v.formantBaseX1E70)+centerControl)*unit);centerControl=w::transfer((I(v.center)+centerControl)*unit);}
  for(unsigned voice=0;voice<voices;++voice){const Word local=w::transfer((I(centerControl)+(voice?-I(depth):I(depth)))*unit);publication.center[voice]=formant?local:center(resources.pitchWarp,local,complex);
   const auto control=ratio(resources.wave.exponential(),publication.center[voice],*inc);if(!control)return Status::invalidInput;publication.ratio[voice]=(*control)[0];publication.grainIncrement[voice]=(*control)[1];}
  WavetablePhase phase;phase.phase=next.phase.phase;phase.previousAmount=next.phase.previousAmount;phase.needsInitialization=next.phase.initialize!=0;
  OscillatorRandom random;random.first=actualRandom[0];random.second=actualRandom[1];
  for(unsigned i=0;i<v.frames;++i)publication.phases[i]=phase.sample(input[i],*inc,v.fmAmount,v.fmMode,v.phaseControl,random,v.frames);
  scratch.phaseY58EE9=v.fmAmount;
  if(complex){GrainHalfPhase half;half.begin();for(unsigned i=0;i<v.frames;++i)publication.half[i]=half.sample(publication.phases[i],*inc,v.unityX1F04,v.fmAmount);}
  std::array<Buffer,2> sampled{};
  OscillatorTables driftTables;driftTables.exponential=resources.wave.exponential();
  const Word spread=complex?oscillatorCurveWord(resources.spread,v.detune):0;
  for(unsigned voice=0;voice<voices;++voice){
   GrainScale scale;scale.previous=next.scalePrevious[voice];scale.begin(publication.ratio[voice],v.frames);
   for(unsigned i=0;i<v.frames;++i)publication.scaled[voice][i]=scale.sample(voice?publication.half[i]:publication.phases[i]);next.scalePrevious[voice]=scale.previous;
   if(complex){
    const Word localDetune=voice?w::transfer(-I(spread)*unit):spread;
    // The actual drift node consumes X5CCAA; do not silently substitute its
    // usual32768 value when the caller supplies a different original word.
    if(v.detuneScaleX5CCAA!=32768)return Status::invalidInput;
    WavePWMDrift drift;drift.initialized=next.driftInitialize[voice]==v.driftTokenX54146;drift.phase=next.driftPhase[voice];
    publication.drift[voice]=drift.advance(driftTables,localDetune,publication.grainIncrement[voice],random,v.frames);next.driftInitialize[voice]=v.driftTokenX54146;next.driftPhase[voice]=drift.phase;
    WavePWMShift shift;shift.previous=next.shiftPrevious[voice];shift.begin(publication.drift[voice],v.frames);for(unsigned i=0;i<v.frames;++i)publication.scaled[voice][i]=shift.sample(publication.scaled[voice][i]);next.shiftPrevious[voice]=shift.previous;
   }
   const auto selected=w::select(*wave,publication.grainIncrement[voice],v.position,*sharp,v.rateScaleY59219,v.unityY17);if(!selected)return Status::missingResource;publication.selection[voice]=*selected;
   if(!w::sampleVector(*wave,*selected,*v.decodedSampleBase,publication.scaled[voice],(*v.actualPhaseTails)[voice],v.frames,v.unityY17,scratch,canonicalGlobals,canonicalScratch,sampled[voice]))return Status::missingSample;
   if(!v.cacheServiceY545FD)flags=Word(dsp_lab::sign_extend((std::uint32_t(flags)|1u)&0xffffffu,24));
  }
  if(!complex)sampled[1].fill(*v.actualFillArgument);
  publication.sampled=sampled;
  Buffer audio=output;for(unsigned i=0;i<v.frames;++i)audio[i]=window(resources.window,publication.phases[i],sampled[0][i],sampled[1][i]);
  next.phase={Word(phase.needsInitialization),phase.phase,phase.previousAmount};state_=next;actualRandom={random.first,random.second};actualCacheFlags=flags;shared=scratch;globals.sourceSelectorE=canonicalGlobals.sourceSelectorE;primaryScratch.y34=canonicalScratch.y34;output=audio;result=publication;return Status::applied;
 }
private:unsigned model_=0;State state_{};
};
} // namespace virion::ti2::grain_word

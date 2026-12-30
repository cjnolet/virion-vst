#pragma once
#include "ti2_wavetable_word_source.hpp"
#include "ti2_wavetable_pwm.hpp"
#include "ti2_character_graph.hpp"

namespace virion::ti2::wavepwm_word {
namespace w=wavetable_word;
using Word=w::Word;using I=w::I;using Buffer=std::array<Word,512>;
constexpr I unit=I{1}<<24;
struct ControlResources {
 std::array<Word,33> spread{};
 static constexpr unsigned byteSize=16+33*3;
 static std::optional<ControlResources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};constexpr std::array<unsigned,4> header{{0x50575343,1,33,3}};
  for(unsigned i=0;i<4;++i)if(dsp_lab::read_unsigned_word(bytes,16,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  ControlResources r;for(unsigned i=0;i<33;++i)r.spread[i]=Word(dsp_lab::read_signed_word(bytes+16,99,i,{3,24,dsp_lab::ByteOrder::little}));return r;
 }
};
struct Resources {
 w::Resources wave;std::array<Word,33> spread{};
 static std::optional<Resources> bind(const w::Resources& wave,const ControlResources& control)noexcept {Resources r{wave,control.spread};if(!r.valid())return {};return r;}
 bool valid()const noexcept{if(!wave.valid())return false;for(auto x:spread)if(!w::word(x))return false;return true;}
};
struct Addresses {unsigned detune=0,pitch=0,increment=0,sharpness=0,phase=0,drift=0,width=0,shifted=0,first=0,second=0;};
struct Construction {
 std::array<unsigned,3> detune{},sharpness{},width{};
 std::array<unsigned,4> pitch{},selection{},phaseShift{};
 std::array<unsigned,2> increment{};
 std::array<unsigned,9> phase{};
 std::array<unsigned,5> drift{},subtract{};
 std::array<std::array<unsigned,2>,2> sample{};
 std::array<unsigned,4> gain{};
};
// Literal model3 template56819. These are original X argument records, not
// inferred allocation addresses. Continuations belong to the actual compiler.
inline std::optional<Construction> constructPorts(const std::array<unsigned,13>& ports,const Addresses& a)noexcept {
 for(auto at:ports)if(at>0xffffffu)return {};
 for(auto at:{a.detune,a.pitch,a.increment,a.sharpness,a.phase,a.drift,a.width,a.shifted,a.first,a.second})if(at>0xffffffu)return {};
 Construction c;c.detune={ports[7],0x5bc41,a.detune};c.pitch={a.detune,0x5ccaa,ports[0],a.pitch};c.increment={a.pitch,a.increment};
 c.sharpness={ports[8],0x590a0,a.sharpness};c.phase={0x10000,ports[11],ports[9],a.increment,0x566c3,ports[10],a.phase,0,0x800000};
 c.drift={a.detune,a.increment,a.drift,0,0};c.width={ports[2],a.drift,a.width};c.phaseShift={a.width,a.phase,a.shifted,0x800000};
 c.selection={ports[3],ports[1],a.increment,a.sharpness};c.sample={{{a.phase,a.first},{a.shifted,a.second}}};
 c.subtract={0x1f09,a.second,a.first,a.first,0x800000};c.gain={0x1f0d,a.first,ports[12],0x800000};return c;
}
struct State {
 w::State phase;
 Word driftInitialize=0,driftPhase=0,shiftPrevious=-8388608,subtractPrevious=-8388608,gainPrevious=-8388608;
 bool valid()const noexcept{for(auto x:{phase.initialize,phase.phase,phase.previousAmount,driftInitialize,driftPhase,shiftPrevious,subtractPrevious,gainPrevious})if(!w::word(x))return false;return true;}
};
struct Visit {
 unsigned identity=0,frames=0;
 std::optional<unsigned> decodedSampleBase;
 std::optional<bool> gainInPlace;
 std::optional<std::array<std::array<Word,2>,2>> actualPhaseTails;
 Word pitch=0,position=0,sharpness=0,width=0,detune=0,phaseControl=0,fmAmount=0,fmMode=0;
 Word rateY43=0,unityY17=0,rateScaleY59219=0,cacheServiceY545FD=0;
 Word detuneScaleX5CCAA=0,driftTokenX54146=0,subtractX1F09=0,gainX1F0D=0;
};
struct Result {
 Word detune=0,pitch=0,increment=0,sharpness=0,drift=0,width=0;
 Buffer phases{},shifted{},first{},second{},difference{};
 w::Controls selection{};unsigned frames=0;
};
enum class Status {applied,uninitialized,invalidInput,missingResource,missingSample};
class Graph final {
public:
 bool construct(unsigned model)noexcept{if(model!=3)return false;*this=Graph{};ready_=true;return true;}
 bool restore(State state)noexcept{if(!ready_||!state.valid())return false;state_=state;return true;}
 const State& state()const noexcept{return state_;}
 Status process(const Resources& resources,const Visit& v,const Buffer& input,std::array<Word,2>& actualRandom,Word& actualCacheFlags,
        w::Shared& shared,primary_word::Globals& globals,primary_control::Scratch& primaryScratch,Buffer& output,Result& result)noexcept {
  if(!ready_)return Status::uninitialized;if(!resources.valid())return Status::missingResource;
  if(v.frames<2||v.frames>512||(v.frames&(v.frames-1))||!v.decodedSampleBase||!v.actualPhaseTails||!v.gainInPlace||*v.decodedSampleBase>0x7fffffu||
     v.detuneScaleX5CCAA!=32768||v.unityY17!=0x7fffff||!state_.valid()||!shared.valid()||!primaryScratch.valid())return Status::invalidInput;
  for(auto x:{v.pitch,v.position,v.sharpness,v.width,v.detune,v.phaseControl,v.fmAmount,v.fmMode,v.rateY43,v.rateScaleY59219,v.cacheServiceY545FD,v.driftTokenX54146,v.subtractX1F09,v.gainX1F0D,actualRandom[0],actualRandom[1],actualCacheFlags,globals.sourceSelectorE})if(!w::word(x))return Status::invalidInput;
  for(unsigned i=0;i<v.frames;++i)if(!w::word(input[i]))return Status::invalidInput;
  for(auto row:*v.actualPhaseTails)for(auto x:row)if(!w::word(x))return Status::invalidInput;
  const auto* wave=resources.wave.wave(v.identity);if(!wave)return Status::missingResource;
  auto next=state_;auto publication=result;auto scratch=shared;auto canonicalGlobals=globals;auto canonicalScratch=primaryScratch;auto flags=actualCacheFlags;
  publication.detune=oscillatorCurveWord(resources.spread,v.detune);
  publication.pitch=wavePWMPitch(v.pitch,publication.detune);
  const auto inc=w::increment(resources.wave,publication.pitch,v.rateY43,v.unityY17),sharp=w::sharpness(resources.wave,v.sharpness);if(!inc||!sharp)return Status::missingResource;
  publication.increment=*inc;publication.sharpness=*sharp;publication.frames=v.frames;
  WavetablePhase phase;phase.phase=next.phase.phase;phase.previousAmount=next.phase.previousAmount;phase.needsInitialization=next.phase.initialize!=0;
  OscillatorRandom random;random.first=actualRandom[0];random.second=actualRandom[1];
  for(unsigned i=0;i<v.frames;++i)publication.phases[i]=phase.sample(input[i],*inc,v.fmAmount,v.fmMode,v.phaseControl,random,v.frames);
  scratch.phaseY58EE9=v.fmAmount;
  OscillatorTables driftTables;driftTables.exponential=resources.wave.exponential();
  WavePWMDrift drift;drift.initialized=next.driftInitialize==v.driftTokenX54146;drift.phase=next.driftPhase;
  publication.drift=drift.advance(driftTables,publication.detune,*inc,random,v.frames);
  publication.width=wavePWMWidth(v.width,publication.drift);
  WavePWMShift shift;shift.previous=next.shiftPrevious;shift.begin(publication.width,v.frames);
  for(unsigned i=0;i<v.frames;++i)publication.shifted[i]=shift.sample(publication.phases[i]);
  const auto selection=w::select(*wave,*inc,v.position,*sharp,v.rateScaleY59219,v.unityY17);if(!selection)return Status::missingResource;publication.selection=*selection;
  if(!w::sampleVector(*wave,*selection,*v.decodedSampleBase,publication.phases,(*v.actualPhaseTails)[0],v.frames,v.unityY17,scratch,canonicalGlobals,canonicalScratch,publication.first)||
     !w::sampleVector(*wave,*selection,*v.decodedSampleBase,publication.shifted,(*v.actualPhaseTails)[1],v.frames,v.unityY17,scratch,canonicalGlobals,canonicalScratch,publication.second))return Status::missingSample;
  if(!v.cacheServiceY545FD)flags=Word(dsp_lab::sign_extend((std::uint32_t(flags)|1u)&0xffffffu,24));
  unsigned exponent=0;for(unsigned n=v.frames;n>1;n>>=1)++exponent;
  character::GainHistory subtractHistory{next.subtractPrevious},gainHistory{next.gainPrevious};character::GainVector subtract,gain;
  if(!subtract.begin(v.subtractX1F09,subtractHistory,v.frames,exponent,true)||!gain.begin(v.gainX1F0D,gainHistory,v.frames,exponent,*v.gainInPlace))return Status::invalidInput;
  auto audio=output;
  for(unsigned i=0;i<v.frames;++i){const auto difference=subtract.stepAdd(publication.second[i],publication.first[i]);if(!difference)return Status::invalidInput;publication.difference[i]=*difference;const auto value=gain.step(*difference);if(!value)return Status::invalidInput;audio[i]=*value;}
  next.phase={Word(phase.needsInitialization),phase.phase,phase.previousAmount};next.driftInitialize=v.driftTokenX54146;next.driftPhase=drift.phase;next.shiftPrevious=shift.previous;next.subtractPrevious=subtractHistory.previousTarget;next.gainPrevious=gainHistory.previousTarget;
  state_=next;actualRandom={random.first,random.second};actualCacheFlags=flags;shared=scratch;globals.sourceSelectorE=canonicalGlobals.sourceSelectorE;primaryScratch.y34=canonicalScratch.y34;output=audio;result=publication;return Status::applied;
 }
private:bool ready_=false;State state_{};
};
} // namespace virion::ti2::wavepwm_word

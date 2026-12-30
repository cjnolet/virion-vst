#pragma once
#include "ti2_wavetable_phase.hpp"
#include "ti2_advanced_control_descriptors.hpp"
#include <dsp_lab/runtime_division.hpp>
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <optional>

namespace virion::ti2::wavetable_word {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
inline bool word(Word w)noexcept{return w>=-8388608&&w<=8388607;}
inline I wrap(I a)noexcept{return phaseAccumulator(a);}
inline Word transfer(I a)noexcept{return rt::floorShiftClampI64x2<24,24>({a,0})[0];}
struct ControlResources {
 std::array<Word,65> exponential{};Word sharpnessScale=0;
 static constexpr unsigned byteSize=16+66*3;
 static std::optional<ControlResources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};constexpr std::array<unsigned,4> header{{0x56575343,1,65,1}};
  for(unsigned i=0;i<4;++i)if(dsp_lab::read_unsigned_word(bytes,16,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  ControlResources r;r.sharpnessScale=Word(dsp_lab::read_signed_word(bytes+16,66*3,0,{3,24,dsp_lab::ByteOrder::little}));
  for(unsigned i=0;i<65;++i)r.exponential[i]=Word(dsp_lab::read_signed_word(bytes+16,66*3,i+1,{3,24,dsp_lab::ByteOrder::little}));return r;
 }
};
// Immutable decoded original resources. Binding allocates nothing; the caller
// retains the library's lifetime and does not mutate it while bound.
class Resources final {
public:
 static std::optional<Resources> bind(const WaveLibrary& waves,const std::array<Word,65>& exponential,Word sharpnessScale)noexcept {
  if(!waves.valid()||!word(sharpnessScale))return {};
  for(auto w:exponential)if(!word(w))return {};
  for(const auto& wave:waves.waves)if(wave.frames&&wave.stride>0x7fffffu)return {};
  Resources r;r.waves_=&waves;r.exponential_=exponential;r.scale_=sharpnessScale;return r;
 }
 static std::optional<Resources> bind(const WaveLibrary& waves,const ControlResources& controls)noexcept{return bind(waves,controls.exponential,controls.sharpnessScale);}
 bool valid()const noexcept{return waves_!=nullptr;}
 const WaveTable* wave(unsigned id)const noexcept{return valid()&&waves_->has(id)?&waves_->waves[id]:nullptr;}
 const auto& exponential()const noexcept{return exponential_;}
 const auto& sharpness()const noexcept{return waves_->indexSharpness;}
 Word sharpnessScale()const noexcept{return scale_;}
private:
 const WaveLibrary* waves_=nullptr;std::array<Word,65> exponential_{};Word scale_=0;
};
// P59234 pitch producer. All arguments are actual original words, including
// Y43 and Y17. The private exponential table is read only, not reconstructed.
inline std::optional<Word> increment(const Resources& r,Word pitch,Word rate,Word unity)noexcept {
 if(!r.valid())return {};return advanced_control::pitchFromExponential(r.exponential(),pitch,rate,unity);
}
inline std::optional<Word> sharpness(const Resources& r,Word control)noexcept {
 if(!r.valid()||!word(control))return {};
 auto coordinate=std::max<I>(0,2*I(control)*r.sharpnessScale());
 const auto index=rt::detail::floorShiftI64<24>(coordinate);
 if(index<0||index>=32)return {};
 const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 return transfer(rt::interpolateSigned24Accumulator(r.sharpness()[unsigned(index)],r.sharpness()[unsigned(index)+1],fraction));
}
struct Controls {Word scale=0,blend=0,ratio=0,stride=0;unsigned center=0;};
template<class Wave> inline std::optional<Controls> select(const Wave& wave,Word increment,Word position,Word sharp,Word rateScale,Word unity)noexcept {
 if(!wave.frames||wave.frames>256||wave.stride>0x7fffffu)return {};
 for(auto w:{increment,position,sharp,rateScale,unity})if(!word(w))return {};if(unity!=0x7fffff)return {};
 const auto rate=transfer(wrap(256*I(rateScale)*increment));
 const WaveBand* band=nullptr;for(const auto& b:wave.bands)if(rate<=b.ceiling){band=&b;break;}if(!band)return {};
 Word ratio=0x8000;
 if(wave.resample&&band->resample){
  const auto d=rt::nonRestoringDivide56x24({std::uint64_t(I(band->ceiling)*65536)&0xffffffffffffffULL,false,false,false},rate,16);
  if(!d)return {};
  ratio=phaseWord(wrap(I((d->accumulator<<32)&0xffffffffffffffULL)));
 }
 const auto coordinate=std::max<I>(0,2*I(wave.frames-1)*position);
 const auto frame=transfer(coordinate);const auto fraction=std::uint32_t(std::uint64_t(coordinate)&0xffffffu);
 const auto blend=transfer(std::max<I>(0,I(0x400000)*unit+256*I(sharp)*(I(fraction)-0x800000)));
 const auto center=std::uint64_t(band->center)+std::uint64_t(unsigned(frame))*wave.stride;
 if(center>0xffffffu)return {};
 return Controls{band->scale,blend,ratio,Word(wave.stride),unsigned(center)};
}
inline std::optional<Word> sample(const WaveTable& wave,Word phase,const Controls& c)noexcept {
 if(!word(phase)||c.scale<1||c.scale>4096||c.blend<0||!word(c.blend)||!word(c.ratio)||c.stride<0||!word(c.stride)||c.center>0xffffffu)return {};
 const auto coordinate=I(c.center)*unit+2*I(phase)*c.scale;
 const auto index=rt::detail::floorShiftI64<24>(coordinate);
 if(index<0||std::uint64_t(index)+1>=wave.samples.size())return {};
 const auto weight=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 if(!c.blend&&c.ratio==0x8000)return transfer(rt::interpolateSigned24Accumulator(wave.samples[unsigned(index)],wave.samples[unsigned(index)+1],weight));
 const auto shaped=transfer(wrap(512*I(c.ratio)*weight));
 const auto interpolate=[&](unsigned at){return rt::roundShiftEvenClampI64x2<24,24,rt::IntegerTransferBackend::portable>({rt::interpolateSigned24Accumulator(wave.samples[at],wave.samples[at+1],shaped),0})[0];};
 const auto first=interpolate(unsigned(index));if(!c.blend)return first;
 const auto second=std::uint64_t(index)+unsigned(c.stride);if(second+1>=wave.samples.size())return {};
 return rt::roundShiftEvenClampI64x2<24,24,rt::IntegerTransferBackend::portable>({2*(I(first)*(I(0x7fffff)-c.blend)+I(interpolate(unsigned(second)))*c.blend),0})[0];
}
// Actual original graph-owned X arguments. New graph construction is P58F42,
// independent of note-on, a host block boundary, or a previous retained graph.
struct State {Word initialize=0x10000,phase=0,previousAmount=-8388608;};
struct Construction {
 std::array<unsigned,2> pitch{},sample{};
 std::array<unsigned,3> sharpness{};
 std::array<unsigned,4> selection{};
 std::array<unsigned,9> phase{};
};
// Literal model2 template567EA/567EF bindings. The allocator/compiler supplies
// actual temporary addresses; this adapter never invents successful allocation.
inline std::optional<Construction> constructPorts(const std::array<unsigned,13>& ports,
        unsigned increment,unsigned sharp,unsigned phase)noexcept {
 for(auto at:ports)if(at>0xffffffu)return {};for(auto at:{increment,sharp,phase})if(at>0xffffffu)return {};
 Construction c;c.pitch={ports[0],increment};c.sharpness={ports[8],0x590a0,sharp};
 c.phase={0x10000,ports[11],ports[9],increment,0x566c3,ports[10],phase,0,0x800000};
 c.selection={ports[3],ports[1],increment,sharp};c.sample={phase,ports[12]};return c;
}

struct Shared {
 Word phaseY58EE9=0;
 std::array<Word,7> y35{}; // actual Y35..3B; Y34 stays in canonical primary Scratch
 std::array<Word,2> xEF{};Word yF=0; // Y:E stays in canonical primary Globals
 bool valid()const noexcept {if(!word(phaseY58EE9))return false;for(auto w:y35)if(!word(w))return false;for(auto w:xEF)if(!word(w))return false;if(!word(yF))return false;return true;}
};
// One original selector/sample visit, including its observable canonical scratch.
// Actual two prefetched phase words and absolute decoded base remain explicit.
inline bool sampleVector(const WaveTable& wave,const Controls& controls,unsigned decodedBase,
        const std::array<Word,512>& phases,const std::array<Word,2>& tails,unsigned frames,Word unity,
        Shared& shared,primary_word::Globals& globals,primary_control::Scratch& primaryScratch,
        std::array<Word,512>& output)noexcept {
 if(frames<2||frames>512||(frames&(frames-1))||decodedBase>0x7fffffu||unity!=0x7fffff||!shared.valid()||!primary_word::word(globals.sourceSelectorE)||!primaryScratch.valid())return false;
 for(auto tail:tails)if(!word(tail))return false;
 if(std::uint64_t(decodedBase)+controls.center>0x7fffffu)return false;
 auto next=shared;auto selector=globals.sourceSelectorE;auto audio=output;
 for(unsigned i=0;i<frames;++i){const auto value=sample(wave,phases[i],controls);if(!value)return false;audio[i]=*value;}
 next.y35[0]=Word(decodedBase+controls.center);next.y35[2]=controls.blend;next.y35[3]=controls.ratio;next.y35[4]=controls.stride;
 if(controls.blend){next.y35[1]=unity-controls.blend;for(unsigned i=0;i<2;++i){const auto coordinate=I(controls.center)*unit+2*I(tails[i])*controls.scale;const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);next.y35[5+i]=transfer(wrap(512*I(controls.ratio)*fraction));}}
 else if(controls.ratio==0x8000)for(unsigned i=0;i<2;++i){const auto coordinate=I(decodedBase+controls.center)*unit+2*I(i?phases[frames-1]:tails[0])*controls.scale;next.xEF[i]=phaseWord(coordinate);const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);if(i)next.yF=fraction;else selector=fraction;}
 shared=next;globals.sourceSelectorE=selector;primaryScratch.y34=controls.scale;output=audio;return true;
}
struct Visit {
 unsigned identity=0,frames=0;
 std::optional<unsigned> decodedSampleBase;
 std::optional<std::array<Word,2>> actualPhaseTail;
 Word pitch=0,position=0,sharpness=0,phaseControl=0,fmAmount=0,fmMode=0;
 Word rateY43=0,unityY17=0,rateScaleY59219=0,cacheServiceY545FD=0;
};
struct Context {unsigned frames=0;Word rateY43=0,unityY17=0,rateScaleY59219=0,cacheServiceY545FD=0;
 std::optional<unsigned> decodedSampleBase;std::optional<std::array<Word,2>> actualPhaseTail;};
// Bind the exact model2 port bank produced at P566C6. The actual existing
// decoded cache entry for identity must be supplied to process; a cache miss
// requires the separate original cache service, never a synthesized waveform.
inline std::optional<Visit> bindVisit(const part_control::PartSnapshot& part,
        const primary_control::Scratch& scratch,unsigned lane,const Context& context)noexcept {
 if(lane>1||!part.valid()||!scratch.valid()||
    (lane?part.readY(0x127):part.readX(0x127))!=0x20000)return {};
 const auto at=[&](unsigned address){return scratch.x566B2[address-0x566b2];};
 const unsigned base=lane?0x566b9:0x566b2;
 const auto identity=at(base+3);if(identity<0)return {};
 Visit v;v.decodedSampleBase=context.decodedSampleBase;v.actualPhaseTail=context.actualPhaseTail;v.identity=std::min(unsigned(identity)>>16,99u);v.frames=context.frames;
 v.pitch=at(base);v.position=at(base+1);v.sharpness=at(base+2);
 v.phaseControl=at(lane?0x566be:0x566b7);v.fmAmount=at(lane?0x566bd:0x566b6);v.fmMode=at(0x566c3);
 v.rateY43=context.rateY43;v.unityY17=context.unityY17;v.rateScaleY59219=context.rateScaleY59219;v.cacheServiceY545FD=context.cacheServiceY545FD;return v;
}
struct Result {Word increment=0,sharpness=0;Controls controls{};unsigned frames=0;
 std::array<Word,512> phases{}; // publish only [0,frames) to the actual phase port
};
enum class Status {applied,uninitialized,invalidInput,missingResource,missingSample};
class Graph final {
public:
 bool construct(unsigned model)noexcept {if(model!=2)return false;*this=Graph{};ready_=true;return true;}
 bool restore(State state)noexcept {if(!ready_||!word(state.initialize)||!word(state.phase)||!word(state.previousAmount))return false;state_=state;return true;}
 const State& state()const noexcept{return state_;}
 Status process(const Resources& resources,const Visit& v,const std::array<Word,512>& input,std::array<Word,2>& actualRandom,Word& actualCacheFlags,Shared& shared,primary_word::Globals& globals,primary_control::Scratch& primaryScratch,std::array<Word,512>& output,Result& result)noexcept {
  if(!ready_)return Status::uninitialized;
  if(!resources.valid())return Status::missingResource;
  if(!primary_word::word(globals.sourceSelectorE)||!primaryScratch.valid()||!shared.valid()||!v.decodedSampleBase||!v.actualPhaseTail||*v.decodedSampleBase>0x7fffffu)return Status::invalidInput;
  for(auto word:*v.actualPhaseTail)if(!wavetable_word::word(word))return Status::invalidInput;
  if(v.frames<2||v.frames>512||(v.frames&(v.frames-1))||!word(actualCacheFlags)||!word(actualRandom[0])||!word(actualRandom[1]))return Status::invalidInput;
  for(auto w:{v.pitch,v.position,v.sharpness,v.phaseControl,v.fmAmount,v.fmMode,v.rateY43,v.unityY17,v.rateScaleY59219,v.cacheServiceY545FD})if(!word(w))return Status::invalidInput;
  for(unsigned i=0;i<v.frames;++i)if(!word(input[i]))return Status::invalidInput;
  const auto* wave=resources.wave(v.identity);if(!wave)return Status::missingResource;
  const auto inc=increment(resources,v.pitch,v.rateY43,v.unityY17),sharp=sharpness(resources,v.sharpness);if(!inc||!sharp)return Status::missingResource;
  const auto c=select(*wave,*inc,v.position,*sharp,v.rateScaleY59219,v.unityY17);if(!c)return Status::missingResource;
  WavetablePhase phase;phase.phase=state_.phase;phase.previousAmount=state_.previousAmount;phase.needsInitialization=state_.initialize!=0;
  OscillatorRandom random;random.first=actualRandom[0];random.second=actualRandom[1];
  std::array<Word,512> audio{};auto publication=result;
  for(unsigned i=0;i<v.frames;++i)publication.phases[i]=phase.sample(input[i],*inc,v.fmAmount,v.fmMode,v.phaseControl,random,v.frames);
  auto scratch=shared;auto sourceGlobals=globals;auto sourceScratch=primaryScratch;scratch.phaseY58EE9=v.fmAmount;
  if(!sampleVector(*wave,*c,*v.decodedSampleBase,publication.phases,*v.actualPhaseTail,v.frames,v.unityY17,scratch,sourceGlobals,sourceScratch,audio))return Status::missingSample;
  shared=scratch;globals.sourceSelectorE=sourceGlobals.sourceSelectorE;primaryScratch.y34=sourceScratch.y34;
  state_={Word(phase.needsInitialization),phase.phase,phase.previousAmount};actualRandom={random.first,random.second};if(!v.cacheServiceY545FD)actualCacheFlags=Word(dsp_lab::sign_extend((std::uint32_t(actualCacheFlags)|1u)&0xffffffu,24));
  for(unsigned i=0;i<v.frames;++i)output[i]=audio[i];publication.increment=*inc;publication.sharpness=*sharp;publication.controls=*c;publication.frames=v.frames;result=publication;return Status::applied;
 }
private:bool ready_=false;State state_{};
};
} // namespace virion::ti2::wavetable_word

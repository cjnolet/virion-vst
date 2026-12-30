#pragma once
#include "ti2_advanced_control_descriptors.hpp"
#include "ti2_fx_global_owner.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_division.hpp>

namespace virion::ti2::hypersaw_word {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;
constexpr I Q=I{1}<<24;
inline bool word(Word v)noexcept{return primary_word::word(v);}
inline I wrap(I v)noexcept{return fx_oscillator::wrap56(v);}
inline I shift(I v,unsigned n)noexcept{return dsp_lab::sign_extend((std::uint64_t(v)<<n)&0xffffffffffffffULL,56);}
inline Word transfer(I v)noexcept{return rt::floorShiftClampI64x2<24,24>({v,0})[0];}
inline Word rounded(I v)noexcept{return rt::roundShiftEvenClampI64x2<24,24,rt::IntegerTransferBackend::portable>({v,0})[0];}
inline Word raw(I v)noexcept{return fx_oscillator::raw(v);}
// Actual private ROM tables, not a constructed multi-saw distribution.
struct Resources {
 std::array<Word,65> exponential{};std::array<Word,28> distribution{};
 std::array<Word,6> density{};std::array<Word,34> spread{},subMix{},pairedGain{};
 std::array<Word,13> pitchWarp{};std::array<Word,1792> impulse{};
 Word spreadScaleX5CCAA=0;
 static constexpr unsigned wordCount=65+28+6+34*3+13+1792+1,byteSize=32+wordCount*3;
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};
  constexpr std::array<unsigned,8> header{{0x53594856,1,0x567c9,1,0x569f9,0x58015,0x57f73,wordCount}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  unsigned index=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(bytes+32,wordCount*3,index++,{3,24,dsp_lab::ByteOrder::little}));};
  Resources r;for(auto& v:r.exponential)v=get();for(auto& v:r.distribution)v=get();for(auto& v:r.density)v=get();for(auto& v:r.spread)v=get();for(auto& v:r.subMix)v=get();for(auto& v:r.pairedGain)v=get();for(auto& v:r.pitchWarp)v=get();for(auto& v:r.impulse)v=get();r.spreadScaleX5CCAA=get();if(!r.valid())return {};return r;
 }
 bool valid()const noexcept{
  for(const auto* row:{&spread,&subMix,&pairedGain})for(auto w:*row)if(!word(w))return false;
  for(auto w:exponential)if(!word(w))return false;for(auto w:distribution)if(!word(w))return false;
  for(auto w:density)if(!word(w))return false;for(auto w:pitchWarp)if(!word(w))return false;
  for(auto w:impulse)if(!word(w))return false;return word(spreadScaleX5CCAA);
 }
};
// P5BA4C, including the original table-length header and nonnegative-coordinate
// guard. The6/34-word arrays include their length header at element zero.
template<std::size_t N> inline std::optional<Word> curve(const std::array<Word,N>& table,Word control)noexcept{
 if(!word(control)||table[0]<0)return {};const I coordinate=std::max<I>(Q, Q+2*I(control)*table[0]);
 const I index=coordinate/Q;if(index<1||std::uint64_t(index)+1>=N)return {};
 const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 return transfer(rt::interpolateSigned24Accumulator(table[unsigned(index)],table[unsigned(index)+1],fraction));
}
// P59405: working words are Q16 pitches. Immediate #$30/#$80 are Q16.
inline std::optional<Word> limitDensity(Word pitch,Word requested)noexcept{
 if(!word(pitch)||!word(requested))return {};
 I a=wrap(-shift(wrap((I(pitch)-0x300000)*Q),1)+I(0x800000)*Q);
 // #$80 is the signed word800000; SUB30,ASL,ADD80,NEG.
 a=std::max<I>(0,a);return transfer(std::min<I>(a,I(requested)*Q));
}
// P59425: previous starts at signed800000, step is200 << actual Y20.
inline std::optional<Word> slewDensity(Word target,Word previous,unsigned shiftY20)noexcept{
 if(!word(target)||!word(previous)||shiftY20>9)return {};
 I a=I(previous<0?target:previous)*Q;const I destination=I(target)*Q;
 I b=I(0x200)*Q;if(a>destination)b=-b;b=shift(b,shiftY20);a=wrap(a+b);
 if(b>0&&a>destination)a=destination;if(b<0&&a<destination)a=destination;return transfer(a);
}
struct Distribution {std::array<Word,9> pitches{},gains{};Word dc=0;};
// P593AB full accumulators and raw X1 stores are deliberately distinguished.
inline std::optional<Distribution> distribute(const Resources& r,Word density,Word spread,Word pitch,Word amplitude,Word increment)noexcept{
 if(!r.valid()||density<0||!word(density))return {};for(auto w:{spread,pitch,amplitude,increment})if(!word(w))return {};
 const unsigned count=unsigned(density>>20)+1;if(count>8)return {};
 const auto fraction=Word((unsigned(density)&0xfffffu)<<3);
 const auto lookup=[&](unsigned i){return transfer(rt::interpolateSigned24Accumulator(r.distribution[i],r.distribution[i+1],fraction));};
 const Word width=transfer(shift(2*I(spread)*r.spreadScaleX5CCAA,2));
 const Word spacing=transfer(2*I(width)*lookup(count));
 I b=wrap(I(pitch)*Q-2*I(lookup(count+9))*width);
 const Word gain=transfer(2*I(lookup(count+18))*amplitude);I a=0;Distribution result;
 for(unsigned i=0;i<count;++i){result.pitches[i]=transfer(b);b=wrap(b+I(spacing)*Q);result.gains[i]=gain;a=wrap(a+I(gain)*Q);}
 a=rt::detail::floorShiftI64<8>(a);const Word total=transfer(a);
 result.pitches[count]=transfer(b);a=2*I(gain)*fraction;result.gains[count]=transfer(a);
 a=wrap(rt::detail::floorShiftI64<8>(a)+I(total)*Q);
 for(unsigned i=count+1;i<9;++i)result.pitches[i]=transfer(b);
 result.dc=transfer(shift(2*I(transfer(a))*increment,6));return result;
}
// Actual model table P567C9 has count7, model1->P569F9. The descriptors are
// Q16 firmware model words; source lanes read distinct X/target-Y parts.
struct Controls {Word pitch=0,density=0,spread=0,crossSync=0;};
inline std::optional<Controls> bindControls(const part_control::PartSnapshot& part,const primary_control::Scratch& scratch,unsigned lane)noexcept{
 if(lane>1||!part.valid()||!scratch.valid()||(lane?part.readY(0x127):part.readX(0x127))!=0x10000)return {};
 const auto at=[&](unsigned a){return scratch.x566B2[a-0x566b2];};const unsigned base=lane?0x566b9:0x566b2;
 return Controls{at(base),at(base+1),at(base+2),at(base+4)};
}

struct Geometry {
 unsigned frames=64,offset=0,impulsePairs=6;
 Word headY1B=0,impulseQuarterY1E=0x200000;
 bool valid()const noexcept{return frames>=2&&frames<=512&&(frames&(frames-1))==0&&offset<=512-frames&&impulsePairs>=1&&impulsePairs<=7&&word(headY1B)&&word(impulseQuarterY1E);}
};
using Buffer=std::array<Word,544>;
struct EventState {
 Word stamp=0,signedSub=0,nextSub=0,time=0,syncTime=0,previousPeriod=0;
 bool valid()const noexcept{for(auto v:{stamp,signedSub,nextSub,time,syncTime,previousPeriod})if(!word(v))return false;return true;}
};
struct EventShared {Word y34=0,y35=0;};
inline std::optional<Word> eventFraction(Word numerator,Word denominator)noexcept{
 const auto state=rt::nonRestoringDivide56x24({std::uint64_t(I(numerator)*Q)&0xffffffffffffffULL,false,false,false},denominator,12);
 if(!state)return {};return raw(I((state->accumulator<<12)&0xffffffu));
}
// P58015 body. Shared Y4A/Y4B are the actual FX owner; no per-source RNG seed.
// Buffer coordinates include the realY27 andY1B. No hidden10-sample shift.
inline bool event(const Resources& r,EventState& original,fx_global::Context& shared,EventShared& globals,
        Buffer& audio,const Geometry& g,Word period,Word syncPeriod,Word amplitude,Word subAmplitude)noexcept{
 if(!r.valid()||!original.valid()||!fx_global::valid(shared)||!g.valid()||period<256||syncPeriod<256||!word(period)||!word(syncPeriod)||!word(amplitude)||!word(subAmplitude))return false;
 for(auto w:audio)if(!word(w))return false;
 auto state=original;auto context=shared;auto output=audio;auto scratch=globals;
 if(state.stamp!=context.stamp54146){
  const auto phase=context.randomY4A;I a=I(context.randomY4A)*Q,b=I(context.randomY4B)*Q;
  a=wrap(a+b);b=wrap(a+rt::detail::floorShiftI64<1>(b));
  context.randomY4A=raw(rt::detail::floorShiftI64<24>(a));context.randomY4B=raw(rt::detail::floorShiftI64<24>(b));
  state.stamp=context.stamp54146;state.previousPeriod=period;
  state.time=state.syncTime=transfer(rt::detail::floorShiftI64<1>(-2*I(period)*phase)+2*I(period)*0x400000);
  output[15]=transfer(I(output[15])*Q-2*I(transfer(rt::detail::floorShiftI64<2>(I(phase)*Q)))*amplitude-2*I(subAmplitude)*0x200000);
 }
 if(period!=state.previousPeriod){
  const auto fraction=eventFraction(state.time,state.previousPeriod);if(!fraction)return false;
  const auto updated=rounded(2*I(period)*(*fraction));if(state.syncTime==state.time)state.syncTime=updated;state.time=updated;state.previousPeriod=period;
 }
 scratch.y34=transfer(2*I(amplitude)*g.impulseQuarterY1E);scratch.y35=scratch.y34;
 auto sub=rounded(2*I(subAmplitude)*g.impulseQuarterY1E);if(state.signedSub<0)sub=transfer(-I(sub)*Q);
 auto next=transfer(I(sub<0?-I(sub):I(sub))*Q);if(state.nextSub<0)next=transfer(-I(next)*Q);if(state.nextSub==0)next=transfer(-I(sub)*Q);
 state.signedSub=sub;state.nextSub=next;
 const bool synchronized=period!=syncPeriod;if(!synchronized&&state.time==state.syncTime)state.nextSub=0;
 I time=I(state.time)*Q,sync=I(state.syncTime)*Q;const I end=I(g.frames*128u)*Q;
 unsigned events=0;
 for(;;){
  if((synchronized?sync<=time:sync<time)&&sync<end){
   const auto fraction=eventFraction(transfer(wrap(time-sync)),period);if(!fraction)return false;
   I reset=I(scratch.y34)*Q-2*I(scratch.y34)*(*fraction);const auto flipped=transfer(-I(state.nextSub)*Q);
   if(flipped!=state.signedSub)reset=wrap(reset+I(state.signedSub)*Q);
   state.signedSub=state.nextSub=flipped;scratch.y35=transfer(reset);time=sync;sync=wrap(sync+I(syncPeriod)*Q);
  }
  if(time>=end){state.time=transfer(wrap(time-end));state.syncTime=transfer(wrap(sync-end));break;}
  if(++events>32768)return false;
  const I position=rt::detail::floorShiftI64<7>(wrap(time+I(g.headY1B)*Q));const I sample=rt::detail::floorShiftI64<24>(position);
  if(sample<0||std::uint64_t(sample)+g.offset+2*g.impulsePairs>output.size())return false;
  const unsigned fraction=unsigned((std::uint64_t(position)&0xffffffu)>>17);
  const Word gain=transfer(wrap((I(state.signedSub)+scratch.y35)*Q));state.signedSub=transfer(-I(state.signedSub)*Q);scratch.y35=scratch.y34;
  for(unsigned j=0;j<2*g.impulsePairs;++j){auto& v=output[g.offset+unsigned(sample)+j];v=transfer(wrap(I(v)*Q+2*I(gain)*r.impulse[127-fraction+128*j]));}
  if(sync==time)sync=wrap(sync+I(syncPeriod)*Q);time=wrap(time+I(period)*Q);
 }
 original=state;shared=context;globals=scratch;audio=output;return true;
}
struct PrepareState {Word initialized=0,history=0;std::array<Word,32> pending{};};
inline bool prepare(PrepareState& state,Buffer& audio,const Geometry& g,Word dc)noexcept{
 if(!g.valid()||!word(dc)||!word(state.initialized)||!word(state.history)||g.frames<16)return false;
 for(auto w:state.pending)if(!word(w))return false;for(auto w:audio)if(!word(w))return false;
 if(!state.initialized){state.initialized=16;for(unsigned i=0;i<16;++i)audio[g.offset+i]=0;for(unsigned i=0;i<g.frames;++i)audio[g.offset+16+i]=transfer(-I(dc)*Q);for(unsigned i=0;i<16;++i)audio[g.offset+16+g.frames+i]=0;return true;}
 I baseline=wrap(rt::detail::floorShiftI64<8>(I(state.history)*Q)-I(dc)*Q);
 for(unsigned i=0;i<16;++i)audio[g.offset+i]=state.pending[i];
 for(unsigned i=0;i<g.impulsePairs;++i){audio[g.offset+g.frames+16+i]=0;audio[g.offset+16+i]=transfer(wrap(I(state.pending[16+i])*Q+baseline));}
 for(unsigned i=g.impulsePairs;i<g.frames;++i)audio[g.offset+16+i]=transfer(baseline);
 return true;
}
struct IntegrateState {Word previous=0;};
inline bool integrate(PrepareState& prepare,IntegrateState& state,Buffer& audio,const Geometry& g,Word increment,Word tailGain)noexcept{
 if(!g.valid()||!word(increment)||!word(tailGain)||!word(prepare.history)||!word(state.previous)||g.frames<16)return false;
 for(auto w:audio)if(!word(w))return false;
 const auto retain=transfer(wrap(I(0x7fffff)*Q-rt::detail::floorShiftI64<2>(I(increment)*Q)));
 I history=I(prepare.history)*Q;Word previous=state.previous;
 for(unsigned i=0;i<g.frames;++i){const auto value=rounded(wrap(I(audio[g.offset+i])*Q+2*I(previous)*retain));history=wrap(history-2*I(previous)*tailGain);previous=value;audio[g.offset+i]=value;}
 prepare.history=transfer(history);state.previous=previous;
 for(unsigned i=0;i<16+g.impulsePairs;++i)prepare.pending[i]=audio[g.offset+g.frames+i];return true;
}

// P592A0 exact octave and within-octave warp, used globally and per saw.
inline std::optional<Word> warpPitch(const Resources& r,Word pitch,Word control,Word bias=0,Word coefficient=0x300000)noexcept{
 if(!r.valid())return {};for(auto w:{pitch,control,bias,coefficient})if(!word(w))return {};
 const I octave=I(0xc0000)*Q;const I coordinate=wrap(2*I(control)*coefficient-I(bias)*Q);
 const I coarse=filterFloor(coordinate,octave),residual=coordinate-coarse*octave;
 const I a=rt::detail::floorShiftI64<16>(residual);const unsigned index=unsigned(a/Q);
 if(index>=12)return {};
 const Word fraction=Word((std::uint64_t(a)&0xffffffu)>>1);
 return transfer(wrap((I(pitch)+coarse*0xc0000)*Q+rt::interpolateSigned24Accumulator(r.pitchWarp[index],r.pitchWarp[index+1],fraction)));
}
inline std::optional<std::array<Word,2>> pairedAmplitude(const Resources& r,Word mix,Word amplitude)noexcept{
 if(!r.valid()||!word(mix)||!word(amplitude))return {};
 std::array<Word,2> result{};
 for(unsigned i=0;i<2;++i){const I p=i?64*I(mix):32*Q-64*I(mix);const I index=filterFloor(p,Q);if(index<0||index>=33)return {};
 const Word fraction=Word((std::uint64_t(p)&0xffffffu)>>1);
 const auto value=transfer(rt::interpolateSigned24Accumulator(r.pairedGain[unsigned(index)],r.pairedGain[unsigned(index)+1],fraction));
 result[i]=transfer(2*I(value)*amplitude);}
 return result;
}
// P57F73 has distinct physical input/output ports. Complete aliasing uses
// the original in-place path; disjoint arrays preserve the untouched input.
inline bool integrate(PrepareState& prepare,IntegrateState& state,Buffer& input,Buffer& output,const Geometry& geometry,Word increment,Word tailGain)noexcept {
 if(&input==&output)return integrate(prepare,state,input,geometry,increment,tailGain);
 for(auto v:output)if(!word(v))return false;
 auto temporary=input;auto p=prepare;auto s=state;
 if(!integrate(p,s,temporary,geometry,increment,tailGain))return false;
 for(unsigned i=0;i<geometry.frames;++i)output[geometry.offset+i]=temporary[geometry.offset+i];
 prepare=p;state=s;return true;
}
struct State {
 Word density=-8388608;PrepareState prepare{};IntegrateState integrate{};
 std::array<EventState,9> events{};std::array<Word,8> previousGains{};
 bool valid()const noexcept {if(!word(density)||!word(prepare.initialized)||!word(prepare.history)||!word(integrate.previous))return false;for(auto v:prepare.pending)if(!word(v))return false;for(auto v:events)if(!v.valid())return false;for(auto v:previousGains)if(!word(v))return false;return true;}
};
struct Context {
 Geometry geometry{};Word rateY43=0,unityY17=0x7fffff,unityX1F04=0,subMixX566C0=0;
 unsigned densityShiftY20=6;Word tailGain=32;
 bool valid()const noexcept{return geometry.valid()&&geometry.frames>=64&&word(rateY43)&&unityY17==0x7fffff&&word(unityX1F04)&&word(subMixX566C0)&&densityShiftY20<=9&&word(tailGain);}
};
struct Result {
 Word syncPitch=0,increment=0,spread=0,limitedDensity=0,curvedDensity=0,subMix=0,x1F16=0;
 Distribution distribution{};std::array<Word,9> periods{},syncPeriods{},mainGains{},subGains{};
};
inline bool process(const Resources& r,State& original,fx_global::Context& shared,EventShared& globals,Buffer& audio,Buffer& destination,
        const Controls& controls,const Context& context,Result& published)noexcept{
 if(!r.valid()||!original.valid()||!context.valid()||!fx_global::valid(shared))return false;
 for(auto v:{controls.pitch,controls.density,controls.spread,controls.crossSync})if(!word(v))return false;
 auto state=original;auto global=shared;auto scratch=globals;auto output=audio;auto final=destination;Result result;
 const auto subMix=curve(r.subMix,context.subMixX566C0);if(!subMix)return false;result.subMix=*subMix;
 const auto pitch=warpPitch(r,controls.pitch,controls.crossSync);if(!pitch)return false;result.syncPitch=*pitch;
 const auto increment=advanced_control::pitchFromExponential(r.exponential,*pitch,context.rateY43,context.unityY17);if(!increment)return false;result.increment=*increment;
 const auto spread=curve(r.spread,controls.spread);if(!spread)return false;result.spread=*spread;
 const auto limited=limitDensity(*pitch,controls.density);if(!limited)return false;result.limitedDensity=*limited;
 const auto density=curve(r.density,*limited);if(!density)return false;result.curvedDensity=*density;
 const auto slew=slewDensity(*density,state.density,context.densityShiftY20);if(!slew)return false;state.density=*slew;
 const auto dcGain=pairedAmplitude(r,*subMix,*increment);if(!dcGain)return false;result.x1F16=(*dcGain)[1];
 const auto distribution=distribute(r,*slew,*spread,controls.pitch,context.unityX1F04,(*dcGain)[0]);if(!distribution)return false;result.distribution=*distribution;
 if(!prepare(state.prepare,output,context.geometry,distribution->dc))return false;
 for(unsigned i=0;i<9;++i){
  if(i){const I sum=I(state.previousGains[i-1])+distribution->gains[i];state.previousGains[i-1]=distribution->gains[i];if(sum==0)break;}
  const auto local=warpPitch(r,distribution->pitches[i],controls.crossSync);if(!local)return false;
  const auto period=advanced_control::pitchFromExponential(r.exponential,distribution->pitches[i],context.rateY43,context.unityY17,true);
  const auto syncPeriod=advanced_control::pitchFromExponential(r.exponential,*local,context.rateY43,context.unityY17,true);
  const auto gains=pairedAmplitude(r,*subMix,distribution->gains[i]);if(!period||!syncPeriod||!gains)return false;
  result.periods[i]=*period;result.syncPeriods[i]=*syncPeriod;result.mainGains[i]=(*gains)[0];result.subGains[i]=(*gains)[1];
  if(!event(r,state.events[i],global,scratch,output,context.geometry,*syncPeriod,*period,(*gains)[0],(*gains)[1]))return false;
 }
 if(&audio==&destination){if(!integrate(state.prepare,state.integrate,output,context.geometry,*increment,context.tailGain))return false;final=output;}
 else if(!integrate(state.prepare,state.integrate,output,final,context.geometry,*increment,context.tailGain))return false;
 original=state;shared=global;globals=scratch;audio=output;destination=final;published=result;return true;
}

struct Construction {
 std::array<Word,3> density{};
 std::array<Word,23> distribution{};
 std::array<Word,36> prepare{};
 std::array<std::array<Word,11>,9> events{};
 std::array<Word,5> integrate{};
};
// Literal original constructors59394/59417/57F11/57FFB/57F61. Allocation
// and compiler-selected temporary addresses are inputs, never invented here.
inline std::optional<Construction> constructPorts(const std::array<unsigned,23>& distribution,
        const std::array<unsigned,2>& density,const std::array<unsigned,2>& prepare,
        const std::array<std::array<unsigned,5>,9>& events,const std::array<unsigned,4>& integrate)noexcept{
 const auto address=[](unsigned at){return at<=0xffffffu;};
 for(auto at:distribution)if(!address(at))return {};for(auto at:density)if(!address(at))return {};for(auto at:prepare)if(!address(at))return {};
 for(auto row:events)for(auto at:row)if(!address(at))return {};for(auto at:integrate)if(!address(at))return {};
 Construction result;for(unsigned i=0;i<23;++i)result.distribution[i]=Word(distribution[i]);
 result.density={Word(density[0]),Word(density[1]),-8388608};
 result.prepare[1]=Word(prepare[0]);result.prepare[2]=Word(prepare[1]);
 for(unsigned i=0;i<9;++i){const auto& a=events[i];result.events[i]={0,Word(a[4]),Word(a[1]),Word(a[0]),Word(a[2]),Word(a[3]),0,0,0,0,0};}
 for(unsigned i=0;i<4;++i)result.integrate[i]=Word(integrate[i]);return result;
}
struct Ports {
 unsigned temporaryBase=0,outputBase=0,prepareStateAddress=0;
 bool valid()const noexcept{return temporaryBase&&outputBase&&prepareStateAddress&&temporaryBase<=0xffffffu-544&&outputBase<=0xffffffu-544&&prepareStateAddress<=0xffffffu-33;}
 bool disjointOrEqual()const noexcept{return temporaryBase==outputBase||temporaryBase+544<=outputBase||outputBase+544<=temporaryBase;}
};
// Graph state is value-owned. FX pair and primary Y34 stay in their canonical
// owners; only synchronous stage-local copies exist during a transaction.
class Source final {
public:
 bool restoreActual(const State& actual,const Ports& ports)noexcept{
  if(!actual.valid()||!ports.valid()||!ports.disjointOrEqual())return false;state_=actual;ports_=ports;ready_=true;return true;
 }
 bool constructActual(const Ports& ports)noexcept{return restoreActual(State{},ports);}
 const State& state()const noexcept{return state_;}
 const Ports& ports()const noexcept{return ports_;}
 bool service(const Resources& resources,const part_control::PartSnapshot& part,unsigned lane,
        primary_control::Scratch& primary,Word& actualY35,Word& actualY57F0F,Word& actualX1F16,fx_global::Owner& fx,
        Buffer& temporary,Buffer& output,const Context& context,Result& result)noexcept{
  if(!ready_||!word(actualY35)||!word(actualY57F0F)||!word(actualX1F16)||!primary.valid()||!fx.initialized()||
     (ports_.temporaryBase==ports_.outputBase)!=(&temporary==&output))return false;
  const auto controls=bindControls(part,primary,lane);if(!controls)return false;
  auto state=state_;auto pair=*fx.snapshot();EventShared scratch{primary.y34,actualY35};auto input=temporary;auto destination=output;Result next;
  if(!process(resources,state,pair,scratch,input,&temporary==&output?input:destination,*controls,context,next))return false;
  if(!fx.publish(pair))return false;state_=state;primary.y34=scratch.y34;actualY35=scratch.y35;actualY57F0F=raw(ports_.prepareStateAddress);actualX1F16=next.x1F16;temporary=input;if(&temporary!=&output)output=destination;result=next;return true;
 }
private:bool ready_=false;State state_{};Ports ports_{};
};
} // namespace virion::ti2::hypersaw_word

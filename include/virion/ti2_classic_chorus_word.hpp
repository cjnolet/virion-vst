#pragma once
#include "ti2_classic_delay.hpp"
#include "ti2_part_control_owner.hpp"
namespace virion::ti2::classic_chorus_word {
using Word=classic_delay::Word;using I=classic_delay::I;using Stereo=classic_delay::Stereo;
namespace rt=dsp_lab::runtime;constexpr I unit=classic_delay::unit;
using classic_delay::word;using classic_delay::transfer;using classic_delay::wrap;using classic_delay::shift;using classic_delay::raw;using classic_delay::high;
// Actual P50C13 channel: one normal1024-word Y-space circular region. External
// Y words share the canonical external aperture with X, including aliases.
struct Ring {static constexpr unsigned count=1024;std::array<Word,count> words{};unsigned cursor=0;
 bool valid()const noexcept{if(cursor>=count)return false;for(auto w:words)if(!word(w))return false;return true;}};
struct State {
 std::array<Word,2> delayHistory{}; // X/Y PART59; full56 return transfers here
 Word baseDelayX5A=0,feedbackY5A=0,depthX5B=0,rawDepthY5B=0,dryX5C=0,wetY5C=0;
 Word rawRateX56=0; lfo_words::State phase{};lfo_words::Descriptor oscillator{};
 bool valid()const noexcept{for(auto w:{delayHistory[0],delayHistory[1],baseDelayX5A,feedbackY5A,depthX5B,rawDepthY5B,dryX5C,wetY5C,rawRateX56,phase.rateBasis,phase.unusedY0,phase.phase,phase.phaseHistory,phase.waveHistory,phase.randomHistory,oscillator.rate,oscillator.offset,oscillator.contour,oscillator.clock})if(!word(w))return false;return oscillator.flags<=0xffffffu&&oscillator.waveform<=0xfffffu;}
};
struct Context {Word rampYB48=0;unsigned lfoShift4856B=0;std::optional<lfo_words::SourceContext> noise;
 std::optional<classic_delay::Memory> memory;
 const classic_delay::WriteJournal* priorEqPhaserWrites=nullptr;const classic_delay::CombWriteJournal* priorCombWrites=nullptr;
 bool valid()const noexcept{return word(rampYB48)&&lfoShift4856B<=7&&(!noise||word(noise->noise4C000))&&(!memory||memory->contains(memory->base,memory->count));}};
// One channel, preserving the original initial interpolation,63-step loop,
// final nonincrementing iteration and logical B1 operations. No rounding.
inline bool channel(Ring& ring,unsigned originalBase,Word& retained,Word baseDelay,Word depth,Word phase,Word rampClock,Word feedback,Word dry,Word wet,std::array<Word,64>& audio,classic_delay::WriteJournal* writes=nullptr,const classic_delay::Memory* memory=nullptr,const classic_delay::WriteJournal* priorEqPhaserWrites=nullptr,const classic_delay::CombWriteJournal* priorCombWrites=nullptr)noexcept {
 if(!ring.valid()||(originalBase&1023u))return false;
 for(auto w:{retained,baseDelay,depth,phase,rampClock,feedback,dry,wet})if(!word(w))return false;for(auto w:audio)if(!word(w))return false;
 I b=rt::detail::floorShiftI64<13>(I(retained)*unit);
 I a=rt::detail::floorShiftI64<13>(wrap(I(baseDelay)*unit+2*I(phase)*depth));
 const auto step=transfer(shift(wrap(a-b),7));const auto increment=2*I(step)*rampClock;b=wrap(b+increment);
 unsigned position=originalBase+ring.cursor;const auto advance=[&](Word delta,rt::AddressDirection direction){const auto at=rt::advanceCircularAddress24(position,delta,{1024,1023},direction);if(!at)return false;position=*at;return true;};
 const auto read=[&](unsigned at)->std::optional<Word>{if(writes)if(const auto w=writes->latest(at))return w;if(at>=originalBase&&at<originalBase+1024)return ring.words[at-originalBase];if(priorEqPhaserWrites)if(const auto w=priorEqPhaserWrites->latest(at))return w;if(priorCombWrites)if(const auto w=priorCombWrites->latest(at))return w;if(!memory||!memory->contains(at,1)||!word(memory->at(at)))return {};return memory->at(at);};
 const auto write=[&](unsigned at,Word value){if(at>=originalBase&&at<originalBase+1024)ring.words[at-originalBase]=value;else if(!writes||!memory||!memory->contains(at,1))return false;if(writes&&!writes->stage(at,value))return false;return true;};
 auto offset=raw(rt::detail::floorShiftI64<24>(b));if(!advance(offset,rt::AddressDirection::add))return false;
 for(unsigned i=0;i<64;++i){
  b=high(b,(unsigned(raw(rt::detail::floorShiftI64<24>(b)))<<1)&0xffffffu);b=rt::detail::floorShiftI64<1>(b);const auto fraction=raw(b);
  const auto first=read(position);if(!first||!advance(1,rt::AddressDirection::add))return false;
  const auto second=read(position);if(!second||!advance(offset,rt::AddressDirection::subtract))return false;
  const auto interpolated=transfer(I(*first)*unit+2*I(fraction)*(I(*second)-*first));
  b=shift(b,1);b=high(b,(unsigned(raw(rt::detail::floorShiftI64<24>(b)))&0xffffffu)>>1);
  if(i<63)b=wrap(b+increment);
  const auto input=audio[i];const auto stored=transfer(I(input)*unit+2*I(interpolated)*feedback);
  if(!write(position,stored))return false;
  audio[i]=transfer(2*(I(wet)*interpolated+I(dry)*input));
  offset=raw(rt::detail::floorShiftI64<24>(b));if(i<63&&!advance(offset,rt::AddressDirection::add))return false;
 }
 if(position<originalBase||position>=originalBase+1024)return false;retained=transfer(shift(b,13));ring.cursor=position-originalBase;return true;
}
struct Resources {
 std::array<std::array<Word,2>,3> mix{};Word predecessor4696C=0;std::array<Word,6> waveformCallbacks{};
 static constexpr unsigned count=13,byteSize=32+3*count;
 bool valid()const noexcept{for(auto row:mix)for(auto w:row)if(!word(w))return false;if(!word(predecessor4696C))return false;for(auto w:waveformCallbacks)if(w<=0||w>0xfffff)return false;return true;}
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept{
  if(!bytes||size!=byteSize)return {};constexpr std::array<unsigned,8> header{{0x48435656,1,0x50bb1,3,2,6,1,count}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  unsigned i=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(bytes+32,count*3,i++,{3,24,dsp_lab::ByteOrder::little}));};Resources r;
  for(auto& row:r.mix)for(auto& w:row)w=get();r.predecessor4696C=get();for(auto& w:r.waveformCallbacks)w=get();if(!r.valid())return {};return r;
 }
};
// Actual56E47/4C/53/5F/66/5A receiver publication words.105's
// classic mix producer has no corresponding566xx write.
struct ReceiverWords {Word mix2_566AA=0,rate566AB=0,depth566AC=0,crossover566AD=0,delay566AE=0,feedback566AF=0;};
inline bool mix2FromY0(ReceiverWords& receivers,Word rawQ16)noexcept{if(!classic_delay::rawControl(rawQ16))return false;receivers.mix2_566AA=rawQ16;return true;}
inline bool crossoverFromY0(ReceiverWords& receivers,Word rawQ16)noexcept{if(!classic_delay::rawControl(rawQ16))return false;receivers.crossover566AD=rawQ16;return true;}
inline bool mix(State& s,const Resources& resources,Word rawQ16)noexcept{
 if(!resources.valid()||!classic_delay::rawControl(rawQ16))return false;
 const I q=rawQ16>=0x7e0000?2*I(rawQ16)-0x7e0000:rawQ16;const auto coordinate=transfer(2*(I(q)-0x400000)*unit);
 const auto& slope=resources.mix[coordinate<0?1:2];s.dryX5C=transfer(I(resources.mix[0][0])*unit+2*I(coordinate)*slope[0]);s.wetY5C=transfer(I(resources.mix[0][1])*unit+2*I(coordinate)*slope[1]);return true;
}
inline bool depthFromY0(State& s,ReceiverWords& receivers,Word rawQ16)noexcept{
 if(!classic_delay::rawControl(rawQ16)||!s.valid())return false;
 receivers.depth566AC=rawQ16;s.rawDepthY5B=rawQ16;s.depthX5B=transfer(2*I(rawQ16)*transfer((I(0x7fffff)-s.baseDelayX5A)*unit));return true;
}
inline bool delayFromY0(State& s,ReceiverWords& receivers,Word rawQ16)noexcept{
 if(!classic_delay::rawControl(rawQ16)||!s.valid())return false;
 receivers.delay566AE=rawQ16;s.baseDelayX5A=transfer((I(0x800000)-rawQ16)*unit);
 s.depthX5B=transfer(2*I(s.rawDepthY5B)*transfer((I(0x7fffff)-s.baseDelayX5A)*unit));return true;
}
inline bool feedbackFromY0(State& s,ReceiverWords& receivers,Word rawQ16)noexcept{
 if(!classic_delay::rawControl(rawQ16)||!s.valid())return false;
 receivers.feedback566AF=rawQ16;const auto bipolar=transfer(2*(I(rawQ16)-0x400000)*unit);s.feedbackY5A=transfer(2*I(bipolar)*0x7d0000);return true;
}
inline bool rateFromY0(State& s,ReceiverWords& receivers,const Resources& resources,const lfo_words::Resources& waves,Word rawQ16,Word actualRate484B5,Word& notification481AA)noexcept{
 if(!resources.valid()||!classic_delay::rawControl(rawQ16)||!s.valid())return false;
 classic_delay::State temporary;temporary.oscillator=s.oscillator;temporary.rateRawX62=s.rawRateX56;
 if(!classic_delay::lfoRateFromY0(temporary,waves,rawQ16,actualRate484B5,notification481AA,resources.predecessor4696C))return false;
 s.oscillator=temporary.oscillator;s.rawRateX56=temporary.rateRawX62;receivers.rate566AB=rawQ16;return true;
}
inline bool waveformFromY0(State& s,const Resources& resources,Word rawQ16)noexcept{
 if(!resources.valid()||!s.valid())return false;classic_delay::State temporary;temporary.oscillator=s.oscillator;
 if(!classic_delay::lfoWaveFromY0(temporary,rawQ16,resources.waveformCallbacks))return false;s.oscillator=temporary.oscillator;return true;
}
// P50C85 clears only the original X58 allocation cursor. Y58 and the
// descriptor, phase, delay and feedback histories remain physical part cells.
inline bool construct(part_control::PartSnapshot& actual)noexcept{if(!actual.valid())return false;actual.x[0x40+0x58]=0;return true;}
inline void bootstrapWaveCallback(Word& actualXC87)noexcept{actualXC87=0x334;}
struct ImmediateNull {Word actualWetY5C=0,actualCursorX58=0;bool valid()const noexcept{return word(actualWetY5C)&&word(actualCursorX58)&&I(actualWetY5C)+actualCursorX58==0;}};
enum class Status {applied,invalidInput,missingAllocation,missingMemory,uninitialized};
class Graph final {
public:
 bool restore(const std::array<Ring,2>& rings,const std::array<unsigned,2>& originalBases,const State& actual)noexcept{
  if(!actual.valid())return false;for(unsigned ch=0;ch<2;++ch)if(!rings[ch].valid()||(originalBases[ch]&1023u)||originalBases[ch]<0x70000||originalBases[ch]>0xc0000-Ring::count)return false;
  if(originalBases[0]==originalBases[1]&&rings[0].words!=rings[1].words)return false;
  rings_=rings;bases_=originalBases;state_=actual;ready_=true;return true;}
 Status process(Graph& scratch,const lfo_words::Resources& resources,Context& context,Stereo& audio)const noexcept{
  if(!ready_)return Status::uninitialized;if(&scratch==this||!state_.valid()||!context.valid())return Status::invalidInput;
  for(auto row:audio)for(auto w:row)if(!word(w))return Status::invalidInput;
  if(I(state_.wetY5C)+bases_[0]+rings_[0].cursor==0){scratch=*this;scratch.writes_.clear();scratch.memory_={};return Status::applied;}
  if(!classic_delay::validLfoResources(resources))return Status::invalidInput;
  scratch=*this;scratch.writes_.clear();scratch.memory_=context.memory.value_or(classic_delay::Memory{});
  if(context.memory)for(unsigned ch=0;ch<2;++ch){if(!context.memory->contains(bases_[ch],1024))return Status::missingMemory;for(unsigned i=0;i<1024;++i){const auto w=context.memory->at(bases_[ch]+i);if(!word(w))return Status::invalidInput;scratch.rings_[ch].words[i]=w;}}
  if(context.priorCombWrites)for(std::size_t i=0;i<context.priorCombWrites->size();++i){const auto* e=context.priorCombWrites->at(i);for(unsigned ch=0;ch<2;++ch)if(e->address>=bases_[ch]&&e->address<bases_[ch]+1024)scratch.rings_[ch].words[e->address-bases_[ch]]=e->value;}
  if(context.priorEqPhaserWrites)for(std::size_t i=0;i<context.priorEqPhaserWrites->size();++i){const auto* e=context.priorEqPhaserWrites->at(i);for(unsigned ch=0;ch<2;++ch)if(e->address>=bases_[ch]&&e->address<bases_[ch]+1024)scratch.rings_[ch].words[e->address-bases_[ch]]=e->value;}
  auto c=context;auto result=audio;auto& s=scratch.state_;auto descriptor=s.oscillator;descriptor.clock=0;
  const auto lfo=lfo_words::service(s.phase,descriptor,c.lfoShift4856B,&resources,c.noise?&*c.noise:nullptr);if(!lfo)return Status::invalidInput;
  if(!lfo->bipolarAccumulator)return Status::invalidInput;
  const auto firstPhase=transfer(I(0x400000)*unit-*lfo->bipolarAccumulator),secondPhase=transfer((I(0x400000)+lfo->bipolar)*unit);
  for(unsigned ch=0;ch<2;++ch){if(ch&&bases_[0]==bases_[1])scratch.rings_[1].words=scratch.rings_[0].words;
   if(!channel(scratch.rings_[ch],bases_[ch],s.delayHistory[ch],s.baseDelayX5A,s.depthX5B,ch?secondPhase:firstPhase,c.rampYB48,s.feedbackY5A,s.dryX5C,s.wetY5C,result[ch],&scratch.writes_,context.memory?&*context.memory:nullptr,context.priorEqPhaserWrites,context.priorCombWrites))return Status::missingMemory;
  }
  for(std::size_t i=0;i<scratch.writes_.size();++i){const auto* e=scratch.writes_.at(i);for(unsigned ch=0;ch<2;++ch)if(e->address>=bases_[ch]&&e->address<bases_[ch]+1024)scratch.rings_[ch].words[e->address-bases_[ch]]=e->value;}
  context=c;audio=result;return Status::applied;
 }
 void commitMemory()noexcept{for(std::size_t i=0;i<writes_.size();++i){const auto* e=writes_.at(i);if(memory_.contains(e->address,1))memory_.at(e->address)=e->value;}writes_.clear();memory_={};}
 bool refreshOwnedMemory(const classic_delay::Memory& memory)noexcept{if(!ready_)return false;for(auto base:bases_)if(!memory.contains(base,1024))return false;for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)if(!word(memory.at(bases_[ch]+i)))return false;for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<1024;++i)rings_[ch].words[i]=memory.at(bases_[ch]+i);return true;}
 bool publishActualState(const State& actual)noexcept{if(!ready_||!actual.valid())return false;state_=actual;return true;}
 const auto& state()const noexcept{return state_;}const auto& rings()const noexcept{return rings_;}const auto& bases()const noexcept{return bases_;}const auto& allWrites()const noexcept{return writes_;}
private:bool ready_=false;std::array<Ring,2> rings_{};std::array<unsigned,2> bases_{};State state_{};classic_delay::WriteJournal writes_{};classic_delay::Memory memory_{};
};
class Owner final {
public:
 Owner()=default;Owner(const Owner& o){if(o.graph_){graph_=std::make_unique<Graph>(*o.graph_);scratch_=std::make_unique<Graph>(*o.graph_);}}
 Owner& operator=(const Owner& o){if(this!=&o){Owner next(o);swap(next);}return *this;}Owner(Owner&&)=default;Owner& operator=(Owner&&)=default;
 bool restore(const std::array<Ring,2>& rings,const std::array<unsigned,2>& bases,const State& actual){auto g=std::make_unique<Graph>();if(!g->restore(rings,bases,actual))return false;auto scratch=std::make_unique<Graph>();graph_=std::move(g);scratch_=std::move(scratch);staged_=false;return true;}
 Status stage(const lfo_words::Resources& resources,Context& context,Stereo& audio)noexcept{staged_=false;if(!graph_||!scratch_)return Status::uninitialized;const auto status=graph_->process(*scratch_,resources,context,audio);staged_=status==Status::applied;return status;}
 void commit()noexcept{if(staged_){scratch_->commitMemory();graph_.swap(scratch_);staged_=false;}}
 bool publishActualState(const State& actual)noexcept{return graph_&&!staged_&&graph_->publishActualState(actual);}
 bool refreshOwnedMemory(const classic_delay::Memory& memory)noexcept{if(!graph_||staged_)return false;return graph_->refreshOwnedMemory(memory);}
 const Graph* graph()const noexcept{return graph_.get();}const Graph* stagedGraph()const noexcept{return staged_?scratch_.get():nullptr;}
 void swap(Owner& other)noexcept{graph_.swap(other.graph_);scratch_.swap(other.scratch_);std::swap(staged_,other.staged_);}
private:std::unique_ptr<Graph> graph_,scratch_;bool staged_=false;
};
} // namespace virion::ti2::classic_chorus_word

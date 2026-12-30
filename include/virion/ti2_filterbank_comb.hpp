#pragma once
#include "ti2_filterbank_controls.hpp"
#include "ti2_character_graph.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <cstddef>
#include <memory>
#include <utility>
namespace virion::ti2_filterbank::comb {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;
constexpr I unit=I{1}<<24;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
inline Word transfer(I v)noexcept{return rt::floorShiftClampI64x2<24,24>({v,0})[0];}
struct Resources {
 std::array<Word,65> exponential{};std::array<Word,5> constants{};std::array<Word,3> mix{};std::array<Word,2> rateWords{};
 static constexpr unsigned wordCount=75,byteSize=32+wordCount*3;
 bool valid()const noexcept {for(auto v:exponential)if(!word(v))return false;for(auto v:constants)if(!word(v))return false;for(auto v:mix)if(!word(v))return false;for(auto v:rateWords)if(!word(v))return false;return true;}
 static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
  if(!data||size!=byteSize)return {};constexpr std::array<unsigned,8> header{{0x424d4356,1,4,65,5,3,2,0}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  Resources r;unsigned index=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+32,wordCount*3,index++,{3,24,dsp_lab::ByteOrder::little}));};
  for(auto& v:r.exponential)v=get();for(auto& v:r.constants)v=get();for(auto& v:r.mix)v=get();for(auto& v:r.rateWords)v=get();if(!r.valid())return {};return r;
 }
};
// Y43 and Y45 belong to the actual executing DSP. Neither is inferred from a
// host sample rate. The caller serializes original graph/control visits.
struct RateContext {Word y43=0,y45=0;};
struct Controls {Word frequency=0,spread=0,leftFrequency=0,rightFrequency=0,leftDelay=0,rightDelay=0,feedback=0,capacity=0,dry=0,wet=0;};
inline std::optional<Word> delay(const Resources& r,Word frequency,Word rate)noexcept {
 auto b=I(-2796203)*unit+2*I(-5592405)*(I(frequency)+rate);
 b=rt::detail::floorShiftI64<19>(b);
 const auto coordinate=64*(std::uint64_t(b)&0xffffffu);const auto index=unsigned(coordinate>>24);const auto fraction=Word((coordinate&0xffffffu)>>1);
 const auto shift=-2-rt::detail::floorShiftI64<24>(b);
 if(index>=64||shift<0||shift>63)return {};
 const auto accumulator=rt::interpolateSigned24Accumulator(r.exponential[index],r.exponential[index+1],fraction);
 // Large right shifts have no signed-word significance; avoid undefined shifts.
 I value=accumulator;for(I i=0;i<shift;++i)value=rt::detail::floorShiftI64<1>(value);
 return std::max(Word(256),transfer(value));
}
inline std::optional<Controls> controls(const Resources& r,const StoredControls& raw,RateContext rate)noexcept {
 if(!r.valid()||raw.type!=4*65536||!word(rate.y43)||!word(rate.y45))return {};
 for(auto v:{raw.mix,raw.frequency,raw.resonance,raw.slope})if(v<0||v>0x7fffff)return {};
 Controls c;c.frequency=std::min(transfer((I(raw.frequency)+r.constants[0])*unit),r.constants[1]);
 c.spread=transfer(4*I(raw.resonance)*r.constants[4]+-2*I(8388608)*r.constants[4]+I(r.mix[0])*unit);
 c.leftFrequency=transfer((I(c.spread)+c.frequency)*unit);c.rightFrequency=transfer((I(c.frequency)-c.spread)*unit);
 const auto l=delay(r,c.leftFrequency,rate.y43),rr=delay(r,c.rightFrequency,rate.y43);if(!l||!rr)return {};c.leftDelay=*l;c.rightDelay=*rr;
 c.feedback=rt::roundShiftEvenClampI64x2<23,24,rt::IntegerTransferBackend::portable>({I(raw.slope)*r.constants[3],0})[0];
 c.capacity=transfer(2048*I(transfer(2*I(r.constants[2])*0x42aaab))*rate.y45);
 c.wet=transfer(I(r.mix[1])*unit+2*I(raw.mix)*(I(r.mix[2])-r.mix[1]));
 c.dry=transfer(I(r.mix[0])*unit+2*I(raw.mix)*(I(r.mix[2])-r.mix[0]));return c;
}

// Exact P5C1D3/P5C30D signal nodes. Callers supply the allocator's live
// descriptor and ring words. A missing DMA completion is not a zero-filled ring.
struct Ring {
 static constexpr unsigned maximum=32766;
 std::array<Word,maximum> words{};
 unsigned count=0,position=0;
 bool valid()const noexcept {if(!count)return position==0;if(count<2||count>maximum||position>=count)return false;for(unsigned i=0;i<count;++i)if(!word(words[i]))return false;return true;}
 bool restore(const Word* source,unsigned size,unsigned cursor)noexcept {
  if(!source||size<2||size>maximum||cursor>=size)return false;for(unsigned i=0;i<size;++i)if(!word(source[i]))return false;
  count=size;position=cursor;for(unsigned i=0;i<size;++i)words[i]=source[i];return true;
 }
 Word read(I offset)const noexcept{const auto index=(I(position)+offset)%I(count);return words[unsigned(index<0?index+count:index)];}
};
struct Reader {Word previousDelay=0,previousOutput=0;};
struct DelayOwner {Ring first{},second{};bool secondPresent=false;};
inline bool read(const DelayOwner& owner,Reader& reader,Word target,unsigned frames,unsigned shift,
                 Word* output,unsigned capacity)noexcept {
 if(!owner.first.valid()||(owner.secondPresent&&(!owner.second.valid()||!owner.second.count||owner.first.count!=32766))||reader.previousDelay<0||!word(reader.previousDelay)||!word(reader.previousOutput)||
    target<256||target>0x7fffff||frames<2||(frames&1)||frames>128||shift>7||frames!=(1u<<shift)||!output||capacity<frames)return false;
 if(!owner.first.count){for(unsigned i=0;i<frames;++i)output[i]=0;reader.previousDelay=target;return true;}
 auto previous=reader.previousDelay?reader.previousDelay:target;const I delta=I(target)-previous;
 const Ring* ring=&owner.first;
 if(previous>=0x3f8000&&owner.secondPresent){ring=&owner.second;previous-=0x3f0000;}
 I offset=I(ring->count)*unit-I(previous)*131072;
 I change=delta;
 if(offset<0){offset=0;change=0;}
 const I increment=2*change*(65536u>>shift);
 if(delta!=0)offset-=increment;
 // The typed owner contains only these allocated banks. The original AGU
 // performs one wrap; a raw retune whose offsets leave that qualified window
 // requires adjacent original memory, which this API must not fabricate.
 auto probe=offset;for(unsigned i=0;i<frames;++i){const auto index=rt::detail::floorShiftI64<24>(probe);if(index<=-I(ring->count)||index>=I(ring->count))return false;if(delta!=0)probe-=increment;}
 auto last=reader.previousOutput;
 for(unsigned i=0;i<frames;++i){
  const auto index=rt::detail::floorShiftI64<24>(offset);const auto fraction=Word((std::uint64_t(offset)&0xffffffu)>>1);
  const auto a=ring->read(i+index),b=ring->read(i+index+1);
  const auto accumulator=rt::interpolateSigned24Accumulator(last,b,fraction)+(I(a)-last)*unit;
  last=rt::roundShiftEvenClampI64x2<24,24,rt::IntegerTransferBackend::portable>({accumulator,0})[0];output[i]=last;
  if(delta!=0)offset-=increment;
 }
 reader.previousDelay=target;reader.previousOutput=last;return true;
}
inline bool write(DelayOwner& owner,const Word* source,unsigned frames,unsigned available)noexcept {
 if(!owner.first.valid()||(owner.secondPresent&&(!owner.second.valid()||!owner.second.count||owner.first.count!=32766))||!source||frames<2||(frames&1)||frames>128||available<frames)return false;
 for(unsigned i=0;i<frames;++i)if(!word(source[i]))return false;
 if(!owner.first.count)return true;
 for(unsigned i=0;i<frames;++i)owner.first.words[(owner.first.position+i)%owner.first.count]=source[i];
 owner.first.position=(owner.first.position+frames)%owner.first.count;
 if(owner.secondPresent){
  // P5C30D copies the older first-bank interval into the second bank after the
  // first cursor advances. Its fixed0x3f0000/128 separation is original.
  const unsigned separation=0x3f0000u/128+frames;
  const auto start=(owner.first.position+owner.first.count-separation%owner.first.count)%owner.first.count;
  for(unsigned i=0;i<frames;++i)owner.second.words[(owner.second.position+i)%owner.second.count]=owner.first.words[(start+i)%owner.first.count];
  owner.second.position=(owner.second.position+frames)%owner.second.count;
 }
 return true;
}

struct ScheduleHistory {Word target=0,delta=0,shift=0;};
// P5B1E4's retained control subdivision. remaining is original Y30,
// previousRemaining is P00F83's stored Y31 at the start of this outer visit.
inline bool schedule(ScheduleHistory& h,Word& target,unsigned remaining,unsigned total,
                     unsigned baseShift,unsigned minimum,unsigned previousRemaining,unsigned& selected)noexcept {
 if(target<256||target>0x7fffff||h.target<0||!word(h.target)||!word(h.delta)||h.shift<0||h.shift>7||
    baseShift<1||baseShift>7||minimum>baseShift||selected>baseShift||remaining>total||total!=(1u<<baseShift))return false;
 if(remaining==total) {
  auto old=h.target;
  h.delta=previousRemaining>remaining?0:transfer((I(old)-target)*unit);if(previousRemaining>remaining)old=target;h.target=target;
  const auto shortest=std::min(old,target)>>7;
  unsigned shift=baseShift,size=total;while(size>unsigned(shortest)&&shift){size>>=1;--shift;}
  shift=std::max(shift,minimum);h.shift=Word(shift);selected=std::min(selected,shift);
 } else {
  target=h.target;
  const auto product=2*I(remaining)*h.delta+I(remaining)*unit;
  if(product==0)return true;
  const auto b=rt::detail::floorShiftI64<1>(product-I(remaining)*unit);
  // The original ASR baseShift then ASL23 retains the low multiplication bits.
  I ramp=2*b;for(unsigned n=0;n<baseShift;++n)ramp=rt::detail::floorShiftI64<1>(ramp);
  target=transfer(I(h.target)*unit+ramp*8388608);
  auto shift=unsigned(h.shift);while((1u<<shift)>remaining&&shift)--shift;
  selected=std::min(selected,shift);
 }
 return true;
}

struct Layout {std::array<bool,2> outputInPlace{};};
class Graph final {
public:
 // The actual already-allocated rings and their DMA-populated words are input.
 // Construction does not invent allocator success or asynchronous DMA timing.
 bool construct(const std::array<DelayOwner,2>& buffers,Layout layout)noexcept {
  for(const auto& b:buffers)if(!b.first.valid()||(b.secondPresent&&(!b.second.valid()||!b.second.count||b.first.count!=32766)))return false;
  buffers_=buffers;layout_=layout;reader_={};schedule_={};feedback_={};dry_={};wet_={};schedulerRemaining_=0x7fffff;prepared_=true;return true;
 }
 bool process(Graph& scratch,const Resources& resources,const StoredControls& raw,RateContext rate,
              const std::array<Word,2>* input,std::array<Word,2>* output,unsigned frames,
              unsigned shift,unsigned minimumShift)noexcept {
  if(&scratch==this||!prepared_||!input||!output||shift<1||shift>7||frames!=(1u<<shift)||minimumShift>shift)return false;
  for(unsigned i=0;i<frames;++i)for(auto v:input[i])if(!word(v))return false;
  const auto c=controls(resources,raw,rate);if(!c)return false;
  auto& next=scratch;next=*this;
  std::array<std::array<Word,128>,2> wetBuffer{},delayedBuffer{};
  unsigned remaining=frames,offset=0;
  const auto previous=next.schedulerRemaining_;next.schedulerRemaining_=frames;
  Word left=c->leftDelay,right=c->rightDelay;
  unsigned currentShift=shift;
  while(offset<frames) {
   for(;;) {
    unsigned selected=shift;
    if(!schedule(next.schedule_[0],left,remaining,frames,shift,minimumShift,previous,selected)||selected<1)return false;
    if(selected==shift)break;
    const unsigned oldRemaining=remaining,count=1u<<selected;
    if(count>remaining)return false;
    remaining-=count;currentShift=selected;
    if(oldRemaining<frames)break;
   }
   const unsigned selected=currentShift,count=1u<<selected;
   if(count>frames-offset)return false;
   for(unsigned channel=0;channel<2;++channel) {
    auto* delayed=delayedBuffer[channel].data()+offset;const auto target=channel?right:left;
    if(!read(next.buffers_[channel],next.reader_[channel],target,count,selected,delayed,frames-offset))return false;
    virion::ti2::character::GainVector gain;
    if(!gain.begin(c->feedback,next.feedback_[channel],count,selected,false))return false;
    for(unsigned i=0;i<count;++i){const auto sample=gain.stepAdd(delayed[i],input[offset+i][channel]);if(!sample)return false;wetBuffer[channel][offset+i]=*sample;}
    if(!write(next.buffers_[channel],wetBuffer[channel].data()+offset,count,frames-offset))return false;
   }
   offset+=count;
  }
  next.schedulerRemaining_=frames;
  std::array<std::array<Word,2>,128> result{};
  for(unsigned channel=0;channel<2;++channel) {
   virion::ti2::character::GainVector dry,wet;
   if(!dry.begin(c->dry,next.dry_[channel],frames,shift,true)||!wet.begin(c->wet,next.wet_[channel],frames,shift,false))return false;
   for(unsigned i=0;i<frames;++i){const auto d=dry.step(delayedBuffer[channel][i]);if(!d)return false;const auto w=wet.stepAdd(input[i][channel],*d);if(!w)return false;result[i][channel]=*w;}
  }
  for(unsigned i=0;i<frames;++i)output[i]=result[i];return true;
 }
 const auto& buffers()const noexcept{return buffers_;}const auto& readers()const noexcept{return reader_;}
 const auto& schedules()const noexcept{return schedule_;}const auto& feedback()const noexcept{return feedback_;}
 const auto& dry()const noexcept{return dry_;}const auto& wet()const noexcept{return wet_;}
 unsigned schedulerRemaining()const noexcept{return schedulerRemaining_;}
private:
 bool prepared_=false;Layout layout_{};unsigned schedulerRemaining_=0x7fffff;
 std::array<DelayOwner,2> buffers_{};std::array<Reader,2> reader_{};std::array<ScheduleHistory,2> schedule_{};
 std::array<virion::ti2::character::GainHistory,2> feedback_{},dry_{},wet_{};
};

// Setup allocates the two value-owned graphs once. stage() overwrites its
// workspace from the current graph; commit() publishes only after the caller's
// entire MAIN/POSTMIX transaction succeeds. Copies allocate and are setup work.
class Owner final {
public:
 Owner()=default;
 Owner(const Owner& other){if(other.graph_){graph_=std::make_unique<Graph>(*other.graph_);scratch_=std::make_unique<Graph>(*other.graph_);}}
 Owner& operator=(const Owner& other){if(this!=&other){Owner next(other);swap(next);}return *this;}
 Owner(Owner&&)=default;Owner& operator=(Owner&&)=default;
 bool construct(const std::array<DelayOwner,2>& rings,Layout layout) {
  auto graph=std::make_unique<Graph>();if(!graph->construct(rings,layout))return false;
  auto scratch=std::make_unique<Graph>();graph_=std::move(graph);scratch_=std::move(scratch);staged_=false;return true;
 }
 bool stage(const Resources& resources,const StoredControls& raw,RateContext rate,
            const std::array<Word,2>* input,std::array<Word,2>* output,unsigned frames,unsigned shift,unsigned minimumShift)noexcept {
  staged_=false;if(!graph_||!scratch_)return false;
  staged_=graph_->process(*scratch_,resources,raw,rate,input,output,frames,shift,minimumShift);return staged_;
 }
 void commit()noexcept {if(staged_){graph_.swap(scratch_);staged_=false;}}
 const Graph* graph()const noexcept{return graph_.get();}
 void swap(Owner& other)noexcept{graph_.swap(other.graph_);scratch_.swap(other.scratch_);std::swap(staged_,other.staged_);}
private:
 std::unique_ptr<Graph> graph_,scratch_;bool staged_=false;
};
}

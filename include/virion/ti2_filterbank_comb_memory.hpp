#pragma once
#include "ti2_filterbank_comb.hpp"
#include "ti2_delay_writer_buffer.hpp"
namespace virion::ti2_filterbank::comb::canonical {
namespace t=virion::ti2::tape_delay;
namespace db=virion::ti2::delay_buffer;
namespace gb=virion::ti2::gain_buffer;
namespace rc=virion::ti2::resource_completion;
using Audio=std::array<std::array<Word,128>,2>;
inline constexpr std::array<unsigned,27> descriptors{{0x5b93e,0x5b9f0,0x5b812,0x5b93e,0x5b96f,0x5925a,0x5925a,0x5b988,0x5c3bb,0x5c3d8,0x5c3d8,0x5b281,0x5b1de,0x5b288,0x5c1cd,0x5afec,0x5c307,0x5c1cd,0x5afec,0x5c307,0x5b2a2,0x5ba0c,0x5ba0c,0x5af59,0x5afec,0x5af59,0x5afec}};
inline constexpr unsigned nodes=27;
inline constexpr std::array<unsigned,nodes> recordSizes{{3,3,4,3,3,2,2,3,2,3,3,1,4,0,5,5,2,5,5,2,0,4,4,4,5,4,5}};
struct Record {unsigned base=0,count=0;std::array<Word,6> words{};Word continuation=0;};
struct Buffer {unsigned key=0,base=0,prefix=0,count=0;std::array<Word,136> words{};};
struct Snapshot {std::array<Record,nodes> records{};std::array<Buffer,7> buffers{};};
struct LiveWord {unsigned address=0;Word value=0;};
struct Context {
 rc::HeapWords memory{};std::array<Word,80> y{};bool actualY=false;
 std::array<std::array<Word,7>,8> geometry{};bool actualGeometry=false;
 std::array<LiveWord,64> liveX{};unsigned liveXCount=0;
 // Results of actual allocation producer actions, including their existing
 // heap/directory/DMA effects. Absence is never interpreted as allocation0.
 std::array<std::optional<t::Allocation>,2> allocationOutcomes{};
 const void* precedingOwner=nullptr;std::optional<Word>(*precedingWord)(const void*,unsigned)noexcept=nullptr;
 bool valid()const noexcept {
  if(bool(precedingOwner)!=bool(precedingWord)||!actualY||!actualGeometry||liveXCount>liveX.size()||!memory.contains(memory.base,memory.count))return false;
  for(auto w:y)if(!word(w))return false;for(auto row:geometry)for(auto w:row)if(!word(w))return false;
  for(unsigned i=0;i<liveXCount;++i){if(liveX[i].address>0xffffff||!word(liveX[i].value))return false;for(unsigned j=0;j<i;++j)if(liveX[j].address==liveX[i].address)return false;}
  return y[0x16]==1&&y[0x2d]>=1&&y[0x2d]<=7&&y[0x2e]==(1<<y[0x2d])&&y[0x20]==y[0x2d]&&y[0x22]==y[0x2e]&&y[0x24]+1==y[0x22]&&y[0x25]*2==y[0x22]&&y[0x26]+1==y[0x25]&&y[0x2f]==y[0x2d]&&y[0x27]==0&&y[0x49]>=0&&y[0x49]<=y[0x2d];
 }
};
using Journal=rt::FixedWriteJournal<Word,unsigned,8192>;
enum class Status {applied,uninitialized,invalidInput,missingWord,missingAllocation,invalidContinuation,capacity};
// Canonical original buffers and records have explicit supplied backing. Only
// small on-chip/compiled windows are retained; rings remain in the shared heap.
// A single ordered journal serves every channel and node. Failure does not
// publish memory or select the bounded Graph API.
class Graph final {
public:
 bool restore(const Snapshot& actual)noexcept {
  for(unsigned i=0;i<nodes;++i){const auto& r=actual.records[i];if(!r.base||r.count!=recordSizes[i]||r.base>0xffffff-r.count||!word(r.continuation))return false;for(unsigned j=0;j<r.count;++j)if(!word(r.words[j]))return false;}
  for(unsigned i=1;i<nodes;++i)if(actual.records[i].base!=actual.records[i-1].base+actual.records[i-1].count+1)return false;
  constexpr std::array<unsigned,7> keys{{0x578d6,0x578d7,0x578d8,0x578d9,0x57929,0x57932,0x5790a}};
  for(unsigned i=0;i<7;++i){const auto& b=actual.buffers[i];if(b.key!=keys[i]||!b.base||b.prefix>b.base||b.count>b.words.size()||b.count<=b.prefix||std::uint64_t(b.base-b.prefix)+b.count>0x1000000)return false;for(unsigned j=0;j<b.count;++j)if(!word(b.words[j]))return false;}
  // Supplied windows are views of one original X address space. Reject
  // contradictory alias snapshots instead of selecting an arbitrary copy.
  for(unsigned k=0;k<nodes;++k){const auto& r=actual.records[k];for(unsigned i=0;i<=r.count;++i){const unsigned at=r.base+i;const auto v=i<r.count?r.words[i]:r.continuation;for(unsigned j=0;j<k;++j){const auto& other=actual.records[j];if(at>=other.base&&at-other.base<=other.count){const auto d=at-other.base;if(v!=(d<other.count?other.words[d]:other.continuation))return false;}}}}
  for(unsigned k=0;k<7;++k){const auto& b=actual.buffers[k];for(unsigned i=0;i<b.count;++i){const unsigned at=b.base-b.prefix+i;const auto v=b.words[i];for(const auto& r:actual.records)if(at>=r.base&&at-r.base<=r.count){const auto d=at-r.base;if(v!=(d<r.count?r.words[d]:r.continuation))return false;}for(unsigned j=0;j<k;++j){const auto& other=actual.buffers[j];if(at>=other.base-other.prefix&&at-(other.base-other.prefix)<other.count&&v!=other.words[at-(other.base-other.prefix)])return false;}}}
  state_=actual;writes_.clear();memory_={};ready_=true;return true;
 }
 const Snapshot& snapshot()const noexcept{return state_;}
 const Journal& writes()const noexcept{return writes_;}
 std::optional<Word> staged(unsigned at)const noexcept{return writes_.latest(at);}
 bool refreshOwnedMemory(rc::HeapWords actual)noexcept {
  if(!ready_||!actual.contains(actual.base,actual.count))return false;
  const auto valid=[&](unsigned at){return !actual.contains(at,1)||word(actual.at(at));};
  for(const auto& r:state_.records)for(unsigned i=0;i<=r.count;++i)if(!valid(r.base+i))return false;
  for(const auto& b:state_.buffers)for(unsigned i=0;i<b.count;++i)if(!valid(b.base-b.prefix+i))return false;
  for(auto& r:state_.records){for(unsigned i=0;i<r.count;++i)if(actual.contains(r.base+i,1))r.words[i]=actual.at(r.base+i);if(actual.contains(r.base+r.count,1))r.continuation=actual.at(r.base+r.count);}
  for(auto& b:state_.buffers)for(unsigned i=0;i<b.count;++i)if(actual.contains(b.base-b.prefix+i,1))b.words[i]=actual.at(b.base-b.prefix+i);return true;
 }
 void commit()noexcept {
  for(std::size_t i=0;i<writes_.size();++i){const auto* e=writes_.at(i);if(memory_.contains(e->address,1))memory_.at(e->address)=e->value;
   for(auto& r:state_.records){if(e->address>=r.base&&e->address-r.base<r.count)r.words[e->address-r.base]=e->value;else if(e->address==r.base+r.count)r.continuation=e->value;}
   for(auto& b:state_.buffers)if(e->address>=b.base-b.prefix&&e->address-(b.base-b.prefix)<b.count)b.words[e->address-(b.base-b.prefix)]=e->value;}
  writes_.clear();memory_={};
 }
 Status process(Graph& pending,const Resources& resources,Context& actual,const Audio& input,Audio& output)const noexcept {
  if(!ready_)return Status::uninitialized;if(&pending==this||!resources.valid()||!actual.valid())return Status::invalidInput;
  const unsigned outerFrames=unsigned(actual.y[0x2e]);for(auto ch:input)for(unsigned i=0;i<outerFrames;++i)if(!word(ch[i]))return Status::invalidInput;
  pending=*this;pending.writes_.clear();pending.memory_=actual.memory;auto context=actual;auto& n=pending;
  const auto read=[&](unsigned at)->std::optional<Word>{
   if(at>0xffffff)return {};if(const auto w=n.writes_.latest(at))return w;
   if(context.precedingWord)if(const auto w=context.precedingWord(context.precedingOwner,at))return word(*w)?w:std::nullopt;
   if(context.memory.contains(at,1)){const auto w=context.memory.at(at);return word(w)?std::optional<Word>(w):std::nullopt;}
   for(const auto& r:n.state_.records){if(at>=r.base&&at-r.base<r.count)return r.words[at-r.base];if(at==r.base+r.count)return r.continuation;}
   for(const auto& b:n.state_.buffers)if(at>=b.base-b.prefix&&at-(b.base-b.prefix)<b.count)return b.words[at-(b.base-b.prefix)];
   for(unsigned i=0;i<context.liveXCount;++i)if(context.liveX[i].address==at)return context.liveX[i].value;
   if(at>=0x578ca&&at<0x578cf)return resources.constants[at-0x578ca];
   for(unsigned i=0;i<3;++i)if(at==std::array<unsigned,3>{{0x1f03,0x1f04,0x1f0d}}[i])return resources.mix[i];return {};
  };
  const auto mapped=[&](unsigned at){if(context.memory.contains(at,1))return true;for(const auto& r:n.state_.records)if(at>=r.base&&at-r.base<=r.count)return true;for(const auto& b:n.state_.buffers)if(at>=b.base-b.prefix&&at-(b.base-b.prefix)<b.count)return true;for(unsigned i=0;i<context.liveXCount;++i)if(context.liveX[i].address==at)return true;return false;};
  const auto store=[&](unsigned at,Word value){if(!word(value)||!mapped(at)||!n.writes_.stage(at,value))return false;for(unsigned i=0;i<context.liveXCount;++i)if(context.liveX[i].address==at)context.liveX[i].value=value;return true;};
  const auto storeY=[&](unsigned at,Word value){if(at>=context.y.size()||!word(value))return false;context.y[at]=value;return true;};
  const auto setGeometry=[&](unsigned shift){if(shift>7)return false;const auto& row=context.geometry[shift];if(row[0]<1||row[0]>7||row[2]!=(1<<row[0])||row[4]+1!=row[2]||row[5]*2!=row[2]||row[6]+1!=row[5])return false;for(unsigned i=0;i<7;++i)context.y[0x20+i]=row[i];return true;};
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<outerFrames;++i)if(!store(n.state_.buffers[ch].base+i,input[ch][i]))return Status::missingWord;
  unsigned index=0,steps=0;
  while(index<nodes){
   if(++steps>2048)return Status::invalidInput;const auto& record=n.state_.records[index];
   const auto param=[&](unsigned i){return i<record.count?read(record.base+i):std::optional<Word>{};};
   const auto pointer=[&](unsigned i)->std::optional<unsigned>{const auto p=param(i);return p?std::optional<unsigned>(gb::address(*p)):std::nullopt;};
   const auto value=[&](unsigned i)->std::optional<Word>{const auto p=pointer(i);return p?read(*p):std::nullopt;};
   const auto set=[&](unsigned i,Word v){const auto p=pointer(i);return p&&store(*p,v);};
   const auto binary=[&](unsigned count,const auto& f){std::array<Word,3> values{};for(unsigned i=0;i<count;++i){const auto v=value(i);if(!v)return false;values[i]=*v;}const auto result=f(values);return result&&set(count,*result);};
   const unsigned frames=unsigned(context.y[0x22]),shift=unsigned(context.y[0x20]);const Word prefix=context.y[0x27];
   unsigned continuation=0;bool haveContinuation=false;unsigned next=index+1;
   if(index<=8||index==12||index==13||index==20||index==21||index==22){const auto link=read(record.base+record.count);if(!link)return Status::missingWord;continuation=gb::address(*link);haveContinuation=true;}
   if(index==0||index==3){if(!binary(2,[](auto v){return std::optional<Word>(transfer((I(v[0])+v[1])*unit));}))return Status::missingWord;}
   else if(index==1){if(!binary(2,[](auto v){return std::optional<Word>(std::min(v[0],v[1]));}))return Status::missingWord;}
   else if(index==2){if(!binary(3,[](auto v){return std::optional<Word>(transfer(4*I(v[0])*v[1]-2*I(8388608)*v[1]+I(v[2])*unit));}))return Status::missingWord;}
   else if(index==4){if(!binary(2,[](auto v){return std::optional<Word>(transfer((I(v[1])-v[0])*unit));}))return Status::missingWord;}
   else if(index==5||index==6){const auto v=value(0);if(!v)return Status::missingWord;const auto out=delay(resources,*v,context.y[0x43]);if(!out||!set(1,*out))return Status::missingWord;}
   else if(index==7){if(!binary(2,[](auto v){return std::optional<Word>(rt::roundShiftEvenClampI64x2<23,24,rt::IntegerTransferBackend::portable>({I(v[0])*v[1],0})[0]);}))return Status::missingWord;}
   else if(index==8){const auto v=value(0);if(!v||!set(1,transfer(2048*I(transfer(2*I(*v)*0x42aaab))*context.y[0x45])))return Status::missingWord;}
   else if(index==9||index==10){const auto retained=param(0);if(!retained)return Status::missingWord;Word identity=*retained;
    if(!identity){const auto& allocation=context.allocationOutcomes[index-9];if(!allocation||!allocation->valid())return Status::missingAllocation;identity=rc::pointer(allocation->identity);if(identity&&!store(record.base,identity))return Status::missingWord;}
    const auto link=read(record.base+record.count);if(!link)return Status::missingWord;continuation=gb::address(*link);haveContinuation=true;
    if(!set(2,identity))return Status::missingWord;
   }
   else if(index==11){const auto old=param(0);if(!old)return Status::missingWord;context.y[0x31]=*old;if(!store(record.base,context.y[0x2e]))return Status::missingWord;const auto link=read(record.base+record.count);if(!link)return Status::missingWord;continuation=gb::address(*link);haveContinuation=true;context.y[0x30]=context.y[0x2e];context.y[0x32]=*link;context.y[0x33]=rc::pointer(record.base+2);}
   else if(index==12){
    const auto targetPointer=pointer(0);const auto history=param(1),delta=param(2);if(!targetPointer||!history||!delta)return Status::missingWord;
    const auto remain=context.y[0x30],total=context.y[0x2e],base=context.y[0x2d];
    if(remain==total){const auto target=read(*targetPointer);if(!target)return Status::missingWord;Word old=*history;
     const auto difference=context.y[0x31]>remain?Word(0):transfer((I(old)-*target)*unit);if(context.y[0x31]>remain)old=*target;
     if(!store(record.base+1,*target))return Status::missingWord;
     const auto shortest=t::floor(I(std::min(old,*target))*unit,7);Word selected=base;I count=I(total)*unit;
     while(count>shortest&&selected>0){--selected;count=t::floor(count,1);}selected=std::max(selected,context.y[0x49]);
     if(!store(record.base+2,difference)||!store(record.base+3,selected))return Status::missingWord;context.y[0x2f]=std::min(context.y[0x2f],selected);
    }else{
     if(!store(*targetPointer,*history))return Status::missingWord;const I product=2*I(remain)* *delta+I(remain)*unit;
     if(product){I ramp=product-I(remain)*unit;for(Word i=0;i<base;++i)ramp=t::floor(ramp,1);
      const auto target=transfer(I(*history)*unit+ramp*8388608);if(!store(*targetPointer,target))return Status::missingWord;
      const auto retained=param(3);if(!retained||*retained<0||*retained>7)return Status::invalidInput;auto selected=*retained;while((1<<selected)>remain&&selected>0)--selected;context.y[0x2f]=std::min(context.y[0x2f],selected);}
    }
   }
   else if(index==13){const auto selected=context.y[0x2f],base=context.y[0x2d];if(selected!=base){if(selected<0||selected>7)return Status::invalidInput;const Word count=1<<selected,before=context.y[0x30];context.y[0x31]=count;context.y[0x30]=before-count;if(before>=context.y[0x2e]){context.y[0x2f]=base;if(!setGeometry(unsigned(selected)))return Status::invalidInput;next=12;}}}
   else if(index==14||index==17){db::Result r;if(!db::read(record.base,{frames,context.y[0x21],prefix},context.memory,read,store,storeY,r))return Status::missingWord;continuation=r.continuation;haveContinuation=true;}
   else if(index==16||index==19){db::Result r;if(!db::write(record.base,{frames,context.y[0x21],prefix},context.memory,read,store,r))return Status::missingWord;continuation=r.continuation;haveContinuation=true;}
   else if(index==20){if(context.y[0x22]!=context.y[0x2e]){Word after=context.y[0x27]+context.y[0x22];const bool loop=after<context.y[0x2e];if(after>context.y[0x2e])return Status::invalidInput;const bool end=after==context.y[0x2e];if(end)after=0;auto selected=context.y[0x2f];context.y[0x2f]=context.y[0x2d];context.y[0x27]=after;if(end)selected=context.y[0x2d];if(selected!=context.y[0x20]&&!setGeometry(unsigned(selected)))return Status::invalidInput;if(loop)next=12;}}
   else if(index==21||index==22){if(!binary(3,[](auto v){return std::optional<Word>(transfer(I(v[1])*unit+2*I(v[0])*(I(v[2])-v[1])));}))return Status::missingWord;}
   else {gb::Result r;const bool dry=index==23||index==25;if(!(dry?gb::dry(record.base,{frames,shift,prefix},read,store,r):gb::wetAdd(record.base,{frames,shift,prefix},read,store,r)))return Status::missingWord;continuation=r.continuation;haveContinuation=true;}
   if(!haveContinuation){const auto link=read(record.base+record.count);if(!link)return Status::missingWord;continuation=gb::address(*link);}
   const auto expected=index+1<nodes?entry(descriptors[index+1]):gb::address(state_.records.back().continuation);
   if(continuation!=expected)return Status::invalidContinuation;index=next;
  }
  Audio result=output;for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<outerFrames;++i){const auto v=read(n.state_.buffers[ch+2].base+i);if(!v)return Status::missingWord;result[ch][i]=*v;}
  actual=context;output=result;return Status::applied;
 }
 static unsigned entry(unsigned descriptor)noexcept {
  switch(descriptor){case 0x5b93e:return 0x5b944;case 0x5b9f0:return 0x5b9f6;case 0x5b812:return 0x5b818;case 0x5b96f:return 0x5b975;case 0x5925a:return 0x59260;case 0x5b988:return 0x5b98e;case 0x5c3bb:return 0x5c3c1;case 0x5c3d8:return 0x5c3de;case 0x5b281:return 0xf83;case 0x5b1de:return 0x5b1e4;case 0x5b288:return 0x5b28e;case 0x5c1cd:return 0x5c1d3;case 0x5afec:return 0x5aff2;case 0x5c307:return 0x5c30d;case 0x5b2a2:return 0xf8d;case 0x5ba0c:return 0x5ba12;case 0x5af59:return 0x5af5f;default:return 0;}
 }
private:Snapshot state_{};Journal writes_{};rc::HeapWords memory_{};bool ready_=false;
};

// Setup/copies may allocate. Every visit reuses the retained graph pair and
// fixed journals; publication belongs to the enclosing MAIN/POSTMIX commit.
class Owner final {
public:
 Owner()=default;
 Owner(const Owner& other){if(other.graph_){graph_=std::make_unique<Graph>(*other.graph_);scratch_=std::make_unique<Graph>(*other.graph_);}}
 Owner& operator=(const Owner& other){if(this!=&other){Owner copy(other);swap(copy);}return *this;}
 Owner(Owner&&)=default;Owner& operator=(Owner&&)=default;
 bool restore(const Snapshot& actual){auto graph=std::make_unique<Graph>();if(!graph->restore(actual))return false;auto scratch=std::make_unique<Graph>();graph_=std::move(graph);scratch_=std::move(scratch);staged_=false;return true;}
 Status stage(const Resources& r,Context& context,const Audio& input,Audio& output)noexcept {
  staged_=false;if(!graph_||!scratch_)return Status::uninitialized;const auto status=graph_->process(*scratch_,r,context,input,output);staged_=status==Status::applied;return status;
 }
 void commit()noexcept{if(staged_){scratch_->commit();graph_.swap(scratch_);staged_=false;}}
 bool refreshOwnedMemory(rc::HeapWords memory)noexcept{return graph_&&graph_->refreshOwnedMemory(memory);}
 const Graph* graph()const noexcept{return graph_.get();}const Graph* stagedGraph()const noexcept{return staged_?scratch_.get():nullptr;}
 const Journal* writes()const noexcept{return staged_?&scratch_->writes():nullptr;}
 void swap(Owner& other)noexcept{graph_.swap(other.graph_);scratch_.swap(other.scratch_);std::swap(staged_,other.staged_);}
private:std::unique_ptr<Graph> graph_,scratch_;bool staged_=false;
};
} // namespace virion::ti2_filterbank::comb::canonical

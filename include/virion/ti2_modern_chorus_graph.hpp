#pragma once
#include "ti2_modern_chorus_resources.hpp"
#include "ti2_chorus_multirate.hpp"
#include "ti2_gain_buffer.hpp"
#include "ti2_chorus_filter_buffer.hpp"
#include "ti2_delay_buffer.hpp"

namespace virion::ti2::modern_chorus {
using Audio=std::array<std::array<Word,64>,2>;
constexpr unsigned maximumRecordWords=12,maximumBufferWords=128,maximumAllocations=8;
struct Record {unsigned base=0,count=0;std::array<Word,maximumRecordWords> words{};Word continuation=0;bool actualContinuation=false;};
// Pxxxx initializer footprints. Resolved arguments and the actual linker's
// branch displacement are explicit; unwritten record words remain untouched.
inline bool initializeRecord(unsigned descriptor,Record& record,const std::array<Word,6>& arguments,unsigned count,Word branchOffset=0)noexcept {
 const auto expected=arity(descriptor);if(!expected||count!=*expected)return false;
 for(unsigned i=0;i<count;++i)if(!word(arguments[i]))return false;
 if(descriptor==0x54dbe){record.count=0;return true;}
 record.count=count;for(unsigned i=0;i<count;++i)record.words[i]=arguments[i];
 const auto append=[&](Word value){if(record.count==maximumRecordWords)return false;record.words[record.count++]=value;return true;};
 if(descriptor==0x54e05||descriptor==0x54e23){record.count=3;record.words[1]=0;record.words[2]=branchOffset;return word(branchOffset);}
 if(descriptor==0x5c548)std::swap(record.words[1],record.words[2]);
 if(descriptor==0x5ba46)std::swap(record.words[0],record.words[1]);
 if(descriptor==0x5c3d8){record.count=3;record.words[0]=0;record.words[1]=arguments[0];record.words[2]=arguments[1];}
 else if(descriptor==0x5c1cd){record.count=5;record.words[0]=arguments[1];record.words[1]=arguments[0];record.words[2]=0;record.words[3]=arguments[2];record.words[4]=0;}
 else if(descriptor==0x5c26d){record.count=4;record.words[2]=0;record.words[3]=arguments[2];}
 else if(descriptor==0x5b785){if(!append(-8388608)||!append(0))return false;}
 else if(descriptor==0x5af59||descriptor==0x5afec){if(!append(-8388608))return false;}
 else if(descriptor==0x5b758||descriptor==0x5951f||descriptor==0x59581||descriptor==0x5b3e1){if(!append(0)||!append(0))return false;}
 else if(descriptor==0x5969b||descriptor==0x5971f){for(unsigned i=0;i<(descriptor==0x5971f?6u:4u);++i)if(!append(0))return false;}
 else if(descriptor==0x5cfdb){if(!append(0))return false;}
 else if(descriptor==0x5ae68)return false; // nested graph has its own compiled records
 return true;
}
struct Buffer {unsigned key=0,base=0,prefix=0,count=0;std::array<Word,maximumBufferWords> words{};};
struct Binding {unsigned key=0,address=0;};
struct Snapshot {
 unsigned recordCount=0,bufferCount=0,bindingCount=0,allocationCount=0;
 std::array<Record,maximumNodes> records{};
 unsigned nestedCount=0;std::array<Record,4> nested{};
 std::array<Buffer,maximumBuffers> buffers{};
 std::array<Binding,maximumScalars> bindings{};
 std::array<t::Allocation,maximumAllocations> allocations{};
};
struct LiveWord {unsigned address=0;Word value=0;};
struct Context {
 resource_completion::HeapWords memory{};
 std::array<Word,80> y{};bool actualY=false;
 std::array<Word,9> multirateSaved{};bool actualMultirateSaved=false;
 std::array<unsigned,8> m{};bool actualModifiers=false;
 std::array<LiveWord,192> liveX{};unsigned liveXCount=0;
 // Original P5C3DE allocator outcomes are supplied at the actual allocation
 // action. A missing outcome is not success or an invented null allocation.
 std::array<std::optional<t::Allocation>,maximumAllocations> allocationOutcomes{};
 const void* precedingOwner=nullptr;
 std::optional<Word>(*precedingWord)(const void*,unsigned)noexcept=nullptr;
 bool valid()const noexcept {
  if(bool(precedingOwner)!=bool(precedingWord)||!actualY||!actualModifiers||liveXCount>liveX.size()||!memory.contains(memory.base,memory.count))return false;
  for(auto v:y)if(!word(v))return false;for(auto mode:m)if(mode!=0xffffff)return false;for(auto v:multirateSaved)if(!word(v))return false;
  for(unsigned i=0;i<liveXCount;++i){if(liveX[i].address>0xffffff||!word(liveX[i].value))return false;for(unsigned j=0;j<i;++j)if(liveX[j].address==liveX[i].address)return false;}
  return y[0x20]>=1&&y[0x20]<=6&&y[0x22]>=2&&y[0x22]<=64&&y[0x25]*2==y[0x22]&&y[0x26]+1==y[0x25]&&y[0x27]>=0;
 }
};
using Journal=rt::FixedWriteJournal<Word,unsigned,16384>;
enum class Status {applied,uninitialized,invalidInput,missingResource,missingWord,unsupportedKernel,missingAllocation};

// One retained compiled modern Chorus graph. Restored records contain actual
// original argument/history words and buffer addresses. It executes native
// sound-specific kernels, never firmware instructions. Compiler/allocation
// services remain explicit producer actions, not inferred zeroed buffers.
class Graph final {
public:
 bool restore(const Program& program,const Snapshot& actual)noexcept {
  if(!modern_chorus::valid(program)||actual.recordCount!=program.count||actual.bufferCount>maximumBuffers||actual.bindingCount>maximumScalars||actual.allocationCount>maximumAllocations)return false;
  for(unsigned i=0;i<actual.recordCount;++i){const auto& r=actual.records[i];if(program.nodes[i].descriptor==0x54dbe||program.nodes[i].descriptor==0x5ae68){if(r.count)return false;continue;}if(!r.base||!r.actualContinuation||!word(r.continuation)||r.base>0xffffff||r.count>maximumRecordWords||std::uint64_t(r.base)+r.count>0x1000000)return false;for(unsigned j=0;j<r.count;++j)if(!word(r.words[j]))return false;}
  for(unsigned i=0;i<actual.bufferCount;++i){const auto& b=actual.buffers[i];if(!b.base||b.base>0xffffff||b.key>0x7ffff||b.prefix>b.base||b.count>maximumBufferWords||b.prefix>=b.count||std::uint64_t(b.base-b.prefix)+b.count>0x1000000)return false;for(unsigned j=0;j<b.count;++j)if(!word(b.words[j]))return false;for(unsigned j=0;j<i;++j)if(actual.buffers[j].key==b.key)return false;}
  for(unsigned i=0;i<actual.bindingCount;++i){if(actual.bindings[i].key>0x7ffff||actual.bindings[i].address>0xffffff)return false;for(unsigned j=0;j<i;++j)if(actual.bindings[j].key==actual.bindings[i].key)return false;}
  for(unsigned i=0;i<actual.allocationCount;++i)if(!actual.allocations[i].valid())return false;
  if(actual.nestedCount!=(program.selector==6?4u:0u))return false;for(unsigned i=0;i<actual.nestedCount;++i){const auto& r=actual.nested[i];if(!r.base||!r.actualContinuation||!word(r.continuation)||r.count!=(i%2?6u:4u))return false;for(unsigned j=0;j<r.count;++j)if(!word(r.words[j]))return false;}
  unsigned needed=0;for(unsigned i=0;i<program.count;++i)needed+=program.nodes[i].descriptor==0x5c3d8;if(needed!=actual.allocationCount)return false;
  for(unsigned i=0;i<4;++i){bool found=false;for(unsigned j=0;j<actual.bufferCount;++j)found|=actual.buffers[j].key==program.body+i;if(!found)return false;}
  program_=program;state_=actual;writes_.clear();memory_={};ready_=true;return true;
 }
 const Snapshot& snapshot()const noexcept{return state_;}
 const Program& program()const noexcept{return program_;}
 const Journal& writes()const noexcept{return writes_;}
 void commit()noexcept {
  for(std::size_t i=0;i<writes_.size();++i){const auto* e=writes_.at(i);if(memory_.contains(e->address,1))memory_.at(e->address)=e->value;
   for(unsigned j=0;j<state_.recordCount;++j){auto& r=state_.records[j];if(e->address>=r.base&&e->address-r.base<r.count)r.words[e->address-r.base]=e->value;else if(r.actualContinuation&&e->address==r.base+r.count)r.continuation=e->value;}
   for(unsigned j=0;j<state_.nestedCount;++j){auto& r=state_.nested[j];if(e->address>=r.base&&e->address-r.base<r.count)r.words[e->address-r.base]=e->value;else if(r.actualContinuation&&e->address==r.base+r.count)r.continuation=e->value;}
   for(unsigned j=0;j<state_.bufferCount;++j){auto& b=state_.buffers[j];const auto begin=b.base-b.prefix;if(e->address>=begin&&e->address-begin<b.count)b.words[e->address-begin]=e->value;}}
  if(memory_.data)for(unsigned j=0;j<state_.bufferCount;++j){auto& b=state_.buffers[j];const auto begin=b.base-b.prefix;for(unsigned i=0;i<b.count;++i)if(memory_.contains(begin+i,1))b.words[i]=memory_.at(begin+i);}
  writes_.clear();memory_={};
 }
 bool refreshOwnedMemory(const resource_completion::HeapWords& actual)noexcept {
  if(!ready_||!actual.contains(actual.base,actual.count))return false;
  const auto check=[&](const auto& record){for(unsigned i=0;i<record.count;++i)if(actual.contains(record.base+i,1)&&!word(actual.at(record.base+i)))return false;return !record.actualContinuation||!actual.contains(record.base+record.count,1)||word(actual.at(record.base+record.count));};
  for(unsigned j=0;j<state_.recordCount;++j)if(!check(state_.records[j]))return false;for(unsigned j=0;j<state_.nestedCount;++j)if(!check(state_.nested[j]))return false;
  for(unsigned j=0;j<state_.bufferCount;++j){const auto& b=state_.buffers[j];for(unsigned i=0;i<b.count;++i)if(actual.contains(b.base-b.prefix+i,1)&&!word(actual.at(b.base-b.prefix+i)))return false;}
  for(unsigned j=0;j<state_.allocationCount;++j){const auto& a=state_.allocations[j];if(a.identity&&actual.contains(a.identity,8)){auto copy=a;for(unsigned i=0;i<8;++i)copy.descriptor[i]=actual.at(a.identity+i);if(!copy.valid())return false;}}
  const auto copy=[&](auto& record){for(unsigned i=0;i<record.count;++i)if(actual.contains(record.base+i,1))record.words[i]=actual.at(record.base+i);if(record.actualContinuation&&actual.contains(record.base+record.count,1))record.continuation=actual.at(record.base+record.count);};
  for(unsigned j=0;j<state_.recordCount;++j)copy(state_.records[j]);for(unsigned j=0;j<state_.nestedCount;++j)copy(state_.nested[j]);
  for(unsigned j=0;j<state_.bufferCount;++j){auto& b=state_.buffers[j];for(unsigned i=0;i<b.count;++i)if(actual.contains(b.base-b.prefix+i,1))b.words[i]=actual.at(b.base-b.prefix+i);}
  for(unsigned j=0;j<state_.allocationCount;++j){auto& a=state_.allocations[j];if(a.identity&&actual.contains(a.identity,8))for(unsigned i=0;i<8;++i)a.descriptor[i]=actual.at(a.identity+i);}
  return true;
 }
 Status process(Graph& pending,const Resources& resource,Context& actual,const Audio& input,Audio& output)const noexcept {
  if(!ready_)return Status::uninitialized;
  if(&pending==this||!resource.valid()||!actual.valid())return Status::invalidInput;
  for(auto ch:input)for(auto v:ch)if(!word(v))return Status::invalidInput;
  pending=*this;pending.writes_.clear();pending.memory_=actual.memory;auto context=actual;
  auto& n=pending;
  const auto prior=[&](unsigned at)->std::optional<Word>{if(context.precedingWord)return context.precedingWord(context.precedingOwner,at);return {};};
  const auto read=[&](unsigned at)->std::optional<Word>{
   if(at>0xffffff)return {};if(const auto w=n.writes_.latest(at))return w;if(const auto w=prior(at))return w;
   if(context.memory.contains(at,1)){const auto w=context.memory.at(at);return word(w)?std::optional<Word>(w):std::nullopt;}
   for(unsigned j=0;j<n.state_.recordCount;++j){const auto& r=n.state_.records[j];if(at>=r.base&&at-r.base<r.count)return r.words[at-r.base];if(r.actualContinuation&&at==r.base+r.count)return r.continuation;}
   for(unsigned j=0;j<n.state_.nestedCount;++j){const auto& r=n.state_.nested[j];if(at>=r.base&&at-r.base<r.count)return r.words[at-r.base];if(r.actualContinuation&&at==r.base+r.count)return r.continuation;}
   for(unsigned j=0;j<n.state_.bufferCount;++j){const auto& b=n.state_.buffers[j];const auto begin=b.base-b.prefix;if(at>=begin&&at-begin<b.count)return b.words[at-begin];}
   for(unsigned j=0;j<context.liveXCount;++j)if(context.liveX[j].address==at)return context.liveX[j].value;
   return resource.tables.at(at);
  };
  const auto store=[&](unsigned at,Word value){
   if(!word(value)||!read(at)||!n.writes_.stage(at,value))return false;
   for(unsigned j=0;j<context.liveXCount;++j)if(context.liveX[j].address==at)context.liveX[j].value=value;return true;
  };
  const auto vectorAddress=[&](unsigned key)->std::optional<unsigned>{for(unsigned i=0;i<n.state_.bufferCount;++i)if(n.state_.buffers[i].key==key)return n.state_.buffers[i].base;return {};};
  for(unsigned ch=0;ch<2;++ch){const auto base=vectorAddress(program_.body+ch);if(!base)return Status::missingWord;for(unsigned i=0;i<64;++i)if(!store(*base+i,input[ch][i]))return Status::missingWord;}
  if(program_.selector==6&&!context.actualMultirateSaved)return Status::invalidInput;
  struct Entry {const Node* op=nullptr;const Record* record=nullptr;unsigned allocation=0;};
  const std::array<Node,4> nestedOps{{{0,0x595b7,4,{}},{0,0x5969b,2,{}},{0,0x595b7,4,{}},{0,0x5969b,2,{}}}};
  std::array<Entry,maximumNodes+4> entries{};unsigned entryCount=0,allocationCount=0;
  for(unsigned i=0;i<program_.count;++i){const auto& op=program_.nodes[i];if(op.descriptor==0x5ae68){for(unsigned j=0;j<4;++j)entries[entryCount++]={&nestedOps[j],&n.state_.nested[j],allocationCount};}else{entries[entryCount++]={&op,&n.state_.records[i],allocationCount};allocationCount+=op.descriptor==0x5c3d8;}}
  for(unsigned index=0;index<entryCount;++index){
   const auto& op=*entries[index].op;if(op.descriptor==0x54dbe)continue;
   const auto& record=*entries[index].record;const auto allocation=entries[index].allocation;const auto param=[&](unsigned i)->std::optional<Word>{if(i>=record.count)return {};return read(record.base+i);};
   const auto pointer=[&](unsigned i)->std::optional<unsigned>{const auto p=param(i);return p?std::optional<unsigned>(unsigned(*p)&0xffffffu):std::nullopt;};
   const auto value=[&](unsigned i)->std::optional<Word>{const auto p=pointer(i);return p?read(*p):std::nullopt;};
   const auto set=[&](unsigned i,Word v){const auto p=pointer(i);return p&&store(*p,v);};
   const auto history=[&](unsigned i,Word v){return i<record.count&&store(record.base+i,v);};
   const auto binary=[&](unsigned count,const auto& function){std::array<Word,4> v{};for(unsigned i=0;i<count;++i){const auto w=value(i);if(!w)return false;v[i]=*w;}const auto out=function(v);return out&&set(count,*out);};
   const auto frames=unsigned(context.y[0x22]),exponent=unsigned(context.y[0x20]),prefix=unsigned(context.y[0x27]);
   if(op.descriptor==0x54e05||op.descriptor==0x54e23){
    const auto current=value(0),previous=param(1);if(!current||!previous)return Status::missingWord;
    Word retained=0;bool active=false;
    if(op.descriptor==0x54e05){retained=*current;active=I(*current)+*previous!=0;}
    else {const auto reload=read(0x1fa7);if(!reload)return Status::missingWord;retained=*current?*reload:std::max(Word(0),*previous-Word(frames));active=I(*current)+retained!=0;}
    if(!history(1,retained))return Status::missingWord;
    if(!active){unsigned target=index+1;for(;target<entryCount;++target)if(entries[target].op->descriptor==0x54dbe&&entries[target].op->args[0]==op.args[1])break;if(target==entryCount)return Status::invalidInput;const auto displacement=param(2);if(!displacement||((std::uint64_t(record.base)+2+std::uint64_t(I(*displacement)))&0xffffffu)!=entries[target].record->base)return Status::invalidInput;index=target;}
   }else if(op.descriptor==0x5cfdb){
    const auto target=pointer(0),source=pointer(1),destination=pointer(2);const auto old=param(3),continuation=read(record.base+4),blocked=read(0x5cfaf);if(!target||!source||!destination||!old||!continuation||!blocked)return Status::missingWord;if(*blocked)continue;
    const auto current=read(*target),reload=read(0x1fa7);if(!current||!reload)return Status::missingWord;const auto count=*current!=0x400000?*reload:std::max(Word(0),*old-Word(frames));const auto last=read(0x5cfb0);if(!last||!history(3,count))return Status::missingWord;
    const auto selected=count?count:*last;if(!selected)continue;if(!store(0x5cfb0,selected))return Status::missingWord;
    if(*last<=0)for(unsigned i=0;i<frames;++i){const auto sample=read(*source+i);if(!sample||!store(*destination+i,*sample))return Status::missingWord;}
   }else if(op.descriptor==0x5b2c4||op.descriptor==0x5b303||op.descriptor==0x5b489||op.descriptor==0x5b3e1){
    namespace multi=chorus_multirate;multi::State state;state.unitY16=context.y[0x16];for(unsigned i=0;i<7;++i)state.geometry[i]=context.y[0x20+i];state.prefixY27=context.y[0x27];state.exponentY2D=context.y[0x2d];state.framesY2E=context.y[0x2e];state.rateY43=context.y[0x43];state.periodY44=context.y[0x44];state.inverseY45=context.y[0x45];state.saved=context.multirateSaved;
    const multi::Addressing modifiers{context.m[0],context.m[1],context.m[2]};const auto lookup=[&](unsigned address)->std::optional<std::array<Word,7>>{std::array<Word,7> row{};for(unsigned i=0;i<7;++i){const auto w=resource.tables.at(address+i);if(!w)return {};row[i]=*w;}return row;};multi::Status result=multi::Status::invalidInput;
    if(op.descriptor==0x5b2c4){const auto selector=value(0);if(!selector)return Status::missingWord;result=multi::setup(state,*selector,modifiers,lookup);}
    else if(op.descriptor==0x5b303)result=multi::restore(state,modifiers,lookup);
    else {const auto source=pointer(0),destination=pointer(1);if(!source||!destination)return Status::missingWord;const auto writable=[&](unsigned at){return bool(read(at));};
     if(op.descriptor==0x5b489){multi::JoinResult joined;result=multi::join(state,*source,*destination,modifiers,read,writable,joined);if(result==multi::Status::applied)for(std::size_t i=0;i<joined.writes.size();++i){const auto* e=joined.writes.at(i);if(!store(e->address,e->value))return Status::missingWord;}}
     else{const auto raw=param(2),filtered=param(3);if(!raw||!filtered)return Status::missingWord;multi::SamplerResult sampled;result=multi::sample(state,{*raw,*filtered},*source,*destination,modifiers,read,writable,sampled);if(result==multi::Status::applied){for(std::size_t i=0;i<sampled.writes.size();++i){const auto* e=sampled.writes.at(i);if(!store(e->address,e->value))return Status::missingWord;}if(!history(2,sampled.history.previousRaw)||!history(3,sampled.history.previousFiltered))return Status::missingWord;}}
    }
    if(result!=multi::Status::applied)return Status::missingResource;context.y[0x16]=state.unitY16;for(unsigned i=0;i<7;++i)context.y[0x20+i]=state.geometry[i];context.y[0x27]=state.prefixY27;context.y[0x2d]=state.exponentY2D;context.y[0x2e]=state.framesY2E;context.y[0x43]=state.rateY43;context.y[0x44]=state.periodY44;context.y[0x45]=state.inverseY45;context.multirateSaved=state.saved;
   }else if(op.descriptor==0x5d008){const auto source=pointer(0),first=pointer(1),second=pointer(2);if(!source||!first||!second)return Status::missingWord;const auto blocked=read(0x5cfb0),input=read(*source);if(!input||!blocked)return Status::missingWord;const auto out=rotaryCrossfade(*input,*blocked);if(!out||!store(*first,(*out)[0])||!store(*second,(*out)[1]))return Status::missingWord;
   }else if(op.descriptor==0x5c3bb){const auto input=value(0);if(!input)return Status::missingWord;const auto out=rotaryTime(*input,context.y[0x45]);if(!out||!set(1,*out))return Status::missingWord;
   }else if(op.descriptor==0x5ba27){if(!binary(2,[](auto v){return rotaryShape(v[0],v[1]);}))return Status::missingWord;
   }else if(op.descriptor==0x5ee5f){if(!binary(2,[](auto v){return rotaryAttenuation(v[0],v[1]);}))return Status::missingWord;
   }else if(op.descriptor==0x5b812){if(!binary(3,[](auto v){return rotaryPhaseOffset(v[0],v[1],v[2]);}))return Status::missingWord;
   }else if(op.descriptor==0x5bb62){const auto coordinate=value(0),gain=value(1);if(!coordinate||!gain)return Status::missingWord;const auto first=pointer(2),second=pointer(3);if(!first||!second)return Status::missingWord;const auto out=rotaryPan(*coordinate,*gain,[&](I at){return resource.tables.at(at);});if(!out||!store(*first,(*out)[0])||!store(*second,(*out)[1]))return Status::missingResource;
   }else if(op.descriptor==0x59503){const auto first=value(0),second=value(1);if(!first||!second)return Status::missingWord;const auto a=context.y[0x38],b=context.y[0x39];context.y[0x38]=transfer(2*I(b)* *first+2*I(a)* *second);context.y[0x39]=transfer(2*I(b)* *first-2*I(a)* *second);
   }else if(op.descriptor==0x5af35){const auto first=pointer(0),second=pointer(1),destination=pointer(2);if(!first||!second||!destination)return Status::missingWord;auto a=read(*first+prefix),b=read(*second+prefix);if(!a||!b)return Status::missingWord;for(unsigned i=0;i<frames;++i){const auto out=transfer((I(*a)+*b)*unit);a=read(*first+prefix+i+1);b=read(*second+prefix+i+1);if(!a||!b||!store(*destination+prefix+i,out))return Status::missingWord;}
   }else if(op.descriptor==0x5b93e){if(!binary(2,[](auto v){return std::optional<Word>(transfer((I(v[0])+v[1])*unit));}))return Status::missingWord;
   }else if(op.descriptor==0x5b988){if(!binary(2,[](auto v){return std::optional<Word>(rounded(2*I(v[0])*v[1]));}))return Status::missingWord;
   }else if(op.descriptor==0x5b926){const auto a=value(0),constant=param(2);if(!a||!constant||!set(1,transfer((2*I(*constant)-*a)*unit)))return Status::missingWord;
   }else if(op.descriptor==0x5ba0c){if(!binary(3,[](auto v){return std::optional<Word>(transfer(I(v[1])*unit+2*I(v[0])*(I(v[2])-v[1])));}))return Status::missingWord;
   }else if(op.descriptor==0x5b7f5||op.descriptor==0x5b7d8){
    if(!binary(3,[&](auto v){const auto a=I(v[2])*unit+2*I(v[0])*v[1];return std::optional<Word>(op.descriptor==0x5b7f5?rounded(a+I(v[0])*(unit/2)):t::raw(floor(a,24)));}))return Status::missingWord;
   }else if(op.descriptor==0x5ba46){
    const auto source=value(0);const auto table=pointer(1),destination=pointer(2);if(!source||!table||!destination)return Status::missingWord;
    const auto slope=resource.tables.at(*table);if(!slope)return Status::missingResource;
    const auto minimum=(I(*table)+context.y[0x16])*unit,phase=std::max(minimum,minimum+2*I(*source)* *slope);const auto at=floor(phase,24);const auto a=resource.tables.at(at),b=resource.tables.at(at+1);if(!a||!b||!store(*destination,transfer(rt::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(phase)&0xffffffu)>>1)))))return Status::missingWord;
   }else if(op.descriptor==0x5922e){
    const auto source=value(0);if(!source)return Status::missingWord;const auto out=t::exponential(resource.tables.common,*source,context.y[0x43],context.y[0x17]);if(!out||!set(1,*out))return Status::missingWord;
   }else if(op.descriptor==0x5b785){
    const auto rate=value(0),target=value(1),high=param(3),low=param(4);if(!rate||!target||!high||!low)return Status::missingWord;
    t::Smooth state{*high,unsigned(*low)&0xffffffu};const auto out=t::smooth(state,*rate,*target,exponent);if(!out||!history(3,state.high)||!history(4,t::raw(state.low))||!set(2,*out))return Status::missingWord;
   }else if(op.descriptor==0x5b758){
    const auto source=value(0),initialized=param(2),phase=param(3);if(!source||!initialized||!phase)return Status::missingWord;
    t::Integrator state{*initialized,*phase};t::Random random{context.y[0x4a],context.y[0x4b]};const auto out=t::integrate(state,*source,exponent,random);if(!out||!history(2,state.initialized)||!history(3,state.phase)||!set(1,*out))return Status::missingWord;context.y[0x4a]=random.y4a;context.y[0x4b]=random.y4b;
   }else if(op.descriptor==0x5b830){if(!binary(3,[&](auto v){return t::oscillator(resource.tables.common,v[0],v[1],v[2]);}))return Status::missingWord;
   }else if(op.descriptor==0x5c548){
    std::array<Word,4> v{};for(unsigned i=0;i<4;++i){const auto w=value(i);if(!w)return Status::missingWord;v[i]=*w;}
    const auto increment=pointer(4),scale=pointer(5);if(!increment||!scale)return Status::missingWord;const auto out=t::rate(resource.tables.common,v[0],v[2],v[1],v[3]);if(!out||!store(*scale,v[2])||!store(*increment,out->increment)||(out->rescaled&&!store(*scale,out->scale)))return Status::missingWord;
   }else if(op.descriptor==0x5c58a){
    const auto a=value(0),b=value(1);if(!a||!b)return Status::missingWord;const auto out=spread(resource.tables.hyper(),*a,*b);if(!out)return Status::missingResource;for(unsigned i=0;i<3;++i)if(!set(i+2,(*out)[i]))return Status::missingWord;
   }else if(op.descriptor==0x5c5ca){
    const auto a=value(0),b=value(1);if(!a||!b)return Status::missingWord;std::array<unsigned,4> destinations{};for(unsigned i=0;i<4;++i){const auto destination=pointer(i+2);if(!destination)return Status::missingWord;destinations[i]=*destination;}const auto out=hyperMix(resource.tables.hyper(),*a,*b,context.y[0x16]);if(!out)return Status::missingResource;for(unsigned i=0;i<4;++i)if(!store(destinations[i],(*out)[i]))return Status::missingWord;
   }else if(op.descriptor==0x5c612){if(!binary(3,[&](auto v){return frequencyLimit(v[0],v[1],v[2],context.y[0x43],context.y[0x16]);}))return Status::missingWord;
   }else if(op.descriptor==0x594a2){
    const auto cutoff=value(0),gain=value(1),callback=param(2);if(!cutoff||!gain||!callback||(*callback!=0&&*callback!=0x4594c8&&*callback!=0x4594cd))return Status::missingWord;
    const auto c=distortion_spice_word::firstOrder(resource.controls,*cutoff,*gain,context.y[0x43],*callback==0x4594cd);if(!c)return Status::missingResource;
    context.y[0x34]=*gain;context.y[0x38]=c->b0;context.y[0x39]=c->b1;context.y[0x3a]=c->feedback;
    if(!*callback){const auto coordinate=std::max(Word(0),transfer((I(*cutoff)+context.y[0x43])*unit));const unsigned at=unsigned(coordinate)/65536;const auto fraction=Word((unsigned(coordinate)%65536)*128);context.y[0x38]=rounded(rt::interpolateSigned24Accumulator(resource.controls.firstOrder.curve[at],resource.controls.firstOrder.curve[at+1],fraction));context.y[0x39]=rounded(rt::interpolateSigned24Accumulator(resource.controls.firstOrder.curve[at+129],resource.controls.firstOrder.curve[at+130],fraction));}
   }else if(op.descriptor==0x595b7){
    const auto cutoff=value(0),resonance=value(1),gain=value(2),callback=param(3);if(!cutoff||!resonance||!gain||!callback||(*callback!=0x4595f1&&*callback!=0x4595fb))return Status::missingWord;
    const auto d=ti2_filterbank::denominator(*cutoff,*resonance,*gain,context.y[0x43],resource.controls.denominator);if(!d)return Status::missingResource;
    const auto high=*callback==0x4595fb;const auto numerator=I(*gain)*(I(0x400000)-d->f2+(high?I(d->f1):-I(d->f1)));
    context.y[0x34]=*gain;context.y[0x38]=transfer(floor(numerator,1));context.y[0x39]=transfer(high?-numerator:numerator);context.y[0x3a]=context.y[0x38];context.y[0x3b]=d->f1;context.y[0x3c]=d->f2;
   }else if(op.descriptor==0x5af59||op.descriptor==0x5afec){
    gain_buffer::Result result;const gain_buffer::Geometry geometry{frames,exponent,Word(prefix)};
    if(!(op.descriptor==0x5af59?gain_buffer::dry(record.base,geometry,read,store,result):gain_buffer::wetAdd(record.base,geometry,read,store,result)))return Status::missingWord;
   }else if(op.descriptor==0x5951f||op.descriptor==0x59581||op.descriptor==0x5969b||op.descriptor==0x5971f){
    filter_buffer::Result result;if(!filter_buffer::run(op.descriptor,record.base,frames,Word(prefix),{{context.y[0x38],context.y[0x39],context.y[0x3a],context.y[0x3b],context.y[0x3c]}},read,store,result))return Status::missingWord;
   }else if(op.descriptor==0x5c3d8){
    if(allocation>=n.state_.allocationCount)return Status::missingAllocation;auto& original=n.state_.allocations[allocation];const auto previous=param(0);if(!previous)return Status::missingWord;
    if(!*previous){if(!context.allocationOutcomes[allocation])return Status::missingAllocation;original=*context.allocationOutcomes[allocation];if(!original.valid())return Status::missingAllocation;}
    else if((unsigned(*previous)&0xffffffu)!=original.identity)return Status::missingAllocation;
    if(!history(0,t::raw(original.identity))||!set(2,t::raw(original.identity)))return Status::missingWord;
   }else if(op.descriptor==0x5c1cd||op.descriptor==0x5c26d){
    delay_buffer::Result result;const delay_buffer::Geometry geometry{frames,context.y[0x21],Word(prefix)};const auto storeY=[&](unsigned at,Word value){if(at>=context.y.size()||!word(value))return false;context.y[at]=value;return true;};
    if(!(op.descriptor==0x5c1cd?delay_buffer::read(record.base,geometry,context.memory,read,store,storeY,result):delay_buffer::nearest(record.base,geometry,context.memory,read,store,result)))return Status::missingWord;
   }else if(op.descriptor==0x5c344||op.descriptor==0x5c307){
    const auto identity=value(0);const auto source=pointer(1);if(!identity||!source)return Status::missingWord;unsigned selected=0;for(;selected<n.state_.allocationCount;++selected)if(n.state_.allocations[selected].identity==(unsigned(*identity)&0xffffffu))break;if(selected==n.state_.allocationCount)return Status::missingAllocation;
    t::MemoryVisit memory;if(!memory.restore(n.state_.allocations[selected])||!memory.begin(context.memory,read))return Status::missingWord;
    const auto inputWord=[&](unsigned i){return memory.at(*source+prefix+i,read);};if(!(op.descriptor==0x5c344?memory.writeSignalFrom(inputWord,read,frames):memory.writeFrom(inputWord,read,frames)))return Status::missingWord;
    n.state_.allocations[selected]=memory.allocation();for(std::size_t i=0;i<memory.writes().size();++i){const auto* e=memory.writes().at(i);if(!store(e->address,e->value))return Status::missingWord;}
   }else return Status::unsupportedKernel;
  }
  Audio result{};for(unsigned ch=0;ch<2;++ch){const auto base=vectorAddress(program_.body+2+ch);if(!base)return Status::missingWord;for(unsigned i=0;i<64;++i){const auto v=read(*base+i);if(!v)return Status::missingWord;result[ch][i]=*v;}}
  actual=context;output=result;return Status::applied;
 }
private:
 bool ready_=false;Program program_{};Snapshot state_{};Journal writes_{};resource_completion::HeapWords memory_{};
};
} // namespace virion::ti2::modern_chorus

#pragma once
#include "ti2_resource_completion.hpp"
#include <dsp_lab/runtime_memory.hpp>

namespace virion::ti2::wave_cache {
using Word=std::int32_t;using I=std::int64_t;namespace rc=resource_completion;namespace rt=dsp_lab::runtime;
enum class Space:unsigned {x=0,y=1};
// This original image aliases P/X/Y external RAM from20000 throughbffff.
// The low on-chip X and Y banks remain distinct. These keys describe stores,
// not independently owned copies of the original memory.
inline unsigned key(Space space,unsigned at)noexcept{return at|((at<0x20000?unsigned(space):0u)<<24);}
using Writes=rt::FixedWriteJournal<Word,unsigned,65536>;
inline std::optional<Word> staged(const Writes& writes,Space space,unsigned at)noexcept{return at<=0xbffff?writes.latest(key(space,at)):std::nullopt;}
inline bool word(Word value)noexcept{return rc::word(value);}
inline Word limit(I value)noexcept{return rt::floorShiftClampI64x2<24,24>({value*0x1000000,0})[0];}
inline Word transfer(I accumulator)noexcept{return rt::floorShiftClampI64x2<24,24>({accumulator,0})[0];}
enum class Status {applied,missingWord,invalidInput,capacity,exhausted};
struct Plan {Writes writes;rc::State manager;};
namespace detail {
template<class Read> std::optional<Word> read(const Writes& writes,const Read& original,Space space,unsigned at)noexcept {
 if(at>0xbffff)return {};if(const auto value=staged(writes,space,at))return value;const auto value=original(space,at);return value&&word(*value)?value:std::nullopt;
}
template<class Read> bool store(Writes& writes,const Read& original,Space space,unsigned at,Word value)noexcept {
 return at<=0xbffff&&word(value)&&read(writes,original,space,at).has_value()&&writes.stage(key(space,at),value);
}
}
// P53BDC composition using the already qualified original resource manager.
// The queue/header directory is reconstructed from actual canonical words;
// no incoming block, completion event or successful allocation is inferred.
template<class Read> Status releaseRange(const Read& read,Plan& pending,unsigned first,Word count)noexcept {
 if(!pending.manager.valid()||count<1||!pending.manager.heap.contains(first,unsigned(count)))return Status::invalidInput;
 if(count<=32){
  for(unsigned i=0;i<unsigned(count);++i)if(!detail::store(pending.writes,read,Space::x,first+i,pending.manager.sourceY4D))return Status::capacity;
  return rc::planFreeRange(pending.manager,first,count)==rc::Status::applied?Status::applied:Status::invalidInput;
 }
 struct Block {unsigned identity=0,next=0;Word length=0;};
 struct QueueOwner {rc::State resourceManager;std::array<Block,512> resources{};unsigned resourceHead53B09=0,resourceTail53B0A=0,resourceBusy53B0B=0,resourceCursor53B0C=0;};
 QueueOwner owner;owner.resourceManager=pending.manager;
 std::array<unsigned*,4> queue{{&owner.resourceHead53B09,&owner.resourceTail53B0A,&owner.resourceBusy53B0B,&owner.resourceCursor53B0C}};
 for(unsigned i=0;i<4;++i){const auto value=detail::read(pending.writes,read,Space::x,0x53b09+i);if(!value)return Status::missingWord;*queue[i]=rc::address(*value);}
 unsigned cursor=owner.resourceHead53B09,used=0;
 while(cursor){
  if(used+1==owner.resources.size()||cursor==first||!pending.manager.heap.contains(cursor,2))return Status::invalidInput;
  for(unsigned i=0;i<used;++i)if(owner.resources[i].identity==cursor)return Status::invalidInput;
  const auto length=detail::read(pending.writes,read,Space::x,cursor),next=detail::read(pending.writes,read,Space::x,cursor+1);if(!length||!next)return Status::missingWord;
  owner.resources[used++]={cursor,rc::address(*next),*length};cursor=rc::address(*next);
 }
 owner.resources[used++]={first,0,count};
 if(!detail::store(pending.writes,read,Space::x,first,count)||!detail::store(pending.writes,read,Space::x,0x53b08,Word(first))||!detail::store(pending.writes,read,Space::x,first+1,0))return Status::capacity;
 rc::detail::Plan<QueueOwner> action(owner);action.manager.savedChain53B0D=0x53b08;
 for(unsigned i=0;i<used;++i)if(staged(pending.writes,Space::x,owner.resources[i].identity)||staged(pending.writes,Space::x,owner.resources[i].identity+1))action.headers[i]=true;
 if(action.service()!=rc::Status::applied||action.append(first)!=rc::Status::applied)return Status::invalidInput;
 for(unsigned i=0;i<used;++i)if(action.headers[i]){
  const auto& block=action.blocks[i];if(!detail::store(pending.writes,read,Space::x,block.identity,block.length)||!detail::store(pending.writes,read,Space::x,block.identity+1,rc::pointer(block.next)))return Status::capacity;
 }
 for(unsigned i=0;i<action.fillCount;++i)if(!detail::store(pending.writes,read,Space::x,action.fillFirst+i,action.fillValue))return Status::capacity;
 if(!detail::store(pending.writes,read,Space::x,0x53b08,0))return Status::capacity;
 const std::array<unsigned,4> updated{{action.queue.head,action.queue.tail,action.queue.busy,action.queue.cursor}};
 for(unsigned i=0;i<4;++i)if(!detail::store(pending.writes,read,Space::x,0x53b09+i,rc::pointer(updated[i])))return Status::capacity;
 pending.manager=action.manager;return Status::applied;
}
struct Lookup {unsigned definition=0,slot=0;bool queued=false;};
// P5FC06: a missing entry is queued only when actualY545FD is zero. The
// original static source0 and pending definitions retain distinct identities.
template<class Read> Status lookup(Word source,const Read& read,Writes& output,Lookup& result)noexcept {
 if(!word(source))return Status::invalidInput;Writes next;Lookup out;
 const I selected=source>=65536?rt::detail::floorShiftI64<16>(I(source)):source;
 const auto row=rc::address(limit(std::min<I>(0x5fff1,selected*2+0x5ff2b)));
 const auto rom=detail::read(next,read,Space::x,row);if(!rom)return Status::missingWord;out.slot=row+1;
 if(!*rom)out.definition=0x5fb87;
 else {
  const auto decoded=detail::read(next,read,Space::x,row+1);if(!decoded)return Status::missingWord;
  if(*decoded)out.definition=rc::address(*decoded);
  else {const auto gate=detail::read(next,read,Space::y,0x545fd);if(!gate)return Status::missingWord;
   out.definition=*gate?0x5fb87:0x5fb90;
   if(!*gate){if(!detail::store(next,read,Space::y,0x5fba9,Word(row+1))||!detail::store(next,read,Space::x,row+1,0x5fb90))return Status::capacity;out.queued=true;}
  }
 }
 output=next;result=out;return Status::applied;
}
// P5FBCA clears only decoded pointers; ROM source identities remain intact.
template<class Read> Status invalidatePointers(const Read& read,Writes& output)noexcept {
 Writes next;for(unsigned i=0;i<100;++i)if(!detail::store(next,read,Space::x,0x5ff2c+2*i,0))return Status::missingWord;output=next;return Status::applied;
}
struct AgeCursor {unsigned nextRow=0x5ff2c;bool complete=false;};
namespace detail {
template<class Read> Status ageRow(const Read& read,Plan& next,unsigned row)noexcept {
 const auto pointer=detail::read(next.writes,read,Space::x,row);if(!pointer)return Status::missingWord;
 if(!*pointer||rc::address(*pointer)==0x5fb90)return Status::applied;const auto at=rc::address(*pointer);
 if(!next.manager.heap.contains(at,2))return Status::invalidInput;
 if(!store(next.writes,read,Space::y,0x5fba3,Word(row+2)))return Status::capacity;
 const auto flags=detail::read(next.writes,read,Space::x,at);if(!flags)return Status::missingWord;
 const auto cleared=Word(dsp_lab::sign_extend((unsigned(*flags)&0xffffffu)&~1u,24));
 const I ageValue=std::min<I>(0x15f900,I(cleared)+((*flags&1)?192:-48));
 if(!store(next.writes,read,Space::x,at,limit(ageValue)))return Status::capacity;
 if(ageValue>0)return Status::applied;
 const auto count=detail::read(next.writes,read,Space::x,at+1);if(!count)return Status::missingWord;
 if(!store(next.writes,read,Space::x,row,0))return Status::capacity;
 return releaseRange(read,next,at,*count);
}
}
// Entry-by-entry continuation for a background service that admits genuine
// resource DMA completion events between rows. Publish each successful prefix,
// service the actual event/owner, then resume with that owner's current manager.
template<class Read> Status beginAge(const Read& read,Writes& output,AgeCursor& cursor)noexcept {
 Writes next;AgeCursor out;const auto countdown=detail::read(next,read,Space::y,0x5fbd1);if(!countdown)return Status::missingWord;
 const I value=I(*countdown)-1;if(!detail::store(next,read,Space::y,0x5fbd1,limit(value)))return Status::capacity;
 out.complete=value>0;if(!out.complete&&!detail::store(next,read,Space::y,0x5fbd1,24))return Status::capacity;
 output=next;cursor=out;return Status::applied;
}
template<class Read> Status ageEntry(const Read& read,const rc::State& manager,AgeCursor cursor,Plan& output,AgeCursor& result)noexcept {
 if(!manager.valid()||cursor.complete||cursor.nextRow<0x5ff2c||cursor.nextRow>0x5fff2||(cursor.nextRow-0x5ff2c)%2)return Status::invalidInput;
 Plan next;next.manager=manager;const auto status=detail::ageRow(read,next,cursor.nextRow);if(status!=Status::applied)return status;
 cursor.nextRow+=2;cursor.complete=cursor.nextRow>0x5fff3;output=next;result=cursor;return Status::applied;
}
// P5FBD2 without an intervening DMA completion. This bounded transaction is
// separate from event-interleaved background scheduling; use AgeCursor there.
template<class Read> Status age(const Read& read,const rc::State& manager,Plan& output)noexcept {
 if(!manager.valid())return Status::invalidInput;Plan next;next.manager=manager;AgeCursor cursor;
 const auto started=beginAge(read,next.writes,cursor);if(started!=Status::applied)return started;
 while(!cursor.complete){const auto status=detail::ageRow(read,next,cursor.nextRow);if(status!=Status::applied)return status;cursor.nextRow+=2;cursor.complete=cursor.nextRow>0x5fff3;}
 output=next;return Status::applied;
}
struct Pending {bool found=false;unsigned slot=0,source=0;};
// P5FC2A through5FC4B: select the first pending row and publish its real packed
// source header. Subsequent workspace/decode/FFT actions are separate calls.
template<class Read> Status selectPending(const Read& read,Writes& output,Pending& result)noexcept {
 Writes next;Pending out;if(!detail::store(next,read,Space::y,0x5fba9,0))return Status::missingWord;
 for(unsigned row=0x5ff2b;row<=0x5fff3;row+=2){
  const auto value=detail::read(next,read,Space::x,row+1);if(!value)return Status::missingWord;if(rc::address(*value)!=0x5fb90)continue;
  const auto pointer=detail::read(next,read,Space::x,row);if(!pointer)return Status::missingWord;
  out={true,row+1,rc::address(*pointer)};
  if(!detail::store(next,read,Space::y,0x5fba3,Word(out.slot))||!detail::store(next,read,Space::y,0x5fba9,Word(out.slot)))return Status::capacity;
  constexpr std::array<unsigned,4> targets{{0x5fb9e,0x5fba4,0x5fba6,0x5fba7}};
  for(unsigned i=0;i<4;++i){const auto w=detail::read(next,read,Space::x,out.source+i);if(!w)return Status::missingWord;if(!detail::store(next,read,Space::y,targets[i],*w))return Status::capacity;}
  if(!detail::store(next,read,Space::y,0x5fba2,Word(out.source+4)))return Status::capacity;
  break;
 }
 output=next;result=out;return Status::applied;
}
struct Spectrum {unsigned first=0,allocationWords=0,producedWords=0,sourceCursor=0;};
// P5FDB1 including the real53B0F low interval allocation. Each packed word
// yields three squared signed-byte magnitudes. The final prefetch is required.
template<class Read> Status decodeSpectrum(const Read& read,const rc::State& manager,Plan& output,Spectrum& result)noexcept {
 if(!manager.valid())return Status::invalidInput;Plan next;next.manager=manager;
 const auto exponent=detail::read(next.writes,read,Space::y,0x5fb9e),frames=detail::read(next.writes,read,Space::y,0x5fba4),amplitude=detail::read(next.writes,read,Space::y,0x5fba7),source=detail::read(next.writes,read,Space::y,0x5fba2);
 if(!exponent||!frames||!amplitude||!source)return Status::missingWord;
 if(*exponent<0||*exponent>16||*frames<1)return Status::invalidInput;
 const I count=I(*frames)*(I{1}<<unsigned(*exponent))+3;if(count>0x7fffff||count<3)return Status::invalidInput;
 const auto groups=unsigned((2*count*0x2aaaaa)>>24);if(std::uint64_t(groups)*3+3>Writes::capacity())return Status::capacity;
 if(!detail::store(next.writes,read,Space::y,0x5fdb0,Word(count)))return Status::capacity;
 const auto allocation=rc::allocateInterval(next.manager,Word(count));if(allocation.status!=rc::Status::applied)return Status::exhausted;
 Spectrum out{allocation.first,unsigned(count),groups*3,rc::address(*source)};
 if(!detail::store(next.writes,read,Space::y,0x5fba2,Word(out.first))||!detail::store(next.writes,read,Space::y,0x5fdaf,Word(out.first)))return Status::capacity;
 const auto square=transfer(2*I(*amplitude)*(*amplitude));const auto gain=transfer(rt::detail::floorShiftI64<1>(2*I(square)*0x517cc2));
 auto packed=detail::read(next.writes,read,Space::x,out.sourceCursor++);if(!packed)return Status::missingWord;
 for(unsigned group=0;group<groups;++group){
  for(unsigned byte=0;byte<3;++byte){
   const auto raw=(unsigned(*packed)>>(16-8*byte))&255u;const auto value=Word(dsp_lab::sign_extend(raw<<16,24));
   const auto squared=transfer(2*I(value)*value);const auto decoded=transfer(2*I(squared)*gain);
   if(byte==2){packed=detail::read(next.writes,read,Space::x,out.sourceCursor++);if(!packed)return Status::missingWord;}
   if(!detail::store(next.writes,read,Space::x,out.first+3*group+byte,decoded))return Status::capacity;
  }
 }
 output=next;result=out;return Status::applied;
}
struct Metadata {unsigned first=0,allocationWords=0,row=0,bandRecipe=0,data=0;};
// P5FC4F through5FCA1, consuming actual pitch-band geometry rows, following
// the packed-spectrum decode. No cache payload is published as decoded audio.
template<class Read> Status buildMetadata(const Read& read,const rc::State& manager,Plan& output,Metadata& result)noexcept {
 if(!manager.valid())return Status::invalidInput;Plan next;next.manager=manager;
 const auto exponent=detail::read(next.writes,read,Space::y,0x5fb9e),frames=detail::read(next.writes,read,Space::y,0x5fba4),flags=detail::read(next.writes,read,Space::y,0x5fba6),one=detail::read(next.writes,read,Space::y,0x16),slot=detail::read(next.writes,read,Space::y,0x5fba3);
 if(!exponent||!frames||!flags||!one||!slot)return Status::missingWord;if(*one!=1||*frames<1)return Status::invalidInput;
 const auto index=std::max<I>(0,std::min<I>(9,I(*exponent)+*one)-6);
 const auto row=detail::read(next.writes,read,Space::x,0x5fe51+unsigned(index));if(!row)return Status::missingWord;
 const auto at=rc::address(*row);const auto stride=detail::read(next.writes,read,Space::x,at),bands=detail::read(next.writes,read,Space::x,at+1);if(!stride||!bands)return Status::missingWord;
 if(*stride<0||*bands<1||*bands>10)return Status::invalidInput;const I count=I(*frames)*(*stride)+45;if(count<45||count>0x7fffff)return Status::invalidInput;
 if(!detail::store(next.writes,read,Space::y,0x5fba0,Word(at)))return Status::capacity;
 const auto allocation=rc::allocateInterval(next.manager,Word(count),true,true);if(allocation.status!=rc::Status::applied)return Status::exhausted;
 const unsigned first=allocation.first;unsigned cursor=first;
 if(!detail::store(next.writes,read,Space::y,0x5fba1,Word(first))||!detail::store(next.writes,read,Space::y,rc::address(*slot),Word(first))||!detail::store(next.writes,read,Space::y,0x5fba8,Word(first)))return Status::capacity;
 const std::array<Word,5> header{{*one,Word(count),limit(I(*frames)-*one),*flags,*stride}};
 for(auto value:header)if(!detail::store(next.writes,read,Space::x,cursor++,value))return Status::capacity;
 if(!detail::store(next.writes,read,Space::y,0x5fba5,*frames))return Status::capacity;
 unsigned sourceAt=at+2;
 for(unsigned band=0;band<unsigned(*bands);++band)for(unsigned field=0;field<4;++field){const auto value=detail::read(next.writes,read,Space::x,sourceAt++);if(!value)return Status::missingWord;const auto stored=field?*value:limit(I(*value)+first);if(!detail::store(next.writes,read,Space::x,cursor++,stored))return Status::capacity;}
 if(!detail::store(next.writes,read,Space::y,0x5fba1,Word(first+45))||!detail::store(next.writes,read,Space::y,0x5fba0,Word(sourceAt)))return Status::capacity;
 output=next;result={first,unsigned(count),at,sourceAt,first+45};return Status::applied;
}
// P5FDFB/P5FE2E preserve the actual low scratch banks, and prepare original
// twiddles from the private tables. Their3584-word allocation is genuine.
template<class Read> Status saveWorkspace(const Read& read,const rc::State& manager,Plan& output)noexcept {
 if(!manager.valid())return Status::invalidInput;Plan next;next.manager=manager;const auto allocation=rc::allocateInterval(next.manager,0xe00);if(allocation.status!=rc::Status::applied)return Status::exhausted;
 if(!detail::store(next.writes,read,Space::y,0x5fbaa,Word(allocation.first)))return Status::capacity;unsigned destination=allocation.first;
 for(unsigned base:{0x200u,0x400u,0x600u,0x800u})for(unsigned i=0;i<0x200;++i){
  const auto x=detail::read(next.writes,read,Space::x,base+i);if(!x)return Status::missingWord;if(!detail::store(next.writes,read,Space::x,destination++,*x))return Status::capacity;
  if(base!=0x600){const auto y=detail::read(next.writes,read,Space::y,base+i);if(!y)return Status::missingWord;if(!detail::store(next.writes,read,Space::x,destination++,*y))return Status::capacity;}
 }
 for(unsigned i=0;i<0x200;++i){const auto a=detail::read(next.writes,read,Space::y,0x5f886+i),b=detail::read(next.writes,read,Space::y,0x5f786+i);if(!a||!b)return Status::missingWord;if(!detail::store(next.writes,read,Space::x,0x800+i,limit(4*I(*a)))||!detail::store(next.writes,read,Space::y,0x800+i,limit(4*I(*b))))return Status::capacity;}
 output=next;return Status::applied;
}
template<class Read> Status restoreWorkspace(const Read& read,const rc::State& manager,Plan& output)noexcept {
 if(!manager.valid())return Status::invalidInput;Plan next;next.manager=manager;const auto pointer=detail::read(next.writes,read,Space::y,0x5fbaa);if(!pointer)return Status::missingWord;const unsigned first=rc::address(*pointer);if(!manager.heap.contains(first,0xe00))return Status::invalidInput;unsigned source=first;
 for(unsigned base:{0x200u,0x400u,0x600u,0x800u})for(unsigned i=0;i<0x200;++i){const auto x=detail::read(next.writes,read,Space::x,source++);if(!x)return Status::missingWord;if(!detail::store(next.writes,read,Space::x,base+i,*x))return Status::capacity;if(base!=0x600){const auto y=detail::read(next.writes,read,Space::x,source++);if(!y)return Status::missingWord;if(!detail::store(next.writes,read,Space::y,base+i,*y))return Status::capacity;}}
 const auto released=releaseRange(read,next,first,0xe00);if(released!=Status::applied)return released;output=next;return Status::applied;
}
} // namespace virion::ti2::wave_cache

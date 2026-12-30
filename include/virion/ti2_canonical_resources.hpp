#pragma once
#include "ti2_wave_cache_producer.hpp"

namespace virion::ti2::canonical_resources {
namespace wc=wave_cache;namespace rc=resource_completion;
using Word=wc::Word;using Status=wc::Status;
// Reconcile only firmware RAM-owned manager fields. The borrowed heap and
// genuine DMA issue/event identity remain attached to the caller's resource
// owner. Invalid/missing input preserves pending; no completion is inferred.
template<class Read> Status gatherManager(const Read& read,rc::State& pending)noexcept{
 auto next=pending;const auto get=[&](wc::Space area,unsigned at)->std::optional<Word>{const auto value=read(area,at);return value&&wc::word(*value)?value:std::nullopt;};
 const auto base=get(wc::Space::x,0x53b03),end=get(wc::Space::x,0x53b04),limit=get(wc::Space::x,0x53b05),total=get(wc::Space::x,0x53b06),sentinelFirst=get(wc::Space::x,0x53981),sentinelSize=get(wc::Space::x,0x53982),r3=get(wc::Space::x,0x53b07),chain=get(wc::Space::x,0x53b0d),fill=get(wc::Space::y,0x4d);
 if(!base||!end||!limit||!total||!sentinelFirst||!sentinelSize||!r3||!chain||!fill)return Status::missingWord;
 next.free.base=rc::address(*base);next.free.end=rc::address(*end);next.free.limit=rc::address(*limit);next.free.total=*total;next.free.sentinelStart=*sentinelFirst;next.free.sentinelSize=*sentinelSize;next.savedR3_53B07=rc::address(*r3);next.savedChain53B0D=rc::address(*chain);next.sourceY4D=*fill;
 for(unsigned i=0;i<next.free.entries.size();++i){const auto first=get(wc::Space::x,0x53983+2*i),size=get(wc::Space::x,0x53984+2*i);if(!first||!size)return Status::missingWord;next.free.entries[i]={rc::address(*first),*size};}
 if(!next.valid())return Status::invalidInput;pending=next;return Status::applied;
}
template<class Read,class Journal> Status forwardManager(const Read& read,const Journal& preceding,rc::State& pending)noexcept{
 const auto forwarded=[&](wc::Space area,unsigned at)->std::optional<Word>{if(const auto value=preceding.latest(wc::key(area,at)))return value;return read(area,at);};return gatherManager(forwarded,pending);
}
// Canonical publication for the TI manager's RAM-owned fields. This is shared
// by pending note/free transactions and the resource owner, so subsequent raw
// allocations see the same free table before the outer transaction commits.
template<class Journal> bool stageManager(const rc::State& manager,Journal& writes)noexcept{
 if(!manager.valid())return false;const auto& f=manager.free;
 for(auto row:std::array<std::array<unsigned,2>,8>{{{{0x53b03,f.base}},{{0x53b04,f.end}},{{0x53b05,f.limit}},{{0x53b06,rc::address(f.total)}},{{0x53981,rc::address(f.sentinelStart)}},{{0x53982,rc::address(f.sentinelSize)}},{{0x53b07,manager.savedR3_53B07}},{{0x53b0d,manager.savedChain53B0D}}}})if(!writes.stage(row[0],rc::pointer(row[1])))return false;
 for(unsigned i=0;i<f.entries.size();++i)if(!writes.stage(f.base+2*i,Word(f.entries[i].first))||!writes.stage(f.base+2*i+1,f.entries[i].size))return false;return true;
}
struct FreeRegisters {Word y0=0,y1=0;unsigned r3=0,r6=0;};
// P53B8C changes Y1 when it examines a following bin and Y0 when it merges
// that bin. These are register projections of the same qualified free plan.
inline void freeRegisterProjection(const rc::FreeTable& f,unsigned first,Word count,FreeRegisters& result)noexcept{
 result.y0=count;result.y1=rc::pointer(first);const unsigned rows=(f.end-f.base)/2;
 for(unsigned i=0;i<rows;++i){const auto& row=f.entries[i];if(row.first==first+unsigned(count))return;if(row.first+unsigned(row.size)!=first)continue;if(i+1<rows){result.y1=rc::pointer(f.entries[i+1].first);if(first+unsigned(count)>=f.entries[i+1].first)result.y0=f.entries[i+1].size;}return;}
}
// P53BDC/P53B8C raw-range release, including small CPU fill and large queue/
// DMA arm via the maintained wave-cache resource composition. Completion is
// still a distinct genuine event. All preceding allocator words are forwarded.
template<class Read,class Journal> Status stageReleaseRange(const Read& read,const rc::State& manager,unsigned first,Word count,unsigned actualR3,const Journal& preceding,wc::Plan& output,FreeRegisters& registers)noexcept{
 if(actualR3>0xffffff||count<1)return Status::invalidInput;wc::Plan next;next.manager=manager;
 auto status=forwardManager(read,preceding,next.manager);if(status!=Status::applied)return status;next.manager.originalR3=actualR3;
 for(std::size_t i=0;i<preceding.size();++i){const auto* entry=preceding.at(i);if(!entry||!wc::word(entry->value)||!next.writes.stage(entry->address,entry->value))return Status::capacity;}
 FreeRegisters result{count,rc::pointer(first),actualR3,0x53b08};
 if(count<=32)freeRegisterProjection(next.manager.free,first,count,result);
 else {
  const auto get=[&](unsigned at){return wc::detail::read(next.writes,read,wc::Space::x,at);};const auto head=get(0x53b09),busy=get(0x53b0b);if(!head||!busy)return Status::missingWord;
  auto planned=next.manager;unsigned at=rc::address(*head);for(unsigned visits=0;at&&at!=rc::address(*busy);++visits){if(visits==512)return Status::invalidInput;const auto words=get(at),following=get(at+1);if(!words||!following)return Status::missingWord;freeRegisterProjection(planned.free,at,*words,result);if(rc::planFreeRange(planned,at,*words)!=rc::Status::applied)return Status::invalidInput;at=rc::address(*following);}result.y1=rc::pointer(at);result.r6=0;
 }
 status=wc::releaseRange(read,next,first,count);if(status!=Status::applied)return status;
 if(!stageManager(next.manager,next.writes))return Status::capacity;output=next;registers=result;return Status::applied;
}
// Actual P53BEB: service completed queue blocks before clearing/appending the
// incoming canonical X chain. All stores, free rows, payload DMA fills and the
// new manager event state are returned together. No completion IRQ is inferred.
// read borrows canonical X/Y; preceding is the caller's already staged word
// transaction. manager must describe that transaction's actual free table.
template<class Read,class Journal> Status stageDeferChain(const Read& read,const rc::State& manager,unsigned chainCell,unsigned actualR3,const Journal& preceding,wc::Plan& output)noexcept{
 if(!manager.valid()||chainCell>=0xc0000||actualR3>0xffffff)return Status::invalidInput;
 wc::Plan next;next.manager=manager;
 for(std::size_t i=0;i<preceding.size();++i){const auto* value=preceding.at(i);if(!value||!wc::word(value->value)||!next.writes.stage(value->address,value->value))return Status::capacity;}
 const auto get=[&](wc::Space area,unsigned at){return wc::detail::read(next.writes,read,area,at);};
 const auto put=[&](unsigned at,Word value){return wc::detail::store(next.writes,read,wc::Space::x,at,value);};
 struct Block {unsigned identity=0,next=0;Word length=0;};
 struct QueueOwner {rc::State resourceManager;std::array<Block,512> resources{};unsigned resourceHead53B09=0,resourceTail53B0A=0,resourceBusy53B0B=0,resourceCursor53B0C=0;};
 QueueOwner owner;owner.resourceManager=manager;owner.resourceManager.originalR3=actualR3;owner.resourceManager.savedChain53B0D=chainCell;
 const auto fill=get(wc::Space::y,0x4d);if(!fill)return Status::missingWord;owner.resourceManager.sourceY4D=*fill;
 const std::array<unsigned*,4> cells{{&owner.resourceHead53B09,&owner.resourceTail53B0A,&owner.resourceBusy53B0B,&owner.resourceCursor53B0C}};
 for(unsigned i=0;i<4;++i){const auto value=get(wc::Space::x,0x53b09+i);if(!value)return Status::missingWord;*cells[i]=rc::address(*value);}
 const auto chain=get(wc::Space::x,chainCell);if(!chain)return Status::missingWord;
 unsigned used=0;
 const auto gather=[&](unsigned at)->Status{
  while(at){if(used==owner.resources.size()||!manager.heap.contains(at,2))return Status::invalidInput;for(unsigned i=0;i<used;++i)if(owner.resources[i].identity==at)return Status::invalidInput;
   const auto length=get(wc::Space::x,at),following=get(wc::Space::x,at+1);if(!length||!following)return Status::missingWord;if(*length<1||!manager.heap.contains(at,unsigned(*length)))return Status::invalidInput;
   owner.resources[used++]={at,rc::address(*following),*length};at=rc::address(*following);
  }return Status::applied;
 };
 auto status=gather(owner.resourceHead53B09);if(status!=Status::applied)return status;status=gather(rc::address(*chain));if(status!=Status::applied)return status;
 rc::detail::Plan<QueueOwner> action(owner);
 // A preceding real allocation/header store is coherent in its caller's
 // transaction even though its backing word has not yet been published.
 for(unsigned i=0;i<used;++i)if(next.writes.latest(owner.resources[i].identity)||next.writes.latest(owner.resources[i].identity+1))action.headers[i]=true;
 if(action.service()!=rc::Status::applied||action.append(rc::address(*chain))!=rc::Status::applied)return Status::invalidInput;
 if(!put(0x53b0d,Word(chainCell))||!put(chainCell,0))return Status::capacity;
 for(unsigned i=0;i<used;++i)if(action.headers[i]){const auto& block=action.blocks[i];if(!put(block.identity,block.length)||!put(block.identity+1,rc::pointer(block.next)))return Status::capacity;}
 for(unsigned i=0;i<action.fillCount;++i)if(!put(action.fillFirst+i,action.fillValue))return Status::capacity;
 for(unsigned i=0;i<4;++i){const std::array<unsigned,4> queue{{action.queue.head,action.queue.tail,action.queue.busy,action.queue.cursor}};if(!put(0x53b09+i,rc::pointer(queue[i])))return Status::capacity;}
 if(!stageManager(action.manager,next.writes))return Status::capacity;
 next.manager=action.manager;output=next;return Status::applied;
}
} // namespace virion::ti2::canonical_resources

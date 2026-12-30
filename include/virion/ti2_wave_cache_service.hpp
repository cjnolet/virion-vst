#pragma once
#include "ti2_wave_cache_fft.hpp"
#include "ti2_graph_budget.hpp"

namespace virion::ti2::wave_cache::service {
// One step is one original published prefix. The caller serializes canonical
// memory publication, genuine DMA IRQ admission and the next CPU step.
enum class Phase : unsigned {ageBegin,ageRow,entryBudget,selectPending,savePending,decode,metadata,frameBudget,frame,saveResume,restorePause,restoreFinish,releaseSpectrum,clearActive,done};
enum class Completion : unsigned {more,idle,budget};
enum class Status : unsigned {applied,invalidInput,missingWord,capacity,exhausted,staleEvent,invalidResource};
struct Cursor {Phase phase=Phase::ageBegin;AgeCursor age{};fft::Registers registers{};unsigned status=0;Completion completion=Completion::more;};
struct Result {Cursor cursor;Plan plan;std::optional<fft::FrameResult> frame;std::optional<I> budget;};
struct Scratch {Plan cache;fft::Scratch transform;fft::Plan transformed;};
inline Status convert(wave_cache::Status status)noexcept {
 switch(status){case wave_cache::Status::applied:return Status::applied;case wave_cache::Status::missingWord:return Status::missingWord;case wave_cache::Status::capacity:return Status::capacity;case wave_cache::Status::exhausted:return Status::exhausted;case wave_cache::Status::invalidInput:return Status::invalidInput;}return Status::invalidInput;
}
inline bool valid(const Cursor& c)noexcept {
 if(unsigned(c.phase)>unsigned(Phase::done)||c.status>0xffffff||(c.status&0x202c00u))return false;
 for(unsigned i=0;i<8;++i)if(c.registers.r[i]>0xffffff||c.registers.n[i]>0xffffff||c.registers.m[i]>0xffffff)return false;
 for(unsigned i=0;i<4;++i)if(c.registers.m[i]!=0xffffff)return false;
 return word(c.registers.x0)&&word(c.registers.x1)&&word(c.registers.y0)&&word(c.registers.y1)&&c.registers.a==fft::detail::wrap(c.registers.a)&&c.registers.b==fft::detail::wrap(c.registers.b);
}
inline std::optional<Cursor> begin(const fft::Registers& actual,unsigned status)noexcept {Cursor c;c.registers=actual;c.status=status;if(!valid(c))return {};return c;}
// actualR7 is the original producer pointer observed at this checkpoint. It is
// not a host timer, callback length or invented processing-cost estimate.
template<class Read> Status step(const Read& read,const rc::State& manager,const Cursor& actual,unsigned actualR7,Scratch& scratch,Result& output)noexcept {
 if(!manager.valid()||!valid(actual)||actual.phase==Phase::done||actualR7>0xfffff)return Status::invalidInput;
 auto next=actual;next.completion=Completion::more;scratch.cache.writes.clear();scratch.cache.manager=manager;scratch.cache.manager.originalR3=next.registers.r[3];
 std::optional<fft::FrameResult> frame;std::optional<I> budget;auto status=wave_cache::Status::applied;
 const auto get=[&](Space s,unsigned at){return detail::read(scratch.cache.writes,read,s,at);};
 const auto put=[&](Space s,unsigned at,Word value){return detail::store(scratch.cache.writes,read,s,at,value);};
 switch(actual.phase){
 case Phase::ageBegin:{AgeCursor cursor;status=beginAge(read,scratch.cache.writes,cursor);next.age=cursor;next.phase=cursor.complete?Phase::entryBudget:Phase::ageRow;break;}
 case Phase::ageRow:status=ageEntry(read,scratch.cache.manager,actual.age,scratch.cache,next.age);next.phase=next.age.complete?Phase::entryBudget:Phase::ageRow;break;
 case Phase::entryBudget:case Phase::frameBudget:{
  const auto peak=get(Space::x,0x55249),reader=get(Space::y,0x55247),bank=get(Space::x,0x5524a);if(!peak||!reader||!bank)return Status::missingWord;
  graph_budget::RingMeter meter;meter.peak55249=*peak;const auto observed=meter.observe(actualR7,*reader,*bank);if(!observed)return Status::invalidInput;
  if(!put(Space::x,0x55249,meter.peak55249))return Status::capacity;budget=*observed;
  if(*observed>0x700000){next.phase=actual.phase==Phase::entryBudget?Phase::done:Phase::restorePause;next.completion=actual.phase==Phase::entryBudget?Completion::budget:Completion::more;}
  else if(actual.phase==Phase::frameBudget)next.phase=Phase::frame;
  else {const auto requested=get(Space::y,0x5fba9),active=get(Space::y,0x5fba8);if(!requested||!active)return Status::missingWord;if(!*requested){next.phase=Phase::done;next.completion=Completion::idle;}else next.phase=*active?Phase::saveResume:Phase::selectPending;}
  break;}
 case Phase::selectPending:{Pending selected;status=selectPending(read,scratch.cache.writes,selected);next.phase=selected.found?Phase::savePending:Phase::done;if(!selected.found)next.completion=Completion::idle;break;}
 case Phase::savePending:status=saveWorkspace(read,scratch.cache.manager,scratch.cache);next.phase=Phase::decode;break;
 case Phase::saveResume:{status=saveWorkspace(read,scratch.cache.manager,scratch.cache);if(status==wave_cache::Status::applied){const auto recipe=get(Space::y,0x5fba0);if(!recipe)return Status::missingWord;next.registers.r[3]=rc::address(*recipe);}next.phase=Phase::frame;break;}
 case Phase::decode:{Spectrum spectrum;status=decodeSpectrum(read,scratch.cache.manager,scratch.cache,spectrum);next.phase=Phase::metadata;break;}
 case Phase::metadata:{Metadata metadata;status=buildMetadata(read,scratch.cache.manager,scratch.cache,metadata);next.registers.r[3]=metadata.bandRecipe;next.phase=Phase::frameBudget;break;}
 case Phase::frame:{fft::FrameResult produced;status=fft::produceFrame(read,next.registers,actual.status,scratch.transform,scratch.transformed,produced);if(status==wave_cache::Status::applied){for(unsigned i=0;i<scratch.transformed.writes.size();++i){const auto* w=scratch.transformed.writes.at(i);if(!scratch.cache.writes.stage(w->address,w->value))return Status::capacity;}next.registers=scratch.transformed.registers;scratch.cache.manager.originalR3=next.registers.r[3];frame=produced;next.phase=produced.nextEntry==0x5fca1?Phase::frameBudget:Phase::restoreFinish;}break;}
 case Phase::restorePause:status=restoreWorkspace(read,scratch.cache.manager,scratch.cache);next.phase=Phase::done;next.completion=Completion::budget;break;
 case Phase::restoreFinish:status=restoreWorkspace(read,scratch.cache.manager,scratch.cache);next.phase=Phase::releaseSpectrum;break;
 case Phase::releaseSpectrum:{const auto first=get(Space::y,0x5fdaf),count=get(Space::y,0x5fdb0);if(!first||!count)return Status::missingWord;status=releaseRange(read,scratch.cache,rc::address(*first),*count);next.phase=Phase::clearActive;break;}
 case Phase::clearActive:if(!put(Space::y,0x5fba8,0))return Status::capacity;next.phase=Phase::selectPending;break;
 case Phase::done:return Status::invalidInput;
 }
 if(status!=wave_cache::Status::applied)return convert(status);
 output.cursor=next;output.plan=scratch.cache;output.frame=frame;output.budget=budget;return Status::applied;
}
// The actual issued fixed-source DMA copy is already part of its publisher's
// journal. This record preserves that copied value across later Y4D changes.
struct Transfer {rc::DmaToken token;unsigned first=0,count=0;Word value=0;};
inline std::optional<Transfer> issued(const rc::State& before,const rc::State& after)noexcept {
 if(after.dma.issue==before.dma.issue||!after.dma.token()||after.dma.counter<0||after.dma.source!=0x4d||after.dma.control!=0xd802c1)return {};
 return Transfer{*after.dma.token(),after.dma.pendingBlock+2,unsigned(after.dma.counter)+1,after.sourceY4D};
}
struct IrqContext {unsigned r6=0,m6=0;I a=0;};
struct DmaEvent {rc::DmaToken token;unsigned vector=0,source=0,destination=0;Word counter=0;unsigned control=0;IrqContext context;};
namespace detail_service {
struct Block {unsigned identity=0,next=0;Word length=0;};
struct Owner {rc::State resourceManager;std::array<Block,512> resources{};unsigned resourceHead53B09=0,resourceTail53B0A=0,resourceBusy53B0B=0,resourceCursor53B0C=0;};
template<class Read> Status gather(const Read& read,const rc::State& manager,Owner& owner)noexcept {
 if(!manager.valid())return Status::invalidResource;owner={};owner.resourceManager=manager;
 const std::array<unsigned*,4> fields{{&owner.resourceHead53B09,&owner.resourceTail53B0A,&owner.resourceBusy53B0B,&owner.resourceCursor53B0C}};
 for(unsigned i=0;i<4;++i){const auto value=read(Space::x,0x53b09+i);if(!value||!word(*value))return Status::missingWord;*fields[i]=rc::address(*value);}
 auto at=owner.resourceHead53B09;unsigned count=0;
 while(at){if(count==owner.resources.size()||!manager.heap.contains(at,2))return Status::invalidResource;for(unsigned i=0;i<count;++i)if(owner.resources[i].identity==at)return Status::invalidResource;
  const auto length=read(Space::x,at),next=read(Space::x,at+1);if(!length||!next||!word(*length)||!word(*next))return Status::missingWord;
  if(manager.heap.at(at)!=*length||manager.heap.at(at+1)!=*next)return Status::invalidResource;
  owner.resources[count++]={at,rc::address(*next),*length};at=rc::address(*next);
 }
 return Status::applied;
}
template<class Read> Status collect(const Read& read,const rc::detail::Plan<Owner>& action,Plan& next,bool irq,bool cursorStore)noexcept {
 next.writes.clear();next.manager=action.manager;
 for(unsigned i=0;i<action.capacity;++i)if(action.headers[i]){const auto& b=action.blocks[i];if(!wave_cache::detail::store(next.writes,read,Space::x,b.identity,b.length)||!wave_cache::detail::store(next.writes,read,Space::x,b.identity+1,rc::pointer(b.next)))return Status::capacity;}
 if(irq){if(!wave_cache::detail::store(next.writes,read,Space::x,0x53b0b,rc::pointer(action.queue.busy)))return Status::capacity;if(cursorStore&&!wave_cache::detail::store(next.writes,read,Space::x,0x53b0c,rc::pointer(action.queue.cursor)))return Status::capacity;}
 else {if(!action.queue.head&&!wave_cache::detail::store(next.writes,read,Space::x,0x53b0a,0))return Status::capacity;if(!wave_cache::detail::store(next.writes,read,Space::x,0x53b09,rc::pointer(action.queue.head)))return Status::capacity;}
 for(unsigned i=0;i<action.fillCount;++i)if(!wave_cache::detail::store(next.writes,read,Space::x,action.fillFirst+i,action.fillValue))return Status::capacity;
 return Status::applied;
}
}
// Genuine DMA0 event adapter. No event is produced by step(). The caller must
// supply vector18 and completed hardware registers for the issued transfer;
// every earlier payload store must already be visible in canonical backing.
template<class Read> Status completeDma(const Read& read,const rc::State& manager,const Transfer& transfer,const DmaEvent& event,Plan& output)noexcept {
 if(!manager.valid())return Status::invalidResource;
 if(!event.token.block||event.token.block!=manager.dma.pendingBlock||event.token.issue!=manager.dma.issue||transfer.token.block!=event.token.block||transfer.token.issue!=event.token.issue)return Status::staleEvent;
 if(event.vector!=0x18||event.source!=manager.dma.source||event.destination!=manager.dma.destination||event.counter!=manager.dma.counter||event.control!=(manager.dma.control&0x7fffffu)||event.context.r6>0xffffff||event.context.m6>0xffffff||event.context.a!=fft::detail::wrap(event.context.a))return Status::invalidInput;
 if(transfer.first!=event.token.block+2||transfer.count!=unsigned(manager.dma.counter)+1||!word(transfer.value)||!manager.heap.contains(transfer.first,transfer.count))return Status::invalidInput;
 for(unsigned i=0;i<transfer.count;++i){const auto value=read(Space::x,transfer.first+i);if(!value||*value!=transfer.value)return Status::invalidResource;}
 const auto linear=read(Space::y,0x4c);if(!linear||*linear!=-1)return Status::invalidInput;
 detail_service::Owner owner;const auto gathered=detail_service::gather(read,manager,owner);if(gathered!=Status::applied)return gathered;if(owner.resourceBusy53B0B!=event.token.block)return Status::invalidResource;
 rc::detail::Plan<detail_service::Owner> action(owner);action.manager.dma.pendingBlock=0;action.manager.dma.control&=0x7fffff;
 if(action.advanceDma(action.queue.cursor)!=rc::Status::applied)return Status::invalidResource;
 Plan next;const auto collected=detail_service::collect(read,action,next,true,action.manager.dma.pendingBlock!=0);if(collected!=Status::applied)return collected;
 const std::array<Word,5> saved{{rc::pointer(event.context.r6),rc::pointer(event.context.m6),Word(dsp_lab::sign_extend((std::uint64_t(event.context.a)>>48)&255u,8)),rc::pointer(unsigned(std::uint64_t(event.context.a)>>24)),rc::pointer(unsigned(event.context.a))}};
 for(unsigned i=0;i<saved.size();++i)if(!wave_cache::detail::store(next.writes,read,Space::x,0x5392c+i,saved[i]))return Status::capacity;
 output=next;return Status::applied;
}
// Actual P53C24 CPU reclamation, distinct from completion of the transfer.
template<class Read> Status serviceCompleted(const Read& read,const rc::State& manager,Plan& output)noexcept {
 detail_service::Owner owner;const auto gathered=detail_service::gather(read,manager,owner);if(gathered!=Status::applied)return gathered;
 rc::detail::Plan<detail_service::Owner> action(owner);if(action.service()!=rc::Status::applied)return Status::invalidResource;Plan next;const auto collected=detail_service::collect(read,action,next,false,false);if(collected!=Status::applied)return collected;output=next;return Status::applied;
}
} // namespace virion::ti2::wave_cache::service

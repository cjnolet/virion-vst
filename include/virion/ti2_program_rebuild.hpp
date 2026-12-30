#pragma once
#include "ti2_program_frame.hpp"
#include "ti2_linked_allocation.hpp"
#include "ti2_part_snapshot.hpp"
namespace virion::ti2::program_rebuild {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;
enum class Status {applied,unchanged,needsPartSnapshot,missingWord,invalidAddress,capacity,missingAllocation,staleContinuation,snapshotFailure};
struct Continuation {unsigned oldR1=0,created=0;Word identity=0;bool pending=false;Word y1=0,y0=0;};
inline Status convert(program_context::Status s)noexcept{return s==program_context::Status::applied?Status::applied:s==program_context::Status::capacity?Status::capacity:s==program_context::Status::invalidAddress?Status::invalidAddress:Status::missingWord;}
// P542FF/P54342 after actual snapshot561EC (if required) has completed in the
// same pending journal. No phase reports complete while that call is omitted.
template<class Read> Status finish(const Continuation& continuation,const Read& read,Journal& writes,unsigned& actualR1)noexcept{
 if(!continuation.pending)return Status::staleContinuation;auto pending=writes;program_context::Access<Read> a{read,pending};
 const auto current=a.get(0x54132),identity=a.get(0x1f3a),head=a.get(0x54131);if(!current||!identity||!head)return convert(a.status);
 if(program_context::bits(*current)!=continuation.created||*identity!=continuation.identity)return Status::staleContinuation;
 if(!a.put(0x54131,*current)||!a.put(0x1f39,*head))return convert(a.status);if(*head&&!a.put(program_context::bits(*head),*current))return convert(a.status);
 unsigned returned=actualR1;const auto status=program_frame::flush(read,pending,returned);if(status!=program_frame::Status::applied)return convert(status);
 writes=pending;actualR1=returned;return Status::applied;
}
// Exact541F6→54270→5427A→5423A. A part identity>=100000 exposes the real
// required561EC continuation, preserving its actual oldR1 and staged manager
// stores. It never substitutes a successful skipped snapshot callback.
template<class Read,class Writable> Status request(unsigned r1,const Read& read,const Writable& writable,Journal& writes,unsigned& actualR1,Continuation& continuation)noexcept{
 if(r1>0xbffff-0x34)return Status::invalidAddress;auto pending=writes;program_context::Access<Read> a{read,pending};
 const auto rebuilding=a.get(0x54148),identity=a.get(r1+2);if(!rebuilding||!identity)return convert(a.status);if(!a.put(0x54137,Word(r1)))return convert(a.status);
 if(*rebuilding==*identity){writes=pending;actualR1=r1;continuation={};return Status::unchanged;}
 const auto state=a.get(r1+3);if(!state)return convert(a.status);if(*state>=0x50000&&!a.put(r1+3,*state==0x50000?0x40000:0x10000))return convert(a.status);
 unsigned loaded=r1;auto frame=program_frame::load(r1,read,pending,loaded);if(frame!=program_frame::Status::applied)return convert(frame);
 frame=program_frame::flush(read,pending,loaded);if(frame!=program_frame::Status::applied)return convert(frame);
 const auto previous=a.get(0x54132);if(!previous)return convert(a.status);const unsigned old=*previous?program_context::bits(*previous):0x1f38;
 for(unsigned i=0;i<0x3f;++i)if(!a.put(0x1f38+i,0))return convert(a.status);
 const auto readX=[&](unsigned at){return read(Space::x,at);};
 const auto created=canonical_startup::allocateLinked(0x3f,0x1f4e,readX,writable,pending);if(!created)return Status::missingAllocation;
 if(!a.put(0x54132,*created)||!a.put(0x54133,*created))return convert(a.status);
 constexpr std::array<std::array<unsigned,2>,12> fields{{{{0x1f3a,2}},{{0x1f59,0x21}},{{0x1f55,0x1d}},{{0x1f57,0x1f}},{{0x1f42,0xa}},{{0x1f5b,0x23}},{{0x1f5c,0x24}},{{0x1f5e,0x26}},{{0x1f60,0x28}},{{0x1f63,0x2b}},{{0x1f66,0x2e}},{{0x1f69,0x31}}}};
 for(auto field:fields){const auto value=a.get(old+field[1]);if(!value||!a.put(field[0],*value))return convert(a.status);}
 const auto templateEnd=a.get(old+0x34),common=a.get(0x1f60);if(!templateEnd||!common||!a.put(0x1f6c,*templateEnd)||!a.put(0x1f61,*common))return convert(a.status);
 const auto queued=a.get(0x5412f),release=a.get(0x546a5),count=a.get(0x1f5e),source=a.get(0x1f5c),newIdentity=a.get(0x1f3a);if(!queued||!release||!count||!source||!newIdentity)return convert(a.status);
 if(!a.put(0x1f3b,0x80000)||!a.put(0x550a3,0x80000)||!a.put(0x5412f,resource_completion::transfer(std::int64_t(*queued)+1))||!a.put(0x1f50,*release)||!a.put(0x1f51,*release))return convert(a.status);
 const auto parameters=canonical_startup::allocateLinked(*count,0x1f4e,readX,writable,pending);if(!parameters)return Status::missingAllocation;
 if(!a.put(0x1f5d,*parameters)||!a.put(0x1f5f,resource_completion::transfer(std::int64_t(*parameters)-*source)))return convert(a.status);
 Continuation next{old,program_context::bits(*created),*newIdentity,true,*parameters,*count};
 if(*newIdentity>=0x100000){writes=pending;actualR1=old;continuation=next;return Status::needsPartSnapshot;}
 unsigned returned=old;const auto completed=finish(next,read,pending,returned);if(completed!=Status::applied)return completed;
 writes=pending;actualR1=returned;continuation={};return Status::applied;
}
// Complete synchronous P541F6. caller contains the actual underlying hardware
// stack at entry541F6; this composition adds the real snapshot return54255.
// Y1/Y0 consumed by561EC come from the preceding genuine parameter allocation.
template<class Read,class Writable> Status process(unsigned r1,const part_snapshot::Context& caller,const canonical_control::Receiver& receiver,const Read& read,const Writable& writable,Journal& writes,unsigned& actualR1)noexcept {
 auto pending=writes;unsigned returned=actualR1;Continuation continuation;
 auto status=request(r1,read,writable,pending,returned,continuation);
 if(status==Status::needsPartSnapshot){
  if(!caller.valid()||caller.count>=caller.returnPCs.size())return Status::invalidAddress;
  auto context=caller;for(unsigned i=context.count;i>0;--i)context.returnPCs[i]=context.returnPCs[i-1];context.returnPCs[0]=0x54255;++context.count;context.y1=continuation.y1;context.y0=continuation.y0;
  const auto snapshot=part_snapshot::process(continuation.oldR1,context,receiver,read,writable,pending,returned);
  if(snapshot!=part_snapshot::Status::applied)return snapshot==part_snapshot::Status::missingWord?Status::missingWord:snapshot==part_snapshot::Status::capacity?Status::capacity:snapshot==part_snapshot::Status::allocation?Status::missingAllocation:Status::snapshotFailure;
  status=finish(continuation,read,pending,returned);
 }
 if(status==Status::applied||status==Status::unchanged){writes=pending;actualR1=returned;}return status;
}
} // namespace virion::ti2::program_rebuild

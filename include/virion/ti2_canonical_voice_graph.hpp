#pragma once
#include "ti2_canonical_voice_chain.hpp"
#include "ti2_canonical_voice_replay.hpp"

namespace virion::ti2::canonical_voice_graph {
using Word=program_context::Word;using I=canonical_filter::I;using Space=program_context::Space;
using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Entry:unsigned {source=0x563dd,additionalSource=0x56421,preparedSource=0x56430,firstPass=0x5643a,afterFirst=0x5645c,afterLater=0x5645d,additionalPass=0x56465,returnGraph=0x56482};
enum class Status {applied,unprepared,missingWord,invalidAddress,capacity,invalidContext,sourceRejected,controlRejected,replayRejected,filterRejected,clockRejected,unsupportedEntry};
struct Result {unsigned nextEntry=0;unsigned callbacks=0;bool returned=false;};
namespace detail {
template<class Read>struct Access:canonical_source_init::detail::IO<Read>{
 using Base=canonical_source_init::detail::IO<Read>;using Base::get;using Base::put;using Base::status;
 Access(const Read& read,Journal& writes)noexcept:Base{read,writes}{}
 bool okay()const noexcept{return status==canonical_source_init::Status::applied;}
 Status issue(Status other=Status::invalidContext)const noexcept {
  using S=canonical_source_init::Status;return status==S::missingWord?Status::missingWord:status==S::invalidAddress?Status::invalidAddress:status==S::capacity?Status::capacity:other;
 }
 unsigned pointer(Space space,unsigned at)noexcept{return program_context::bits(get(space,at));}
 bool temporary(unsigned& physical,bool load)noexcept {
  if(load){if(!put(Space::x,0x55fdf,Word(physical)))return false;
   for(unsigned i=0;i<50;++i){const auto x=get(Space::x,physical+2*i),y=get(Space::x,physical+2*i+1);if(!put(Space::x,0xb59+i,x)||!put(Space::y,0xb59+i,y))return false;}physical=0xb59;
  }else{
   const auto destination=pointer(Space::x,0x55fdf);
   for(unsigned i=0;i<50;++i){const auto x=get(Space::x,physical+i),y=get(Space::y,physical+i);if(!put(Space::x,destination+2*i,x)||!put(Space::x,destination+2*i+1,y))return false;}
  }return okay();
 }
 bool continuation(Registers& q)noexcept {
  const auto next=get(Space::x,q.r[3]);++q.r[3];q.r[5]=program_context::bits(next);
  return put(Space::y,0x55fdc,next)&&put(Space::y,0x55fdd,Word(q.r[3]));
 }
};
inline bool linear(const Registers& q)noexcept {for(unsigned i=0;i<6;++i)if(q.m[i]!=0xffffffu)return false;return true;}
} // namespace detail
// Native graph-call state only: canonical RAM and nextEntry are the qualified
// outputs. Register scratch is retained for native continuation, not advertised
// as the firmware's complete volatile/flag/stack return. Each stage is atomic;
// its caller publishes before executing the next real graph node/pass.
template<class Read,class Advance,class Primary>Status begin(Registers& context,const Read& read,Journal& writes,Result& result,const Advance& advance,const Primary& primary)noexcept {
 if(!detail::linear(context))return Status::invalidContext;
 auto pending=writes;auto q=context;detail::Access<Read> io{read,pending};
 if(!io.continuation(q))return io.issue();
 q.r[0]=io.pointer(Space::x,0x1f8b);const auto rebuilt=io.get(Space::y,0x545fd);
 if(!io.okay())return io.issue();if(rebuilt&&!io.temporary(q.r[0],true))return io.issue();
 q.r[5]=io.pointer(Space::x,q.r[0]+0x2b);
 if(!io.put(Space::x,2,Word(q.r[0]))||!io.put(Space::y,2,Word(q.r[5])))return io.issue();
 const auto release=io.get(Space::x,0x1f84);q.r[1]=io.pointer(Space::x,0);
 if(!io.okay())return io.issue();if(release)for(unsigned lane=0;lane<4;++lane)if(!io.put(Space::x,q.r[0]+1+3*lane,Word(q.r[1]-0x3c+6*lane)))return io.issue();
 const auto frames=io.get(Space::y,0x22),exponent=io.get(Space::y,0x20);
 if(!io.put(Space::y,0x55fd9,frames)||!io.put(Space::y,0x55fda,exponent))return io.issue();q.r[6]=0xc00;q.n[6]=2;
 const auto geometry=canonical_voice_noise::process(canonical_voice_noise::Entry::configure,q,read,pending,advance);
 if(geometry!=canonical_filter::Status::applied)return geometry==canonical_filter::Status::missingWord?Status::missingWord:geometry==canonical_filter::Status::capacity?Status::capacity:Status::invalidContext;
 q.r[1]=io.pointer(Space::x,0);q.r[4]=io.pointer(Space::y,0);if(!io.okay())return io.issue();
 if(!primary(q,read,pending))return io.issue(Status::sourceRejected);
 if(!io.put(Space::y,0x55fde,Word(dsp_lab::sign_extend(q.m[6],24))))return io.issue();q.m[6]=q.m[0];
 q.r[5]=io.pointer(Space::y,0x55fdc);q.r[3]=io.pointer(Space::y,0x55fdd);if(!io.okay())return io.issue();
 writes=pending;context=q;result={q.r[5],0,false};return Status::applied;
}
template<class Read,class Third>Status additionalSource(Registers& context,const Read& read,Journal& writes,Result& result,const Third& third)noexcept {
 if(!detail::linear(context))return Status::invalidContext;
 auto pending=writes;auto q=context;detail::Access<Read> io{read,pending};if(!io.continuation(q))return io.issue();
 q.r[6]=0xc00;q.m[6]=io.pointer(Space::y,0x55fde);q.n[6]=2;q.r[1]=io.pointer(Space::x,0);q.r[4]=io.pointer(Space::y,0);
 if(!io.okay())return io.issue();if(!third(q,read,pending))return io.issue(Status::sourceRejected);
 writes=pending;context=q;result={0x56430,0,false};return Status::applied;
}
template<class Read,class Advance>Status audio(Entry entry,Registers& context,const Read& read,Journal& writes,Result& result,const Advance& advance)noexcept {
 if(entry!=Entry::preparedSource&&entry!=Entry::firstPass&&entry!=Entry::additionalPass)return Status::unsupportedEntry;
 // Audio kernels expose a final RAM image, with no externally adopted write
 // callbacks. Coalesce only this stage; outer receiver/queue journals remain
 // ordered. Canonical physical keys preserve X/Y external alias forwarding.
 dsp_lab::runtime::LatestWriteJournal<Word,unsigned,8192> image;
 const auto forwarded=[&](Space space,unsigned at)noexcept->std::optional<Word>{
  if(auto value=writes.latest(wave_cache::key(space,at)))return value;
  return read(space,at);
 };
 auto q=context;canonical_voice_chain::Result output;
 const auto status=canonical_voice_chain::process(canonical_voice_chain::Entry(unsigned(entry)),q,forwarded,image,output,advance);
 if(status!=canonical_filter::Status::applied)return status==canonical_filter::Status::missingWord?Status::missingWord:status==canonical_filter::Status::capacity?Status::capacity:status==canonical_filter::Status::invalidAddress?Status::invalidAddress:Status::filterRejected;
 auto pending=writes;
 for(std::size_t i=0;i<image.size();++i){const auto* item=image.at(i);if(!pending.stage(item->address,item->value))return Status::capacity;}
 writes=pending;context=q;result={output.nextEntry,0,false};return Status::applied;
}
template<class Read,class Advance,class Controls>Status next(Entry entry,const canonical_control::Receiver& receiver,Registers& context,const Read& read,Journal& writes,Result& result,const Advance& advance,const Controls& controls)noexcept {
 if(entry!=Entry::afterFirst&&entry!=Entry::afterLater)return Status::unsupportedEntry;
 auto pending=writes;auto q=context;detail::Access<Read> io{read,pending};
 if(entry==Entry::afterFirst){const auto copied=canonical_voice_replay::snapshot(read,pending);if(copied!=canonical_voice_replay::Status::applied)return copied==canonical_voice_replay::Status::missingWord?Status::missingWord:copied==canonical_voice_replay::Status::capacity?Status::capacity:Status::replayRejected;}
 const auto remaining=io.get(entry==Entry::afterFirst?Space::y:Space::x,entry==Entry::afterFirst?0x48570:6)-(entry==Entry::afterLater?1:0);
 if(!io.okay())return io.issue();if(remaining<1||remaining>127)return Status::invalidContext;
 if(!io.put(Space::x,6,remaining))return io.issue();
 if(canonical_voice_replay::observe(q.r[7],read,pending)!=canonical_voice_replay::Status::applied)return io.issue(Status::clockRejected);
 const auto geometry=canonical_voice_noise::process(canonical_voice_noise::Entry::next,q,read,pending,advance);
 if(geometry!=canonical_filter::Status::applied)return geometry==canonical_filter::Status::missingWord?Status::missingWord:geometry==canonical_filter::Status::capacity?Status::capacity:Status::invalidContext;
 if(!controls(q,read,pending))return io.issue(Status::controlRejected);
 canonical_voice_replay::Result replay;const auto serviced=canonical_voice_replay::service(receiver,read,pending,replay);
 if(serviced!=canonical_voice_replay::Status::applied)return serviced==canonical_voice_replay::Status::missingWord?Status::missingWord:serviced==canonical_voice_replay::Status::capacity?Status::capacity:Status::replayRejected;
 writes=pending;context=q;result={0x56465,replay.callbacks,false};return Status::applied;
}
template<class Read>Status leave(Registers& context,const Read& read,Journal& writes,Result& result)noexcept {
 auto pending=writes;auto q=context;detail::Access<Read> io{read,pending};q.m[6]=q.m[0];
 q.r[5]=io.pointer(Space::y,0x55fdc);q.r[3]=io.pointer(Space::y,0x55fdd);
 const auto rebuilt=io.get(Space::y,0x545fd);if(!io.okay())return io.issue();
 if(rebuilt){auto physical=io.pointer(Space::x,2);if(!io.okay()||!io.temporary(physical,false))return io.issue();}
 writes=pending;context=q;result={q.r[5],0,true};return Status::applied;
}
} // namespace virion::ti2::canonical_voice_graph

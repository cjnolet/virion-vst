#pragma once
#include "ti2_canonical_source_voice_init.hpp"

namespace virion::ti2::canonical_source_cache {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;
enum class Status {applied,unprepared,missingWord,invalidAddress,capacity,receiverRejected};
struct Result {bool restored=false;};
// Actual C4E -> C7D -> RTS data boundary, before P5648D advances sources.
// No envelope/LFO advancement or P37B assigned-LFO tail occurs here. Volatile
// firmware registers and flags are outside this canonical-memory interface.
template<class Read>Status process(const canonical_control::Receiver& receiver,const matrix_words::Resources& resources,
        const Read& read,Journal& writes,Result& result)noexcept {
 if(!receiver.initialized()||!resources.valid())return Status::unprepared;
 auto pending=writes;canonical_source_init::detail::IO<Read> io{read,pending};
 const auto issue=[&](){using S=canonical_source_init::Status;return io.status==S::missingWord?Status::missingWord:io.status==S::capacity?Status::capacity:io.status==S::invalidAddress?Status::invalidAddress:Status::receiverRejected;};
 const auto part=program_context::bits(io.get(Space::x,0)),partY=program_context::bits(io.get(Space::y,0));
 if(io.status!=canonical_source_init::Status::applied)return issue();
 if(part<0x40||part>0xbffff-0x130||partY!=program_context::partY(part)||partY>0xbffff-0x130)return Status::invalidAddress;
 const auto enabled=io.get(Space::y,partY+0xb2),expandedWord=io.get(Space::y,2);
 if(io.status!=canonical_source_init::Status::applied)return issue();
 if(!enabled){result={false};return Status::applied;}
 const auto expanded=program_context::bits(expandedWord);
 if(expanded<0x20000||expanded>0xbffff-part_control::Expanded::wordCount)return Status::invalidAddress;
 for(unsigned i=0;i<7;++i){const auto value=io.get(Space::x,expanded+0x2b+i);if(!io.put(Space::y,7+i,value))return issue();}
 const auto current=[&](Space space,unsigned at){return io.read(space,at);};
 if(!receiver.serviceMatrix(part,expanded,matrix_words::Inputs{},resources,current,pending,matrix_words::ServiceScope::restoredDynamic,true))return issue();
 if(io.status!=canonical_source_init::Status::applied)return issue();
 writes=pending;result={true};return Status::applied;
}
} // namespace virion::ti2::canonical_source_cache

#pragma once

#include "ti2_canonical_wave_source.hpp"
#include "ti2_descriptor_compiler.hpp"

namespace virion::ti2::canonical_work_gates {
using canonical_wave::Word;
using canonical_wave::Space;
using canonical_wave::Journal;

enum class Status {applied,notGate,invalidInput,missingWord,capacity};
struct Result {unsigned successorRecord=0,r3=0,r5=0;bool jumped=false;std::optional<unsigned> n3{},n4{};};

inline bool supported(unsigned constructor)noexcept {
 return constructor==0x54dea||constructor==0x54dfe||constructor==0x54e61||constructor==0x54e9a;
}

namespace detail {
inline constexpr unsigned addressEnd=0xc0000;
inline Status convert(canonical_wave::Status status)noexcept {
 using S=canonical_wave::Status;
 if(status==S::missingWord)return Status::missingWord;
 if(status==S::capacity)return Status::capacity;
 return Status::invalidInput;
}

// P54E05/P54E6E keep the current word and test the full accumulator sum.
template<class Read>
std::optional<bool> stageHistory(canonical_wave::Access<Read>& access,unsigned at,
 Word previous,Word value,bool branchWhenActive)noexcept {
 if(!access.put(Space::x,at,value))return {};
 return (std::int64_t(previous)+value!=0)==branchWhenActive;
}
} // namespace detail

// One original threaded gate at an authenticated live X record. The work
// owner authenticates the input PC and the returned successor in its compiler
// directory. The unconditional gate returns its fixup in N3 and the
// conditional gates return theirs in N4.
// P54E05/E6E/EAC prefetch the fallthrough runtime even when they branch.
template<class Read>
Status process(const descriptor_compiler::EmittedNode& node,unsigned liveRecord,unsigned r3,
 const Read& read,Journal& writes,Result& result)noexcept {
 if(!supported(node.constructor))return Status::notGate;
 const auto recipe=descriptor_compiler::constructor(node.constructor);
 if(!recipe||node.count!=recipe->count||!node.hasRuntime||node.stop||
    node.record>=detail::addressEnd||node.arguments!=node.record+1||
    node.runtime<=0||unsigned(node.runtime)>=detail::addressEnd||
    liveRecord>=detail::addressEnd||r3!=liveRecord+1||node.count>=detail::addressEnd-r3)
  return Status::invalidInput;

 auto pending=writes;
 canonical_wave::Access<Read> access{read,pending};
 const auto current=access.read(Space::x,liveRecord);
 if(!current)return detail::convert(access.status);
 if(*current!=node.runtime)return Status::invalidInput;

 std::array<Word,4> arguments{};
 for(unsigned i=0;i+1<node.count;++i){
  const auto value=access.read(Space::x,r3+i);
  if(!value)return detail::convert(access.status);
  arguments[i]=*value;
 }
 const bool countdownGate=node.constructor==0x54e9a;
 std::optional<Word> frames;
 if(countdownGate){
  frames=access.read(Space::y,0x22);
  if(!frames)return detail::convert(access.status);
 }
 const unsigned fixup=r3+node.count-1;
 const auto relative=access.read(Space::x,fixup);
 if(!relative)return detail::convert(access.status);
 unsigned nextRecord=fixup+1;
 bool jump=true;
 std::optional<Word> runtime;
 if(node.constructor!=0x54dea){
  runtime=access.read(Space::x,nextRecord);
  if(!runtime)return detail::convert(access.status);
  const auto control=[&](unsigned i)noexcept {
   return access.read(Space::x,descriptor_compiler::b::bits(arguments[i]));
  };
  const auto first=control(0);
  if(!first)return detail::convert(access.status);
  if(countdownGate){
   const auto second=control(1),third=control(2),reload=access.read(Space::x,0x1fa7);
   if(!second||!third||!reload)return detail::convert(access.status);
   const auto total=std::int64_t(*first)+*second+*third;
   const auto countdown=total?std::int64_t(*reload):std::max<std::int64_t>(0,std::int64_t(arguments[3])-*frames);
   const auto stored=wave_cache::transfer(countdown*0x1000000);
   if(!access.put(Space::x,r3+3,stored))return detail::convert(access.status);
   jump=total+countdown==0;
  }else{
   const auto branch=detail::stageHistory(access,r3+1,arguments[1],*first,node.constructor==0x54e61);
   if(!branch)return detail::convert(access.status);
   jump=*branch;
  }
 }
 const unsigned offset=descriptor_compiler::b::bits(*relative);
 if(jump){
  if(offset>=detail::addressEnd-fixup)return Status::invalidInput;
  nextRecord=fixup+offset;
  if(nextRecord<=liveRecord)return Status::invalidInput;
  runtime=access.read(Space::x,nextRecord);
  if(!runtime)return detail::convert(access.status);
 }
 if(!runtime||*runtime<=0||unsigned(*runtime)>=detail::addressEnd)return Status::invalidInput;
 writes=pending;
 result={nextRecord,nextRecord+1,unsigned(*runtime),jump};
 if(node.constructor==0x54dea)result.n3=offset;
 else result.n4=offset;
 return Status::applied;
}
} // namespace virion::ti2::canonical_work_gates

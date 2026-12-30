#pragma once
#include "ti2_character_graph.hpp"

namespace virion::ti2::gain_buffer {
using Word=std::int32_t;
struct Geometry {unsigned frames=0,shift=0;Word prefix=0;};
struct Result {unsigned continuation=0,recordEnd=0;bool bypass=false;};

constexpr unsigned address(Word value) noexcept {return unsigned(value)&0xffffffu;}
constexpr unsigned offset(unsigned base,std::int64_t amount) noexcept {
 return unsigned(std::int64_t(base)+amount)&0xffffffu;
}
inline bool valid(Geometry g) noexcept {
 return g.frames>=2&&g.frames<=128&&!(g.frames&1u)&&g.shift<=8&&character::sampleWord(g.prefix);
}

// Literal P5AF5F/P5AFF2 buffer access order. Read/store callbacks address
// original X memory and must expose earlier stores, including record aliases.
// The caller owns transaction rollback; failure never selects another kernel.
// Dry consumes record[target,source,destination,history,continuation]. Wet-add
// consumes record[target,scaled,addend,destination,history,continuation].
template<class Read,class Store>
bool dry(unsigned record,Geometry g,const Read& read,const Store& store,Result& result) noexcept {
 if(record>0xfffffbu||!valid(g))return false;
 const auto targetPointer=read(record),source=read(record+1);
 if(!targetPointer||!source)return false;
 const auto target=read(address(*targetPointer)),destination=read(record+2),previous=read(record+3);
 if(!target||!destination||!previous)return false;
 character::GainHistory history{*previous};character::GainVector gain;
 const bool bypass=*target>=0x7ffff0&&*previous>=0x7ffff0&&address(*source)==address(*destination);
 if(!gain.begin(*target,history,g.frames,g.shift,false)||!store(record+3,history.previousTarget))return false;
 const auto continuation=read(record+4);if(!continuation)return false;
 result={address(*continuation),record+5,bypass};
 if(bypass)return true;
 unsigned src=offset(address(*source),g.prefix),dst=offset(address(*destination),g.prefix);
 auto input=read(src);if(!input)return false;src=offset(src,1);
 auto pending=gain.step(*input);if(!pending)return false;
 for(unsigned i=1;i<g.frames;++i){
  input=read(src);if(!input)return false;src=offset(src,1);
  if(!store(dst,*pending))return false;dst=offset(dst,1);
  pending=gain.step(*input);if(!pending)return false;
 }
 return store(dst,*pending);
}

template<class Read,class Store>
bool wetAdd(unsigned record,Geometry g,const Read& read,const Store& store,Result& result) noexcept {
 if(record>0xfffffau||!valid(g))return false;
 const auto targetPointer=read(record),source=read(record+1),addend=read(record+2);
 if(!targetPointer||!source||!addend)return false;
 const auto target=read(address(*targetPointer)),destination=read(record+3),previous=read(record+4);
 if(!target||!destination||!previous)return false;
 character::GainHistory history{*previous};character::GainVector gain;
 if(!gain.begin(*target,history,g.frames,g.shift,false)||!store(record+4,history.previousTarget))return false;
 const auto continuation=read(record+5);if(!continuation)return false;
 unsigned src=offset(address(*source),g.prefix),add=offset(address(*addend),g.prefix);
 const auto initial=*previous==-8388608?*target:*previous;
 constexpr std::int64_t unit=std::int64_t{1}<<24;
 const auto afterFirst=-std::int64_t(initial)*unit+(std::int64_t(initial)-*target)*(std::int64_t{1}<<(24-g.shift));
 auto dry=read(add);if(!dry)return false;add=offset(add,1);
 auto input=read(src);if(!input)return false;src=offset(src,1);
 // P5B010 compares the already-prefetched addend pointer to the unadvanced
 // destination. The comparison is deliberately before destination+prefix.
 const bool bypass=afterFirst==0&&address(*destination)==add;
 result={address(*continuation),record+6,bypass};if(bypass)return true;
 auto following=read(add);if(!following)return false;add=offset(add,1);
 auto pending=gain.stepAdd(*input,*dry);if(!pending)return false;
 unsigned dst=offset(address(*destination),g.prefix);
 for(unsigned i=1;i<g.frames;++i){
  input=read(src);if(!input)return false;src=offset(src,1);
  if(!store(dst,*pending))return false;dst=offset(dst,1);
  dry=following;following=read(add);if(!following)return false;add=offset(add,1);
  pending=gain.stepAdd(*input,*dry);if(!pending)return false;
 }
 return store(dst,*pending);
}
} // namespace virion::ti2::gain_buffer

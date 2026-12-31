#pragma once
#include "ti2_source_bindings.hpp"

namespace virion::ti2::program_code {
namespace b=source_bindings;
using Word=b::Word;using Journal=b::Journal;using I=std::int64_t;
inline constexpr unsigned freeTotal53B06=0x53b06,table57D05=0x57d05,end57D06=0x57d06,bootFlag57D08=0x57d08;
enum class Status {applied,invalidInput,missingMemory,capacity};
// The caller affirms its actual shared P/X split and linear M0/M5/M6.
// This producer does not infer or emulate other address-modifier modes.
struct Layout {
 unsigned externalBase=0;bool actual=false;bool combinedJournal=false;
 bool valid()const noexcept{return actual&&externalBase<=0x1000000u&&(!combinedJournal||externalBase==0x20000u);}
};
// Legacy publication holds on-chip P stores here. combinedJournal stages them
// at their actual write point with canonical P keys in the caller journal.
// Actual external P/X aliases are staged
// in the caller's canonical X journal, so later X stores retain their order.
struct Programs {Journal writes{};std::uint64_t stores=0;};
struct Registers {unsigned r0=0,r4=0,r5=0,r6=0;Word x0=0,y0=0,y1=0,a=0;I b=0;};
struct Interval {unsigned cursor=0;Word end=0,count=0,first=0;I a=0,b=0;bool allocated=false;};
inline Status status(b::Status value)noexcept{return value==b::Status::capacity?Status::capacity:value==b::Status::invalidInput?Status::invalidInput:Status::missingMemory;}
inline Word transfer(I value)noexcept{return resource_completion::transfer(value);}
// P53B41. Its caller supplies the actual free-table cursor/end. This entry
// deliberately has no doubled-total guard and retains empty free rows.
template<class Read,class Writable> Status allocate(const Read& read,const Writable& writable,Journal& writes,Interval& actual)noexcept {
 if(actual.cursor>0xffffffu||!b::word(actual.end)||actual.count<1||!b::word(actual.count))return Status::invalidInput;
 auto next=writes;auto r=actual;b::Access<Read,Writable> a(read,writable,next);r.first=0;r.allocated=false;
 for(unsigned visits=0;visits<8192;++visits){
  r.b=b::stored(r.cursor);
  if(r.b>=r.end){r.a=0;writes=next;actual=r;return Status::applied;}
  const unsigned base=r.cursor;const auto start=a.read(base),size=a.read((base+1)&0xffffffu);if(!start||!size)return Status::missingMemory;
  r.cursor=(base+2)&0xffffffu;r.a=*start;r.b=*size;
  if(r.b<r.count)continue;
  r.first=*start;r.a+=r.count;r.b-=r.count;
  if(!a.write(base,transfer(r.a))||!a.write((base+1)&0xffffffu,transfer(r.b)))return status(a.status);
  const auto total=a.read(freeTotal53B06);if(!total)return Status::missingMemory;r.b=I(*total)-r.count;
  if(!a.write(freeTotal53B06,transfer(r.b)))return status(a.status);
  r.allocated=true;writes=next;actual=r;return Status::applied;
 }
 return Status::invalidInput;
}
template<class Read,class Writable,class PWritable> Status relocate(unsigned descriptor,const Read& read,const Writable& writable,const PWritable& programWritable,Layout layout,Journal& writes,Programs& programs,Registers& actual,bool* allocationSucceeded=nullptr)noexcept {
 if(!layout.valid()||descriptor>0xfffffcu||(layout.combinedJournal&&programs.writes.size()))return Status::invalidInput;
 auto next=writes;auto p=programs;auto r=actual;b::Access<Read,Writable> a(read,writable,next);
 const auto length=a.read(descriptor+3);if(!length)return Status::missingMemory;
 const Word count=transfer(I(*length)+1);if(count<1)return Status::invalidInput;
 r.r5=descriptor;r.y0=count;
 const auto first=a.read(table57D05),end=a.read(end57D06);if(!first||!end)return Status::missingMemory;
 r.r0=b::bits(*first);r.x0=*end;Interval interval{r.r0,r.x0,count};const auto result=allocate(read,writable,next,interval);if(result!=Status::applied)return result;
 r.r0=descriptor;r.y1=interval.first;r.b=interval.b;
 const auto writeProgram=[&](unsigned at,Word value)->Status {
  if(at>0xffffffu||!b::word(value)||!programWritable(at))return Status::missingMemory;
  if(at>=layout.externalBase){if(!a.write(at,value))return status(a.status);}
  else if(layout.combinedJournal){if(!next.stage((2u<<24)|at,value))return Status::capacity;}
  else if(!p.writes.stage(at,value))return Status::capacity;
  ++p.stores;return Status::applied;
 };
 if(interval.a!=0){
  r.r6=b::bits(r.y1);const auto source=a.read(descriptor);if(!source)return Status::missingMemory;r.r5=b::bits(*source);r.x0=0x200;
  auto s=writeProgram(r.r6,r.x0);if(s!=Status::applied)return s;r.r6=(r.r6+1)&0xffffffu;
  if(!a.write(descriptor,b::stored(r.r6)))return status(a.status);
  for(unsigned i=0;i<unsigned(count);++i){const auto value=a.read(r.r5);if(!value)return Status::missingMemory;r.r5=(r.r5+1)&0xffffffu;r.x0=*value;s=writeProgram(r.r6,r.x0);if(s!=Status::applied)return s;r.r6=(r.r6+1)&0xffffffu;}
 }
 const auto constructor=a.read(descriptor+1),entry=a.read(descriptor);if(!constructor||!entry)return Status::missingMemory;
 r.r5=b::bits(*constructor);r.a=*entry;writes=next;programs=p;actual=r;if(allocationSucceeded)*allocationSucceeded=interval.allocated;return Status::applied;
}
// P57D5E/P57D72. The Y57D08 flag and X data catalog occupy the supplied actual
// external shared aperture. Its nonzero fast path keeps all retained code.
template<class Read,class Writable,class PWritable> Status bootstrap(const Read& read,const Writable& writable,const PWritable& programWritable,Layout layout,Journal& writes,Programs& programs,Registers& actual,unsigned* attempts=nullptr)noexcept {
 if(!layout.valid()||layout.externalBase>bootFlag57D08||(layout.combinedJournal&&programs.writes.size()))return Status::invalidInput;
 auto next=writes;auto p=programs;auto r=actual;b::Access<Read,Writable> a(read,writable,next);const auto flag=a.read(bootFlag57D08);if(!flag)return Status::missingMemory;r.a=*flag;r.x0=0x10000;
 if(*flag!=0){writes=next;programs=p;actual=r;if(attempts)*attempts=0;return Status::applied;}
 if(!a.write(bootFlag57D08,r.x0))return status(a.status);
 r.r0=0x57cfd;r.x0=0x124c;if(!a.write(r.r0++,r.x0))return status(a.status);r.x0=0x9b4;if(!a.write(r.r0++,r.x0)||!a.write(end57D06,b::stored(r.r0)))return status(a.status);
 r.r4=0x57d09;unsigned calls=0;
 for(unsigned i=0;i<256;++i){
  const auto descriptor=a.read(r.r4);if(!descriptor)return Status::missingMemory;r.r4=(r.r4+1)&0xffffffu;r.a=*descriptor;r.r0=b::bits(*descriptor);
  if(*descriptor==0x54c22){writes=next;programs=p;actual=r;if(attempts)*attempts=calls;return Status::applied;}
  const auto entry=a.read(r.r0);if(!entry)return Status::missingMemory;r.a=*entry;
  if(*entry>=0x4f000){++calls;const auto s=relocate(r.r0,read,writable,programWritable,layout,next,p,r);if(s!=Status::applied)return s;}
 }
 return Status::invalidInput;
}
// The caller publishes canonical X stores and these disjoint on-chip P stores
// only after its complete constructor/liveness transaction succeeds.
template<class WriteP> void publishPrograms(Programs& programs,const WriteP& write)noexcept{for(std::size_t i=0;i<programs.writes.size();++i){const auto* v=programs.writes.at(i);write(v->address,v->value);}programs.writes.clear();programs.stores=0;}
} // namespace virion::ti2::program_code

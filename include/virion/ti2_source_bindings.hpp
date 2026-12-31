#pragma once
#include "ti2_resource_completion.hpp"
#include <dsp_lab/runtime_memory.hpp>
#include <array>
#include <optional>

namespace virion::ti2::source_bindings {
using Word=std::int32_t;
using Journal=dsp_lab::runtime::FixedWriteJournal<Word,unsigned,8192>;
inline constexpr unsigned pointer57DA3=0x57da3,maximumArguments=64,maximumRecordWords=4096;
inline Word stored(unsigned value)noexcept{return Word(dsp_lab::sign_extend(value&0xffffffu,24));}
inline unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
inline bool word(Word value)noexcept{return value>=-8388608&&value<=8388607;}
struct Registers {unsigned r1=0,r2=0,r3=0,r4=0;};
enum class Status {applied,invalidInput,missingMemory,capacity};
// A compiler visit borrows actual physical X RAM. Reads forward every earlier
// staged store, including writes to its binding frame or the pointer cell.
template<class Read,class Writable,class WriteJournal=Journal> class Access final {
public:
 Access(const Read& read,const Writable& writable,WriteJournal& writes)noexcept:read_(read),writable_(writable),writes_(writes){}
 std::optional<Word> read(unsigned at)const noexcept{if(at>0xffffffu)return {};if(const auto v=writes_.latest(at))return v;const auto v=read_(at);return v&&word(*v)?v:std::nullopt;}
 bool write(unsigned at,Word value)noexcept{if(at>0xffffffu||!writable_(at)||!word(value)){status=Status::missingMemory;return false;}if(!writes_.stage(at,value)){status=Status::capacity;return false;}return true;}
 Status status=Status::missingMemory;
private:const Read& read_;const Writable& writable_;WriteJournal& writes_;
};
struct PushEndpoint {unsigned n4=0,n5=0;};
// P57DA5. Arguments and template ports are read in their actual interleaved
// order; a port with low19==0 consumes its argument but emits no binding pair.
template<class Read,class Writable> inline Status push(const Read& read,const Writable& writable,Journal& writes,Registers& registers,Word actualY16,PushEndpoint* endpoint=nullptr)noexcept {
 if(actualY16!=1||registers.r1>maximumArguments||registers.r2>0xffffffu-registers.r1||registers.r4>0xffffffu-registers.r1||registers.r3>0xffffffu)return Status::invalidInput;
 auto next=writes;auto r=registers;Access<Read,Writable> a(read,writable,next);const auto pointer=a.read(pointer57DA3);if(!pointer)return Status::missingMemory;
 unsigned cursor=bits(*pointer);const unsigned base=cursor;unsigned count=r.r1;
 if(cursor>0xffffffu-(4+2*r.r1))return Status::invalidInput;
 if(!a.write(cursor++,stored(r.r4+r.r1))||!a.write(cursor++,stored(r.r3)))return a.status;
 const unsigned countAddress=cursor++;
 for(unsigned i=0;i<r.r1;++i){const auto port=a.read(r.r2++),value=a.read(r.r4++);if(!port||!value)return Status::missingMemory;const unsigned key=bits(*port)&0x7ffffu;if(!key){--count;continue;}if(!a.write(cursor++,Word(key))||!a.write(cursor++,*value))return a.status;}
 if(!a.write(countAddress,Word(count))||!a.write(cursor++,stored(base))||!a.write(pointer57DA3,stored(cursor)))return a.status;
 r.r4=r.r2;registers=r;writes=next;if(endpoint)*endpoint={r.r1,base};return Status::applied;
}
// P57DC4/P57DED. Only negative stored words are candidates. Actual A0/A1
// symbol words preserve their referring tag and offset; all other bindings
// replace the complete word. Positive immediates (including literal1F03) stay.
template<class Read,class Writable> inline Status finish(const Read& read,const Writable& writable,Journal& writes,Registers& registers,Word* actualX1=nullptr)noexcept {
 if(actualX1&&!word(*actualX1))return Status::invalidInput;Word nextX1=actualX1?*actualX1:0;
 if(registers.r3>0xffffffu)return Status::invalidInput;
 auto next=writes;auto r=registers;Access<Read,Writable> a(read,writable,next);const auto pointer=a.read(pointer57DA3);if(!pointer||!bits(*pointer))return Status::missingMemory;
 const auto frame=a.read(bits(*pointer)-1);if(!frame)return Status::missingMemory;const unsigned base=bits(*frame);
 if(base>0xfffffcu)return Status::invalidInput;
 const auto first=a.read(base+1),countWord=a.read(base+2);if(!first||!countWord)return Status::missingMemory;
 const unsigned start=bits(*first),count=bits(*countWord);if(count>maximumArguments||start>r.r3||r.r3-start>maximumRecordWords||base+3>0xffffffu-2*count)return Status::invalidInput;
 if(count)for(unsigned at=start;at<r.r3;++at){const auto current=a.read(at);if(!current)return Status::missingMemory;if(*current>=0)continue;Word value=*current;unsigned search=bits(value)&0x7ffffu;
  for(unsigned i=0;i<count;++i){const auto key=a.read(base+3+2*i),binding=a.read(base+4+2*i);if(!key||!binding)return Status::missingMemory;nextX1=*key;
   if(search==bits(*key)){const auto raw=bits(*binding);value=stored(bits(value)-bits(*key)+(raw&0x7ffffu));search=raw&0xf80000u;if(search!=0xa00000u&&search!=0xa80000u)value=*binding;}
   if(!a.write(at,value))return a.status;
  }
 }
 const auto argumentEnd=a.read(base);if(!argumentEnd)return Status::missingMemory;
 if(!a.write(pointer57DA3,stored(base)))return a.status;
 r.r1=count;if(count)r.r2=base+3;r.r4=bits(*argumentEnd);writes=next;registers=r;if(actualX1)*actualX1=nextX1;return Status::applied;
}
} // namespace virion::ti2::source_bindings

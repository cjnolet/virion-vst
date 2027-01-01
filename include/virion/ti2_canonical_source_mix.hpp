#pragma once
#include "ti2_canonical_wave_source.hpp"
#include "ti2_character_graph.hpp"
#include "ti2_descriptor_compiler.hpp"

namespace virion::ti2::canonical_source_mix {
using canonical_wave::Access;
using canonical_wave::I;
using canonical_wave::Journal;
using canonical_wave::Space;
using canonical_wave::Status;
using canonical_wave::Word;
namespace w=wavetable_word;
namespace compiler=descriptor_compiler;
using Arguments=std::array<Word,40>;
inline unsigned pointer(const Arguments& arguments,unsigned index)noexcept {
 return unsigned(arguments[index])&0xffffffu;
}

// P5AF5F/P5AFF2 also occur inside source wrappers. Keep one gain history
// and prefetch contract for both the wrapper and work-graph mixer visits.
template<class Read>
Status gain(Access<Read>& memory,unsigned constructor,unsigned argumentBase,const Arguments& args,
            unsigned frames,unsigned offset,unsigned& output)noexcept {
 const auto target=memory.read(Space::x,pointer(args,0));
 const auto exponent=memory.read(Space::y,0x20);
 if(!target||!exponent)return memory.status;
 const bool add=constructor==0x5afe0;
 const unsigned inputBase=pointer(args,1)+offset,dryBase=pointer(args,2)+offset;
 const unsigned outputBase=pointer(args,add?3:2),historySlot=add?4:3;
 character::GainHistory history{args[historySlot]};
 character::GainVector gainVector;
 if(!gainVector.begin(*target,history,frames,unsigned(*exponent),pointer(args,1)==outputBase))
  return Status::invalidInput;
 auto input=memory.read(Space::x,inputBase);
 std::optional<Word> dry=add?memory.read(Space::x,dryBase):std::optional<Word>{0};
 if(!input||!dry)return memory.status;
 for(unsigned i=0;i<frames;++i){
  const bool more=i+1<frames;
  const auto nextInput=more?memory.read(Space::x,inputBase+i+1):input;
  const auto nextDry=more&&add?memory.read(Space::x,dryBase+i+1):dry;
  if(!nextInput||!nextDry)return memory.status;
  const auto value=add?gainVector.stepAdd(*input,*dry):gainVector.step(*input);
  if(!value)return Status::invalidInput;
  if(!memory.put(Space::x,outputBase+offset+i,*value))return memory.status;
  input=nextInput;dry=nextDry;
 }
 if(add&&(*target||args[historySlot])&&!memory.read(Space::x,dryBase+frames))return memory.status;
 if(!memory.put(Space::x,argumentBase+historySlot,history.previousTarget))return memory.status;
 output=outputBase;
 return Status::applied;
}

template<class Read>
Status multiply(Access<Read>& memory,const Arguments& args,unsigned frames,unsigned offset)noexcept {
 const auto iterations=memory.read(Space::y,0x24);
 if(!iterations)return memory.status;
 if(*iterations!=Word(frames-1)||args[3]<0||args[3]>7)return Status::invalidInput;
 const auto left=pointer(args,0)+offset,right=pointer(args,1)+offset,output=pointer(args,2)+offset;
 auto x=memory.read(Space::x,left),y=memory.read(Space::x,right);
 if(!x||!y)return memory.status;
 for(unsigned i=0;i<frames;++i){
  const auto multiplied=2*I(*x)*I(*y);
  const auto scaled=w::wrap(multiplied*(I{1}<<args[3]));
  const auto value=waveRound(scaled);
  if(i+1<frames){
   y=memory.read(Space::x,right+i+1);
   x=memory.read(Space::x,left+i+1);
   if(!x||!y)return memory.status;
  }
  if(!memory.put(Space::x,output+i,value))return memory.status;
 }
 return Status::applied;
}

template<class Read>
Status copyToY(Access<Read>& memory,const Arguments& args,unsigned frames,unsigned offset)noexcept {
 const auto pairs=memory.read(Space::y,0x25);
 if(!pairs)return memory.status;
 if(*pairs!=Word(frames/2))return Status::invalidInput;
 const auto input=pointer(args,0)+offset,output=pointer(args,1)+offset;
 auto first=memory.read(Space::x,input),second=memory.read(Space::x,input+1);
 if(!first||!second)return memory.status;
 for(unsigned i=0;i<frames;i+=2){
  const auto nextFirst=memory.read(Space::x,input+i+2);
  if(!nextFirst||!memory.put(Space::y,output+i,*first))return memory.status;
  const auto nextSecond=memory.read(Space::x,input+i+3);
  if(!nextSecond||!memory.put(Space::y,output+i+1,*second))return memory.status;
  first=nextFirst;second=nextSecond;
 }
 return Status::applied;
}

struct Result {unsigned successorRecord=0,r3=0,r5=0;};
inline bool supported(unsigned constructor)noexcept {
 return constructor==0x5af4f||constructor==0x5afe0||constructor==0x5b075||constructor==0x567ab;
}

template<class Read>
Status process(const compiler::EmittedNode& node,unsigned liveRecord,const Read& read,
               Journal& writes,Result& result)noexcept {
 const auto recipe=compiler::constructor(node.constructor);
 if(!supported(node.constructor)||!recipe||node.count!=recipe->count||
    !node.hasRuntime||node.stop||liveRecord>=0xc0000-1-node.count)return Status::invalidInput;
 auto pending=writes;
 Access<Read> memory{read,pending};
 const auto runtime=memory.read(Space::x,liveRecord);
 if(!runtime)return memory.status;
 if(*runtime!=node.runtime)return Status::invalidInput;
 Arguments args{};
 const unsigned argumentBase=liveRecord+1;
 for(unsigned i=0;i<node.count;++i){
  const auto word=memory.read(Space::x,argumentBase+i);
  if(!word)return memory.status;
  args[i]=*word;
 }
 const unsigned successor=argumentBase+node.count;
 const auto next=memory.read(Space::x,successor);
 const auto frames=memory.read(Space::y,0x22),offset=memory.read(Space::y,0x27);
 if(!next||!frames||!offset)return memory.status;
 if(*next<=0||*next>=0xc0000||*frames<2||*frames>512||(*frames&1)||*offset<0)
  return Status::invalidInput;
 unsigned output=0;
 Status status=Status::invalidInput;
 switch(node.constructor){
 case 0x5af4f:case 0x5afe0:
  status=gain(memory,node.constructor,argumentBase,args,unsigned(*frames),unsigned(*offset),output);
  break;
 case 0x5b075:status=multiply(memory,args,unsigned(*frames),unsigned(*offset));break;
 case 0x567ab:status=copyToY(memory,args,unsigned(*frames),unsigned(*offset));break;
 }
 if(status!=Status::applied)return status;
 writes=pending;
 result={successor,successor+1,unsigned(*next)};
 return Status::applied;
}
} // namespace virion::ti2::canonical_source_mix

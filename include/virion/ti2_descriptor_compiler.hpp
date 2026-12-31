#pragma once
#include "ti2_source_binding_resources.hpp"

namespace virion::ti2::descriptor_compiler {
namespace b=source_bindings;
using Word=b::Word;using Journal=b::Journal;
inline constexpr unsigned terminator=0x54c22,maximumWords=4096,maximumRows=1024;
enum class Status {applied,invalidInput,missingMemory,capacity,unknownHandler,missingDefinition,missingRelocation,unsupportedConstructor,missingAllocation};
inline Status status(b::Status s)noexcept{return s==b::Status::applied?Status::applied:s==b::Status::capacity?Status::capacity:s==b::Status::invalidInput?Status::invalidInput:Status::missingMemory;}
inline Word add(Word a,Word v)noexcept{return resource_completion::transfer(std::int64_t(a)+v);}
struct Registers {unsigned r4=0;Word y0=0;};
struct Addressing {
 std::array<unsigned,7> m{};bool actual=false;
 bool valid()const noexcept{if(!actual)return false;for(unsigned i=0;i<m.size();++i)if(m[i]>0xffffffu||(i!=1&&m[i]!=0xffffffu))return false;return true;}
};
// Optional qualified scratch inputs/outputs for the actual compiler call.
// X1 and all N words are caller-supplied original values. Terminal R0/R5/X0
// are produced only when terminal=true; A only when hasA=true. Other data,
// accumulators, R6 and condition flags are deliberately not inferred.
struct Endpoint {
 Word x1=0;std::array<unsigned,8> n{};std::optional<Word> y17;
 unsigned r0=0,r5=0;Word x0=0;std::int64_t a=0;bool terminal=false,hasA=false;
 bool valid()const noexcept{if(!b::word(x1)||(y17&&!b::word(*y17)))return false;for(auto value:n)if(value>0xffffffu)return false;return true;}
};
// P551CC cold/reset compiler-storage producer. The allocator callback executes
// actual53B23 high-interval allocation and stages its canonical manager stores
// in the same journal. Unchecked53B23 enters DEBUG on exhaustion; absent or
// zero allocation is an explicit failure, never fabricated successful storage.
template<class Read,class Writable,class AllocateHigh> inline Status bootstrap(const Read& read,const Writable& writable,Journal& writes,const AllocateHigh& allocateHigh,const Addressing& addressing)noexcept {
 if(!addressing.valid())return Status::invalidInput;
 auto pending=writes;b::Access<Read,Writable> a(read,writable,pending);
 if(!a.write(0x57da3,0xc00))return status(a.status);const auto flag=a.read(0x550a9);if(!flag)return Status::missingMemory;
 if(*flag){
  for(auto pair:std::array<std::array<unsigned,2>,4>{{{{0x1f8c,0x1f8d}},{{0x1f97,0x1f98}},{{0x54d04,0x54d05}},{{0x54dba,0x54dbb}}}}){const auto base=a.read(pair[0]);if(!base)return Status::missingMemory;if(!a.write(pair[1],*base))return status(a.status);if(pair[1]==0x1f98&&!a.write(0x1f9b,0))return status(a.status);if(pair[1]==0x54d05&&!a.write(0x54d08,0))return status(a.status);}
  writes=pending;return Status::applied;
 }
 if(!a.write(0x550a9,65536))return status(a.status);
 constexpr std::array<unsigned,5> counts{{128,4000,400,80,200}},bases{{0x57e30,0x1f8c,0x1f97,0x54d04,0x54dba}},ends{{0,0x1f8d,0x1f98,0x54d05,0x54dbb}},limits{{0,0x1f8e,0x1f99,0x54d06,0x54dbc}};
 for(unsigned i=0;i<counts.size();++i){const auto actual=allocateHigh(Word(counts[i]),read,writable,pending);if(!actual||!*actual)return Status::missingAllocation;if(!b::word(*actual))return Status::invalidInput;
  if(!a.write(bases[i],*actual))return status(a.status);if(ends[i]&&!a.write(ends[i],*actual))return status(a.status);if(limits[i]&&!a.write(limits[i],add(*actual,Word(counts[i]))))return status(a.status);if(i==2&&!a.write(0x1f9b,0))return status(a.status);if(i==3&&!a.write(0x54d08,0))return status(a.status);
 }
 writes=pending;return Status::applied;
}
// The original551AA prefix fixes on-chip temporary storage atE00 and requests
// actual53B71 linked resource storage for the current number of global cells.
// The callback owns the real1F4E chain/header and manager/DMA publication.
template<class Read,class Writable,class AllocateGlobals> inline Status preparePhysicalStorage(const Read& read,const Writable& writable,Journal& writes,const AllocateGlobals& allocateGlobals,const Addressing& addressing)noexcept {
 if(!addressing.valid())return Status::invalidInput;
 auto pending=writes;b::Access<Read,Writable> a(read,writable,pending);if(!a.write(0x1f9a,0xe00))return status(a.status);const auto count=a.read(0x54d08);if(!count)return Status::missingMemory;
 const auto actual=allocateGlobals(*count,0x1f4eu,read,writable,pending);if(!actual||!*actual)return Status::missingAllocation;if(!b::word(*actual))return Status::invalidInput;if(!a.write(0x54d07,*actual))return status(a.status);writes=pending;return Status::applied;
}
// Literal constructors used by source models0..7. A nonnegative item copies
// that argument at the instant its original load executes; negative items are
// original stored constants. This is an authenticated TI constructor catalog,
// not an instruction decoder or an invented generic descriptor layout.
struct Constructor {unsigned arguments=0,count=0;std::array<int,40> fields{};bool fixup=false;};
inline std::optional<Constructor> constructor(unsigned entry)noexcept {
 Constructor c;const auto sequence=[&](unsigned count){c.arguments=c.count=count;for(unsigned i=0;i<count;++i)c.fields[i]=int(i);};
 switch(entry){
 case 0x56c4b:sequence(0);break;
 case 0x5bcc3:case 0x5bd88:case 0x5be00:sequence(2);break;
 case 0x5c118:sequence(4);break;
 case 0x5c167:sequence(4);for(unsigned n=0;n<3;++n)c.fields[c.count++]=-1;break;
 case 0x5b27e:c.arguments=0;c.count=1;c.fields={{-5}};break;
 case 0x5b2a1:sequence(0);break;
 case 0x56e19:sequence(0);break;
 case 0x57329:sequence(0);break;
 case 0x58eec:c.arguments=2;c.count=4;c.fields={{-1,0,1,-4}};break;
 case 0x591c7:sequence(0);break;
 case 0x594fd:sequence(2);break;
 case 0x59545:c.arguments=2;c.count=4;c.fields={{0,1,-1,-1}};break;
 case 0x59578:c.arguments=2;c.count=4;c.fields={{0,1,-1,-1}};break;
 case 0x59666:sequence(3);break;
 case 0x5ab3f:sequence(4);break;
 case 0x5ab60:sequence(5);break;
 case 0x5abca:sequence(4);break;
 case 0x5ac2c:c.arguments=7;c.count=7;c.fields={{0,1,2,3,5,6,4}};break;
 case 0x5b1d6:c.arguments=1;c.count=4;c.fields={{0,-1,-1,-1}};break;
 case 0x5b287:sequence(0);break;
 case 0x5b2c0:sequence(1);break;
 case 0x5b302:sequence(0);break;
 case 0x5b3d8:c.arguments=2;c.count=4;c.fields={{0,1,-1,-1}};break;
 case 0x5b483:sequence(2);break;
 case 0x5b74f:c.arguments=2;c.count=4;c.fields={{0,1,-1,-1}};break;
 case 0x5b779:c.arguments=3;c.count=5;c.fields={{0,1,2,-2,-1}};break;
 case 0x5b7ce:sequence(4);break;
 case 0x5b7eb:sequence(4);break;
 case 0x5b808:sequence(4);break;
 case 0x5b826:sequence(4);break;
 case 0x5b9ce:sequence(3);break;
 case 0x5b9e8:sequence(3);break;
 case 0x5ba1f:sequence(3);break;
 case 0x5ba62:c.arguments=3;c.count=3;c.fields={{1,0,2}};break;
 case 0x5bb0d:sequence(2);break;
 case 0x5bb83:sequence(5);break;
 case 0x5bd02:sequence(2);break;
 case 0x5bd28:sequence(2);break;
 case 0x5c1c1:c.arguments=3;c.count=5;c.fields={{1,0,-1,2,-1}};break;
 case 0x5c301:sequence(2);break;
 case 0x5c37f:c.arguments=2;c.count=3;c.fields={{0,1,-1}};break;
 case 0x5c3b5:sequence(2);break;
 case 0x5c47f:c.arguments=3;c.count=3;c.fields={{1,0,2}};break;
 case 0x5c4a3:c.arguments=4;c.count=4;c.fields={{1,0,2,3}};break;
 case 0x5c4cc:c.arguments=5;c.count=8;c.fields={{0,-2,-2,-2,1,2,3,4}};break;
 case 0x5c53a:c.arguments=6;c.count=6;c.fields={{0,2,1,3,4,5}};break;
 case 0x5c57e:sequence(5);break;
 case 0x5c5bc:sequence(6);break;
 case 0x5c608:sequence(4);break;
 case 0x5c658:sequence(1);break;
 case 0x5cea2:sequence(1);break;
 case 0x5ceb7:sequence(1);break;
 case 0x5cfd1:c.arguments=3;c.count=4;c.fields={{0,1,2,-1}};break;
 case 0x5d000:sequence(3);break;
 case 0x5ee57:sequence(3);break;
 case 0x5eeb8:sequence(4);break;
 case 0x56343:case 0x5636c:case 0x56387:case 0x563a8:case 0x563bf:case 0x563d6:case 0x5641a:case 0x5cfb3:sequence(0);break;
 case 0x5cb77:case 0x5c33e:case 0x567ab:case 0x5cc02:case 0x5cbc9:case 0x57c81:sequence(2);break;
 case 0x5949a:case 0x5af2d:sequence(3);break;
 case 0x5b075:case 0x595ad:case 0x5ab9a:case 0x5ba02:case 0x5bbbc:sequence(4);break;
 case 0x5c3d0:c.arguments=2;c.count=3;c.fields={{-1,0,1}};break;
 case 0x5c263:c.arguments=3;c.count=4;c.fields={{0,1,-1,2}};break;
 case 0x59516:sequence(2);c.fields[c.count++]=-1;c.fields[c.count++]=-1;break;
 case 0x59690:sequence(2);for(unsigned n=0;n<4;++n)c.fields[c.count++]=-1;break;
 case 0x59712:case 0x5975c:sequence(2);for(unsigned n=0;n<6;++n)c.fields[c.count++]=-1;break;
 case 0x5aa99:c.arguments=c.count=6;c.fields={{1,2,3,0,4,5}};break;
 case 0x5af84:c.arguments=4;c.count=5;c.fields={{0,1,2,-2,3}};break;
 case 0x54dea:c.arguments=c.count=1;c.fields[0]=-1;c.fixup=true;break;
 case 0x54e7f:c.arguments=2;c.count=2;c.fields={{0,-1}};c.fixup=true;break;
 case 0x54dfe:case 0x54e1c:case 0x54e3e:case 0x54e61:c.arguments=2;c.count=3;c.fields={{0,-1,-1}};c.fixup=true;break;
 case 0x54e9a:c.arguments=4;c.count=5;c.fields={{0,1,2,-1,-1}};c.fixup=true;break;
 case 0x5678c:case 0x59115:case 0x59228:case 0x59254:case 0x5aef4:case 0x5b89f:sequence(2);break;
 case 0x59086:case 0x5b91e:case 0x5b936:case 0x5b967:case 0x5b980:sequence(3);break;
 case 0x58fe0:case 0x590c3:case 0x591dc:case 0x5b9b1:case 0x5bb58:sequence(4);break;
 case 0x5928e:sequence(5);break;
 case 0x59394:sequence(23);break;
 case 0x593f7:case 0x5ba3e:sequence(3);c.fields[0]=1;c.fields[1]=0;break;
 case 0x5b900:sequence(3);c.fields[1]=2;c.fields[2]=1;break;
 case 0x592c0:sequence(5);c.fields[3]=4;c.fields[4]=3;break;
 case 0x59019:case 0x5af4f:sequence(3);c.fields[c.count++]=-2;break;
 case 0x59417:sequence(2);c.fields[c.count++]=-2;break;
 case 0x57f61:sequence(4);c.fields[c.count++]=-1;break;
 case 0x59047:sequence(3);c.fields[c.count++]=-1;c.fields[c.count++]=-1;break;
 case 0x5afe0:sequence(4);c.fields[c.count++]=-2;break;
 case 0x5afb2:sequence(4);c.fields[3]=-2;c.fields[c.count++]=3;break;
 case 0x58f42:c.arguments=6;c.count=9;c.fields={{-3,4,1,0,2,3,5,-1,-2}};break;
 case 0x57ffb:c.arguments=5;c.count=11;c.fields={{-1,4,1,0,2,3,-1,-1,-1,-1,-1}};break;
 case 0x57f11:c.arguments=2;c.count=36;c.fields.fill(-1);c.fields[1]=0;c.fields[2]=1;break;
 default:return {};
 }return c;
}
template<class Read,class Writable> inline Status branch(const Read&,const Writable&,Journal&,b::Registers&,bool,const Addressing&,Endpoint* endpoint=nullptr)noexcept;
template<class Read,class Writable> inline Status construct(unsigned entry,const Read& read,const Writable& writable,Journal& writes,b::Registers& registers,const Addressing& addressing,Endpoint* endpoint=nullptr)noexcept {
 if(!addressing.valid()||(endpoint&&!endpoint->valid()))return Status::invalidInput;
 auto scratch=endpoint?*endpoint:Endpoint{};scratch.terminal=scratch.hasA=false;
 const auto recipe=constructor(entry);if(!recipe)return Status::unsupportedConstructor;if(registers.r3>0xffffffu-recipe->count||registers.r4>0xffffffu-recipe->arguments)return Status::invalidInput;
 auto pending=writes;auto r=registers;b::Access<Read,Writable> a(read,writable,pending);
 for(unsigned i=0;i<recipe->count-(recipe->fixup?1u:0u);++i){const int source=recipe->fields[i];Word value=0;if(source>=0){const auto v=a.read(r.r4+unsigned(source));if(!v)return Status::missingMemory;value=*v;}else if(source==-2)value=-8388608;else if(source==-3)value=65536;else if(source==-4)value=-6291456;else if(source==-5){if(!scratch.y17)return Status::missingMemory;value=*scratch.y17;}if(!a.write(r.r3++,value))return status(a.status);}
 r.r4+=recipe->arguments-(recipe->fixup?1u:0u);if(recipe->fixup){const auto result=branch(read,writable,pending,r,false,addressing,&scratch);if(result!=Status::applied)return result;}writes=pending;registers=r;if(endpoint)*endpoint=scratch;return Status::applied;
}
// Original54DD5 fixup registration and54DBE label resolution. Pending labels
// retain actual canonical patch addresses until the corresponding template
// label executes; no guessed instruction or buffer lengths are substituted.
template<class Read,class Writable> inline Status branch(const Read& read,const Writable& writable,Journal& writes,b::Registers& registers,bool declaration,const Addressing& addressing,Endpoint* endpoint)noexcept {
 if(!addressing.valid()||(endpoint&&!endpoint->valid()))return Status::invalidInput;auto scratch=endpoint?*endpoint:Endpoint{};scratch.n[0]=2;scratch.terminal=scratch.hasA=false;
 auto pending=writes;auto r=registers;b::Access<Read,Writable> a(read,writable,pending);
 const auto label=a.read(r.r4++);if(!label)return Status::missingMemory;
 if(declaration){
  const auto begin=a.read(0x54dba);if(!begin)return Status::missingMemory;unsigned row=b::bits(*begin);
  for(unsigned n=0;n<maximumRows;++n,row+=2){const auto end=a.read(0x54dbb),key=a.read(row);if(!end||!key)return Status::missingMemory;if(row>=b::bits(*end)){writes=pending;registers=r;if(endpoint)*endpoint=scratch;return Status::applied;}if(*key!=*label)continue;
   const auto patch=a.read(row+1);if(!patch)return Status::missingMemory;if(!a.write(row,0)||!a.write(b::bits(*patch),b::stored(r.r3-b::bits(*patch))))return status(a.status);
  }return Status::capacity;
 }
 const auto end=a.read(0x54dbb),limit=a.read(0x54dbc);if(!end||!limit)return Status::missingMemory;const auto row=b::bits(*end);if(row>=b::bits(*limit))return Status::capacity;
 if(!a.write(row,*label)||!a.write(row+1,b::stored(r.r3))||!a.write(0x54dbb,b::stored(row+2))||!a.write(r.r3++,0))return status(a.status);
 writes=pending;registers=r;if(endpoint)*endpoint=scratch;return Status::applied;
}
inline constexpr unsigned noSource=0xffffffffu;
// Preserve the established fixed Character manifest contract. These native
// owners identify their actual invocation through source metadata with noSource.
inline bool fixedCharacterWrapper(unsigned entry)noexcept {
 return entry==0x5de27||entry==0x5ddfb||entry==0x5de59||entry==0x5dea3||entry==0x5dee7;
}
struct EmittedNode {
 unsigned descriptor=0,constructor=0,record=0,arguments=0,count=0,source=noSource;
 Word runtime=0;bool hasRuntime=false,stop=false;
};
struct SourceInvocation {
 unsigned model=0,wrapper=0,argumentCursor=0,firstRecord=0,endRecord=0,firstNode=0,nodeCount=0,parent=noSource;
 bool completed=false;
};
// Effect/compiler wrappers share the original binding frame mechanism but
// are not oscillator-source invocations.
struct WrapperInvocation {
 unsigned table=0,selector=0,wrapper=0,argumentCursor=0,firstRecord=0,endRecord=0,firstNode=0,nodeCount=0,parentSource=noSource;
 bool completed=false;
};
struct Wrapper {unsigned arguments=0,body=0;};
inline std::optional<Wrapper> effectWrapper(unsigned entry)noexcept{
 switch(entry){
 case 0x5560f:return Wrapper{4,entry+6};
 case 0x55661:return Wrapper{4,entry+6};
 case 0x556b0:return Wrapper{4,entry+6};
 case 0x5570c:return Wrapper{4,entry+6};
 case 0x55777:return Wrapper{4,entry+6};
 case 0x557c1:return Wrapper{4,entry+6};
 case 0x56c64:return Wrapper{4,entry+6};
 case 0x56cb6:return Wrapper{4,entry+6};
 case 0x56d45:return Wrapper{4,entry+6};
 case 0x56d5f:return Wrapper{4,entry+6};
 case 0x56d79:return Wrapper{4,entry+6};
 case 0x56d93:return Wrapper{4,entry+6};
 case 0x56dad:return Wrapper{4,entry+6};
 case 0x56dc7:return Wrapper{4,entry+6};
 case 0x56dee:return Wrapper{4,entry+6};

 case 0x56b70:case 0x56b7a:case 0x56bcf:case 0x56c03:return Wrapper{2,entry+6};
 case 0x5f081:return Wrapper{6,entry+6};
 case 0x56e30:case 0x56e6e:case 0x56f5d:case 0x56fc9:case 0x57035:case 0x570be:case 0x57340:case 0x573a9:case 0x574a6:case 0x575bf:case 0x57728:case 0x57804:case 0x57861:case 0x578d0:case 0x5793d:case 0x5798f:case 0x579db:case 0x57a2d:case 0x57a85:case 0x57b32:case 0x57bdf:return Wrapper{4,entry+6};
 case 0x57cd9:case 0x5de27:case 0x5ddfb:case 0x5e6b0:case 0x5de59:case 0x5dea3:case 0x5dee7:case 0x5df34:case 0x5df86:return Wrapper{4,entry+6};
 case 0x5ee9f:case 0x5f107:return Wrapper{6,entry+6};
 case 0x5ac7a:return Wrapper{1,entry+6};
 case 0x5ae68:return Wrapper{3,entry+6};
 case 0x5ad7d:case 0x5ad97:case 0x5adb1:return Wrapper{5,entry+6};
 default:return {};
 }
}
inline std::optional<unsigned> effectTableMaximum(unsigned table)noexcept{
 switch(table){case 0x5ee7b:case 0x5ee7e:return 1;case 0x576df:return 11;case 0x56b39:case 0x56b54:return 25;case 0x56e10:return 6;case 0x57323:return 3;case 0x57c74:return 8;default:return {};}
}
struct Emission {
 std::array<EmittedNode,1024> nodes{};unsigned nodeCount=0;
 std::array<SourceInvocation,64> sources{};unsigned sourceCount=0;
 std::array<WrapperInvocation,64> wrappers{};unsigned wrapperCount=0;
};
// P54D51/54D56/54D61/54D73 are compile-time conditional regions.
// The original scan consumes marker+label pairs in order, forwarding all
// earlier writes; a skipped region emits no runtime node or source frame.
template<class Read,class Writable>inline Status conditional(unsigned entry,const Read& read,const Writable& writable,Journal& writes,b::Registers& registers,const Addressing& addressing,Endpoint* endpoint=nullptr)noexcept{
 if(!addressing.valid()||(endpoint&&!endpoint->valid()))return Status::invalidInput;auto scratch=endpoint?*endpoint:Endpoint{};scratch.terminal=scratch.hasA=false;auto r=registers;b::Access<Read,Writable>a(read,writable,writes);
 if(entry==0x54d73){if(r.r4==0xffffffu)return Status::invalidInput;++r.r4;registers=r;if(endpoint)*endpoint=scratch;return Status::applied;}
 bool skip=entry==0x54d51;std::optional<Word> label;
 if(entry==0x54d56||entry==0x54d61){const auto first=a.read(r.r4++),second=a.read(r.r4++);label=a.read(r.r4++);if(!first||!second||!label)return Status::missingMemory;r.r1=b::bits(*second);const auto x0=a.read(b::bits(*first)),x1=a.read(r.r1);if(!x0||!x1)return Status::missingMemory;scratch.x1=*x1;const bool zero=!*x0||!*x1;skip=entry==0x54d56?zero:!zero;}
 else if(entry==0x54d51)label=a.read(r.r4++);else return Status::unknownHandler;
 if(!label)return Status::missingMemory;
 if(skip){bool found=false;for(unsigned n=0;n<maximumWords;++n){const auto marker=a.read(r.r4++);if(!marker)return Status::missingMemory;if(b::bits(*marker)!=0x454d73)continue;const auto key=a.read(r.r4++);if(!key)return Status::missingMemory;if(*key==*label){found=true;break;}}if(!found)return Status::capacity;}
 registers=r;if(endpoint)*endpoint=scratch;return Status::applied;
}
// P54C07's actual dispatch loop. Relocation57D81/53B41 is a separate resource
// producer: a caller must execute it when required and stage its real writes.
// Missing relocation never becomes a fabricated successfully loaded address.
template<class Read,class Writable,class Relocate> inline Status emit(const b::Resources& resources,const Read& read,const Writable& writable,Journal& writes,b::Registers& registers,const Relocate& relocate,const Addressing& addressing,Emission* output=nullptr,Endpoint* endpoint=nullptr)noexcept {
 if(!addressing.valid()||(endpoint&&!endpoint->valid()))return Status::invalidInput;auto scratch=endpoint?*endpoint:Endpoint{};scratch.terminal=scratch.hasA=false;
 auto pending=writes;auto r=registers;Emission metadata;std::array<unsigned,64> sourceStack{};unsigned depth=0;struct Frame{bool source=false;unsigned index=0,legacyWrapper=noSource;};std::array<Frame,64> frames{};unsigned frameDepth=0;
 const auto currentSource=[&](){return depth?sourceStack[depth-1]:noSource;};
 const auto sourceBegin=[&](unsigned model,unsigned wrapper,unsigned argumentCursor){
  if(!output)return Status::applied;if(metadata.sourceCount==metadata.sources.size()||depth==sourceStack.size()||frameDepth==frames.size())return Status::capacity;
  const unsigned index=metadata.sourceCount++;metadata.sources[index]={model,wrapper,argumentCursor,r.r3,0,metadata.nodeCount,0,currentSource(),false};sourceStack[depth++]=index;frames[frameDepth++]={true,index};return Status::applied;
 };
 const auto wrapperBegin=[&](unsigned table,unsigned selector,unsigned wrapper,unsigned argumentCursor){
  if(!output)return Status::applied;if(metadata.wrapperCount==metadata.wrappers.size()||frameDepth==frames.size())return Status::capacity;
  const unsigned index=metadata.wrapperCount++;metadata.wrappers[index]={table,selector,wrapper,argumentCursor,r.r3,0,metadata.nodeCount,0,currentSource(),false};frames[frameDepth++]={false,index};return Status::applied;
 };
 const auto beginEffect=[&](unsigned wrapper,unsigned table,unsigned selector,unsigned caller){
  const auto spec=effectWrapper(wrapper);if(!spec)return Status::unsupportedConstructor;
  if(fixedCharacterWrapper(wrapper)){
   b::Access<Read,Writable> access(read,writable,pending);
   const std::array<unsigned,6> prefix{{0x61f400,4,0x62f400,wrapper+6,0x0af080,0x57da5}};
   for(unsigned i=0;i<prefix.size();++i){const auto value=access.read(wrapper+i);if(!value)return Status::missingMemory;if(b::bits(*value)!=prefix[i])return Status::invalidInput;}
  }
  r.r1=spec->arguments;r.r2=spec->body;b::PushEndpoint pushed;const auto result=b::push(read,writable,pending,r,1,&pushed);if(result!=b::Status::applied)return status(result);scratch.n[4]=pushed.n4;scratch.n[5]=pushed.n5;if(!fixedCharacterWrapper(wrapper)||!output)return wrapperBegin(table,selector,wrapper,caller);
  // Keep the established Character source invocation and expose the same
  // frame as an effect wrapper. One actual finish closes both manifests.
  if(metadata.wrapperCount==metadata.wrappers.size())return Status::capacity;
  const unsigned parent=currentSource();const auto began=sourceBegin(noSource,wrapper,caller);if(began!=Status::applied)return began;
  const unsigned index=metadata.wrapperCount++;metadata.wrappers[index]={table,selector,wrapper,caller,r.r3,0,metadata.nodeCount,0,parent,false};frames[frameDepth-1].legacyWrapper=index;return Status::applied;
 };
 const auto append=[&](const EmittedNode& node){if(!output)return Status::applied;if(metadata.nodeCount==metadata.nodes.size())return Status::capacity;metadata.nodes[metadata.nodeCount++]=node;return Status::applied;};
 for(unsigned step=0;step<maximumWords;++step){
  b::Access<Read,Writable> a(read,writable,pending);const auto token=a.read(r.r4++);if(!token)return Status::missingMemory;unsigned descriptor=b::bits(*token),entry=descriptor;const unsigned record=r.r3;Word runtime=0;const bool direct=(descriptor&0x400000u)!=0;descriptor&=~0x400000u;
  if(direct){
   if(descriptor==0x54d51||descriptor==0x54d56||descriptor==0x54d61||descriptor==0x54d73){const auto result=conditional(descriptor,read,writable,pending,r,addressing,&scratch);if(result!=Status::applied)return result;continue;}

   if(descriptor==0x57dc4){const auto s=b::finish(read,writable,pending,r,&scratch.x1);if(s!=b::Status::applied)return status(s);if(output&&frameDepth){const auto frame=frames[--frameDepth];if(frame.source){--depth;auto& source=metadata.sources[frame.index];source.endRecord=r.r3;source.nodeCount=metadata.nodeCount-source.firstNode;source.completed=true;if(frame.legacyWrapper!=noSource){auto& wrapper=metadata.wrappers[frame.legacyWrapper];wrapper.endRecord=r.r3;wrapper.nodeCount=metadata.nodeCount-wrapper.firstNode;wrapper.completed=true;}}else{auto& wrapper=metadata.wrappers[frame.index];wrapper.endRecord=r.r3;wrapper.nodeCount=metadata.nodeCount-wrapper.firstNode;wrapper.completed=true;}}continue;}
   if(descriptor==0x57dfb){
    const auto table=a.read(r.r4+2);if(!table)return Status::missingMemory;const unsigned caller=r.r4+3;
    if(const auto maximum=effectTableMaximum(b::bits(*table))){
     const auto selectorAddress=a.read(r.r4),enabledAddress=a.read(r.r4+1);if(!selectorAddress||!enabledAddress)return Status::missingMemory;
     const auto value=a.read(b::bits(*selectorAddress)),enabled=a.read(b::bits(*enabledAddress)),limit=a.read(b::bits(*table));if(!value||!enabled||!limit)return Status::missingMemory;
     if(*limit<0||unsigned(*limit)>*maximum||(*enabled&&*value<0))return Status::invalidInput;
     const unsigned coordinate=*value>=0x10000?unsigned(*value)>>16:unsigned(*value),selected=*enabled?std::min(coordinate,unsigned(*limit)):0u;
     const auto wrapper=a.read(b::bits(*table)+1+selected);if(!wrapper)return Status::missingMemory;r.r4+=3;scratch.n[2]=selected;const auto result=beginEffect(b::bits(*wrapper)&~0x400000u,b::bits(*table),selected,caller);if(result!=Status::applied)return result;continue;
    }
    b::Selection selection;b::PushEndpoint pushed;const auto result=b::dispatchSource(resources,read,writable,pending,r,1,selection,&pushed);if(result!=b::Status::applied)return status(result);scratch.n[2]=selection.model;scratch.n[4]=pushed.n4;scratch.n[5]=pushed.n5;const auto began=sourceBegin(selection.model,selection.wrapper,caller);if(began!=Status::applied)return began;continue;
   }
   if(descriptor==0x5cb68||descriptor==0x5cb6d||descriptor==0x5cb72){if(!a.write(descriptor==0x5cb68?0x1f6d:descriptor==0x5cb6d?0x1f6f:0x1f70,65536))return status(a.status);continue;}
   if(descriptor==0x54dbe){const auto s=branch(read,writable,pending,r,true,addressing,&scratch);if(s!=Status::applied)return s;continue;}
   bool source=false;for(unsigned i=0;i<8;++i)if(const auto* p=resources.source(i))if(p->wrapper==descriptor){const unsigned caller=r.r4;b::PushEndpoint pushed;const auto s=b::beginSource(resources,i,read,writable,pending,r,1,&pushed);if(s!=b::Status::applied)return status(s);scratch.n[4]=pushed.n4;scratch.n[5]=pushed.n5;const auto began=sourceBegin(i,descriptor,caller);if(began!=Status::applied)return began;source=true;break;}if(source)continue;
   if(effectWrapper(descriptor)){const auto result=beginEffect(descriptor,0,0,r.r4);if(result!=Status::applied)return result;continue;}
   entry=descriptor;
  }else{
   const auto ctor=a.read(descriptor+1),runtimeCell=a.read(descriptor);if(!ctor||!runtimeCell)return Status::missingMemory;entry=b::bits(*ctor);Word actual=*runtimeCell;
   if(actual>=0x4f000){const auto s=relocate(descriptor,read,writable,pending);if(s!=Status::applied)return s;const auto loaded=a.read(descriptor),updated=a.read(descriptor+1);if(!loaded||!updated)return Status::missingMemory;actual=*loaded;entry=b::bits(*updated);}
   runtime=actual;if(!a.write(r.r3++,actual))return status(a.status);
  }
  if(entry==0x54c1b){if(!a.write(r.r3++,Word(terminator)))return status(a.status);const auto traced=append({direct?0u:descriptor,entry,record,record+(direct?0u:1u),1,currentSource(),runtime,!direct,true});if(traced!=Status::applied)return traced;writes=pending;registers=r;if(output)*output=metadata;scratch.r0=direct?entry:descriptor;scratch.r5=entry;scratch.x0=direct?0x54c19:0x54c13;scratch.a=std::int64_t(runtime)*(std::int64_t{1}<<24);scratch.hasA=!direct;scratch.terminal=true;if(endpoint)*endpoint=scratch;return Status::applied;}
  if(entry==0x54dfe){const auto value=a.read(r.r4++);if(!value)return Status::missingMemory;if(!a.write(r.r3++,*value)||!a.write(r.r3++,0))return status(a.status);const auto s=branch(read,writable,pending,r,false,addressing,&scratch);if(s!=Status::applied)return s;const auto traced=append({direct?0u:descriptor,entry,record,record+(direct?0u:1u),3,currentSource(),runtime,!direct,false});if(traced!=Status::applied)return traced;continue;}
  const auto s=construct(entry,read,writable,pending,r,addressing,&scratch);if(s!=Status::applied)return s;const auto traced=append({direct?0u:descriptor,entry,record,record+(direct?0u:1u),constructor(entry)->count,currentSource(),runtime,!direct,false});if(traced!=Status::applied)return traced;
 }
 return Status::capacity;
}
// These are the actual handler tables in X RAM. The original indirect branch
// is authenticated before its native implementation is selected.
inline constexpr std::array<unsigned,8> censusHandlers{{0x101,0x101,0x54c5b,0x54c5b,0x54c46,0x54c46,0x54d09,0x101}};
inline constexpr std::array<unsigned,8> physicalHandlers{{0x101,0x101,0x54ceb,0x54cf0,0x54cab,0x54cb6,0x54d39,0x101}};
template<class Read,class Writable> inline Status census(const Read& read,const Writable& writable,Journal& writes,Registers& registers,Word actualY16,const Addressing& addressing)noexcept {
 if(!addressing.valid())return Status::invalidInput;
 if(actualY16!=1||registers.r4>0xffffffu-maximumWords)return Status::invalidInput;
 auto pending=writes;auto r=registers;b::Access<Read,Writable> a(read,writable,pending);
 const auto put=[&](unsigned at,Word value){return a.write(at,value);};
 const auto failure=[&](){return status(a.status);};
 for(unsigned step=0;step<maximumWords;++step){
  const unsigned at=r.r4++;const auto value=a.read(at);if(!value)return Status::missingMemory;
  const unsigned raw=b::bits(*value);if(raw==terminator){writes=pending;registers=r;return Status::applied;}
  if((raw&0xc00000u)!=0x800000u)continue;
  const unsigned kind=(raw>>19)&7u,key=raw&0x7ffffu;const auto handler=a.read(0x1f8f+kind);
  if(!handler)return Status::missingMemory;if(b::bits(*handler)!=censusHandlers[kind])return Status::unknownHandler;if(kind<2||kind==7)continue;
  if(kind==6){
   const auto begin=a.read(0x54d04);if(!begin)return Status::missingMemory;unsigned row=b::bits(*begin);bool found=false;
   for(unsigned n=0;n<maximumRows;++n){
    const auto end=a.read(0x54d05);if(!end)return Status::missingMemory;const auto id=a.read(row);if(!id)return Status::missingMemory;
    if(row>=b::bits(*end))break;
    if(b::bits(*id)==key){const auto slot=a.read(row+1);if(!slot)return Status::missingMemory;if(!put(at,add(*slot,b::stored(0xb00000u))))return failure();found=true;break;}row+=3;
   }
   if(found)continue;
   const auto end=a.read(0x54d05),limit=a.read(0x54d06);if(!end||!limit)return Status::missingMemory;row=b::bits(*end);if(row>=b::bits(*limit))return Status::capacity;
   if(!put(row,Word(key)))return failure();const auto slot=a.read(0x54d08);if(!slot)return Status::missingMemory;
   if(!put(row+1,*slot)||!put(row+2,0)||!put(0x54d08,add(*slot,1))||!put(0x54d05,b::stored(row+3))||!put(at,add(*slot,b::stored(0xb00000u))))return failure();
  }else{
   const auto end=a.read(0x1f8d),base=a.read(0x1f8c);if(!end||!base)return Status::missingMemory;unsigned row=b::bits(*end);
   if(kind>=4){
    const auto limit=a.read(0x1f8e);if(!limit)return Status::missingMemory;if(row>=b::bits(*limit))return Status::capacity;
    if(!put(row,Word(key)))return failure();const auto current=a.read(at),origin=a.read(0x1f8c);if(!current||!origin)return Status::missingMemory;
    const auto mapped=b::stored((b::bits(*current)&0xf80000u)-b::bits(*origin)+row);
    if(!put(row+1,0)||!put(at,mapped)||!put(0x1f8d,b::stored(row+2)))return failure();
   }else{
    bool found=false;
    for(unsigned n=0;n<maximumRows&&row>b::bits(*base);++n){row-=2;const auto id=a.read(row);if(!id)return Status::missingMemory;if(b::bits(*id)==key){found=true;break;}}
    if(!found)return Status::missingDefinition;
    const auto current=a.read(at),origin=a.read(0x1f8c),references=a.read(row+1);if(!current||!origin||!references)return Status::missingMemory;
    const auto mapped=b::stored((b::bits(*current)&0xf80000u)-b::bits(*origin)+row);
    if(!put(at,mapped)||!put(row+1,add(*references,-1)))return failure();
   }
  }
 }
 return Status::capacity;
}

// P54C72 and its literal54CAB..54D39 handlers. Small scalar buffers reuse
// scalar rows only; vector rows can reuse an already larger vector. Negative
// live-reference counts keep a physical row occupied. Conditional scalar mode
// deliberately bypasses reuse, exactly as the original marker scan does.
template<class Read,class Writable> inline Status physical(const Read& read,const Writable& writable,Journal& writes,Registers& registers,Word actualY16,Word actualY2C,const Addressing& addressing)noexcept {
 if(!addressing.valid())return Status::invalidInput;
 if(actualY16!=1||actualY2C<0||actualY2C>12||registers.r4>0xffffffu-maximumWords)return Status::invalidInput;
 auto pending=writes;auto r=registers;b::Access<Read,Writable> a(read,writable,pending);
 const auto put=[&](unsigned at,Word value){return a.write(at,value);};const auto failure=[&](){return status(a.status);};
 if(!put(0x1f9d,Word((1u<<unsigned(actualY2C))+32)))return failure();
 for(unsigned step=0;step<maximumWords;++step){
  const unsigned at=r.r4++;const auto value=a.read(at);if(!value)return Status::missingMemory;const auto raw=b::bits(*value);
  if(*value>=0){
   const auto old=a.read(0x1f9c);if(!old)return Status::missingMemory;if(raw==terminator){const auto used=a.read(0x1f9b);if(!used)return Status::missingMemory;r.y0=*used;writes=pending;registers=r;return Status::applied;}
   Word mode=*old;if(raw==0xf83||raw==0x5b702)mode=Word(terminator);if(raw==0xf8d||raw==0x5b714)mode=0;if(!put(0x1f9c,mode))return failure();continue;
  }
  if((raw&0xc00000u)!=0x800000u)continue;
  const unsigned kind=(raw>>19)&7u,key=raw&0x7ffffu;const auto handler=a.read(0x1f9e +kind);
  if(!handler)return Status::missingMemory;if(b::bits(*handler)!=physicalHandlers[kind])return Status::unknownHandler;if(kind<2||kind==7)continue;
  if(kind==6){const auto base=a.read(0x54d07);if(!base)return Status::missingMemory;if(!put(at,add(Word(key),*base)))return failure();continue;}
  const auto begin=a.read(0x1f97),end=a.read(0x1f98),vectorSize=a.read(0x1f9d);if(!begin||!end||!vectorSize)return Status::missingMemory;
  const Word size=(kind&1u)?*vectorSize:actualY16;unsigned row=b::bits(*begin);
  if(kind<4){
   bool found=false;for(unsigned n=0;n<maximumRows&&row<b::bits(*end);++n,row+=4){const auto id=a.read(row);if(!id)return Status::missingMemory;if(b::bits(*id)==key){found=true;break;}}
   if(!found)return Status::missingDefinition;const auto refs=a.read(row+2);if(!refs)return Status::missingMemory;if(!put(row+2,add(*refs,1)))return failure();
   const auto offset=a.read(row+1),base=a.read(0x1f9a);if(!offset||!base)return Status::missingMemory;if(!put(at,add(*offset,*base)))return failure();continue;
  }
  const auto denseBase=a.read(0x1f8c);if(!denseBase)return Status::missingMemory;const auto references=a.read(b::bits(*denseBase)+key+1);if(!references)return Status::missingMemory;
  bool reuse=false;const auto mode=a.read(0x1f9c);if(!mode)return Status::missingMemory;
  if(kind!=4||!*mode)for(unsigned n=0;n<maximumRows&&row<b::bits(*end);++n,row+=4){
   const auto refs=a.read(row+2),oldSize=a.read(row+3);if(!refs||!oldSize)return Status::missingMemory;
   if(*refs<0||*oldSize<size||(size==actualY16&&*oldSize!=size))continue;reuse=true;break;
  }
  if(!reuse){row=b::bits(*end);const auto used=a.read(0x1f9b);if(!used)return Status::missingMemory;
   if(!put(0x1f9b,add(*used,size))||!put(row+3,size)||!put(row+2,*references)||!put(row+1,*used)||!put(row,Word(key)))return failure();
   const auto base=a.read(0x1f9a);if(!base)return Status::missingMemory;if(!put(at,add(*used,*base))||!put(0x1f98,b::stored(row+4)))return failure();
  }else{
   if(!put(row+2,*references)||!put(row,Word(key)))return failure();const auto offset=a.read(row+1),base=a.read(0x1f9a);if(!offset||!base)return Status::missingMemory;if(!put(at,add(*offset,*base)))return failure();
  }
 }
 return Status::capacity;
}
// P54D3F publishes the declared global-initialization cells after storage has
// actually been allocated. Allocation identity/base are supplied canonically.
template<class Read,class Writable> inline Status initializeGlobals(const Read& read,const Writable& writable,Journal& writes,const Addressing& addressing)noexcept {
 if(!addressing.valid())return Status::invalidInput;
 auto pending=writes;b::Access<Read,Writable> a(read,writable,pending);const auto count=a.read(0x54d08),base=a.read(0x54d07),table=a.read(0x54d04);if(!count||!base||!table)return Status::missingMemory;if(*count<0||unsigned(*count)>maximumRows)return Status::invalidInput;
 for(unsigned i=0;i<unsigned(*count);++i){const auto value=a.read(b::bits(*table)+3*i+2);if(!value)return Status::missingMemory;if(!a.write(b::bits(*base)+i,*value))return status(a.status);}writes=pending;return Status::applied;
}
} // namespace virion::ti2::descriptor_compiler

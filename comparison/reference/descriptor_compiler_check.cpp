#include "virion/ti2_descriptor_compiler.hpp"
#include "virion/ti2_program_code_relocation.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::descriptor_compiler;namespace b=virion::ti2::source_bindings;
int main(int argc,char** argv){
c::Addressing addressing;addressing.actual=true;addressing.m.fill(0xffffff); if(argc!=3)return 2;
 std::ifstream resourceFile(argv[2],std::ios::binary);std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(resourceFile),{}};const auto resources=b::Resources::parse(bytes.data(),bytes.size());if(!resources)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream file(argv[1]);unsigned area,at,w;while(file>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!file.eof())return 2;}
 const auto put=[&](unsigned at,unsigned w){memory.set(MemArea_X,at,w&0xffffffu);};const auto get=[&](unsigned at){return b::stored(memory.get(MemArea_X,at));};
 const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};const auto reg=[&](EReg reg){TReg24 value;dsp.readReg(reg,value);return unsigned(value.var);};
 unsigned unusedM1=0xffffff;const auto run=[&](unsigned entry,c::Registers& r,unsigned shift){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_M1,unusedM1);wr(Reg_R4,r.r4);memory.set(MemArea_Y,0x16,1);memory.set(MemArea_Y,0x2c,shift);memory.set(MemArea_P,0x1ef0,0xbf080);memory.set(MemArea_P,0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("timeout");r.r4=reg(Reg_R4);r.y0=b::stored(reg(Reg_Y0));};
 std::vector<c::Word> native(0x100000);c::Journal journal;const auto read=[&](unsigned at)->std::optional<c::Word>{if(at>=native.size())return {};return native[at];};const auto writable=[&](unsigned at){return at<native.size();};
 std::mt19937 rng(880088);std::uint64_t checked=0;
 const auto check=[&](const char* what,unsigned scenario,c::Word actual,c::Word expected){++checked;if(actual!=expected){std::cerr<<"FAIL "<<what<<" scenario="<<scenario<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(what);}};
 const auto view=[&](unsigned at){if(const auto value=journal.latest(at))return *value;return native[at];};
 const auto compare=[&](unsigned n,const char* label){for(unsigned at=0x1f8c;at<0x1fa6;++at)check(label,n,view(at),get(at));for(unsigned at=0x54d04;at<=0x54d08;++at)check(label,n,view(at),get(at));for(unsigned at=0x70000;at<0x77800;++at)check(label,n,view(at),get(at));};
 for(unsigned n=0;n<2048;++n){unusedM1=n%24u==0u?0xffffffu:((1u<<(n%24u))-1u);addressing.m[1]=unusedM1;
  for(unsigned at=0x70000;at<0x77800;++at)put(at,rng());
  put(0x1f8c,0x72000);put(0x1f8d,0x72000);put(0x1f8e,0x72800);
  put(0x1f97,0x73000);put(0x1f98,0x73000);put(0x1f99,0x73800);put(0x1f9a,0x76000);put(0x1f9b,0);put(0x1f9c,0);
  put(0x54d04,0x74000);put(0x54d05,0x74000);put(0x54d06,0x74800);put(0x54d07,0x77000);put(0x54d08,0);
  unsigned cursor=0x70000;const auto emit=[&](unsigned value){put(cursor++,value);};
  for(unsigned section=0;section<8;++section){
   emit(n%3==0&&section==2?0xf83:n%3==1&&section==2?0x5b702:0x1234);
   const unsigned scalar=0x1000+2*section,vector=scalar+1;emit(0xa00000|scalar);emit(0xa80000|vector);
   const unsigned uses=1+rng()%5;for(unsigned i=0;i<uses;++i){emit(0x900000|scalar);emit(0x980000|vector);if(i%2)emit(0xb00000|(0x1500+section%3));emit(0x1f03);emit(std::array<unsigned,3>{{0x800000,0x880000,0xb80000}}[i%3]);}
   if(section==3)emit(n%3==0?0xf8d:0x5b714);
  }emit(c::terminator);
  for(unsigned at=0x70000;at<0x77800;++at)native[at]=get(at);for(unsigned at=0x1f8c;at<0x1fa6;++at)native[at]=get(at);for(unsigned at=0x54d04;at<=0x54d08;++at)native[at]=get(at);journal.clear();
  c::Registers actual{0x70000,0},expected=actual;
  auto status=c::census(read,writable,journal,actual,1,addressing);if(status!=c::Status::applied){std::cerr<<"census status "<<unsigned(status)<<'\n';return 1;}run(0x54c2a,expected,n%10);check("census-r4",n,c::Word(actual.r4),c::Word(expected.r4));compare(n,"census-memory");
  actual.r4=expected.r4=0x70000;status=c::physical(read,writable,journal,actual,1,c::Word(n%10),addressing);if(status!=c::Status::applied){std::cerr<<"physical status "<<unsigned(status)<<'\n';return 1;}run(0x54c72,expected,n%10);check("physical-r4",n,c::Word(actual.r4),c::Word(expected.r4));check("physical-y0",n,actual.y0,expected.y0);compare(n,"physical-memory");
  if(c::initializeGlobals(read,writable,journal,addressing)!=c::Status::applied)return 1;run(0x54d3f,expected,n%10);compare(n,"global-memory");
 }

 std::vector<unsigned> descriptors;
 for(unsigned at=0x567d3;at<0x56b39;++at){const unsigned d=memory.get(MemArea_X,at);if(d<0x80000&&memory.get(MemArea_X,d)==d+6&&memory.get(MemArea_X,d+5)==0x200&&std::find(descriptors.begin(),descriptors.end(),d)==descriptors.end())descriptors.push_back(d);}
 for(auto d:{0x594a2u,0x595b7u,0x5aaa7u,0x5951fu,0x5954eu,0x59581u,0x5969bu,0x5971fu})descriptors.push_back(d);
 descriptors.push_back(c::terminator);std::vector<unsigned> originalEntries;for(auto d:descriptors)originalEntries.push_back(memory.get(MemArea_X,d));

 std::uint64_t constructorCases=0;
 std::vector<unsigned> constructors;for(auto descriptor:descriptors){const auto entry=memory.get(MemArea_X,descriptor+1);if(c::constructor(entry)&&std::find(constructors.begin(),constructors.end(),entry)==constructors.end())constructors.push_back(entry);}
 for(auto entry:constructors)for(unsigned n=0;n<64;++n){
  for(unsigned at=0x70000;at<0x70400;++at)put(at,rng());const unsigned args=0x70100,output=n%4==0?args:n%4==1?args+1:n%4==2?args-1:0x70200;
  for(unsigned at=0x70000;at<0x70400;++at)native[at]=get(at);
  // The expanded catalog now reaches54DFE, previously skipped as unknown.
  // Supply its actual fixup-table context on both sides; keep alias inputs
  // and RNG order unchanged. An absent table is a valid native rejection.
  if(c::constructor(entry)->fixup){
   for(unsigned at=0x70400;at<0x70500;++at){put(at,0);native[at]=get(at);}
   put(0x54dba,0x70400);put(0x54dbb,0x70400);put(0x54dbc,0x70500);
   for(unsigned at=0x54dba;at<=0x54dbc;++at)native[at]=get(at);
  }
  journal.clear();b::Registers actual{0,0,output,args};
  const auto constructorStatus=c::construct(entry,read,writable,journal,actual,addressing);if(constructorStatus!=c::Status::applied){std::cerr<<"constructor rejected entry="<<std::hex<<entry<<" case="<<std::dec<<n<<" status="<<unsigned(constructorStatus)<<"\n";return 1;}
  wr(Reg_R3,output);c::Registers expected{args,0};run(entry,expected,6);check("constructor-r3",n,actual.r3,reg(Reg_R3));check("constructor-r4",n,actual.r4,expected.r4);for(unsigned at=0x70000;at<0x70400;++at)check("constructor-alias",n,view(at),get(at));
  if(c::constructor(entry)->fixup){for(unsigned at=0x70400;at<0x70500;++at)check("constructor-fixup",n,view(at),get(at));for(unsigned at=0x54dba;at<=0x54dbc;++at)check("constructor-fixup-context",n,view(at),get(at));}
  ++constructorCases;
 }
 for(unsigned model=0;model<8;++model)for(unsigned n=0;n<128;++n){
  for(unsigned at=0x70000;at<0x77800;++at)put(at,rng());
  put(0x1f8c,0x72000);put(0x1f8d,0x72000);put(0x1f8e,0x72800);put(0x1f97,0x73000);put(0x1f98,0x73000);put(0x1f99,0x73800);put(0x1f9a,0x76000);put(0x1f9b,0);put(0x1f9c,0);
  put(0x54d04,0x74000);put(0x54d05,0x74000);put(0x54d06,0x74800);put(0x54d07,0x77000);put(0x54d08,0);put(0x57da3,0x75000);put(0x54dba,0x76400);put(0x54dbb,0x76400);put(0x54dbc,0x76800);
  // This cohort explicitly supplies already relocated descriptor entries.
  // Relocation/code-cache production is a different required original stage.
  for(unsigned i=0;i<descriptors.size();++i)put(descriptors[i],0x2000+16*i);
  put(0x71000,0x400000|resources->source(model)->wrapper);for(unsigned i=0;i<13;++i)put(0x71001+i,0x60000+64*i+(n%4)*4);put(0x7100d,0xa80000|(0x111+n));put(0x7100e,c::terminator);
  for(unsigned at=0x50000;at<0x60000;++at)native[at]=get(at);for(unsigned at=0x70000;at<0x77800;++at)native[at]=get(at);for(unsigned at=0x1f8c;at<0x1fa6;++at)native[at]=get(at);journal.clear();
  b::Registers actual{0,0,0x70000,0x71000},expected=actual;unsigned relocationCalls=0;
  const auto relocation=[&](unsigned,const auto&,const auto&,auto&)noexcept{++relocationCalls;return c::Status::missingRelocation;};
  c::Emission metadata;const auto emitted=c::emit(*resources,read,writable,journal,actual,relocation,addressing,&metadata);if(emitted!=c::Status::applied){std::cerr<<"emit status="<<unsigned(emitted)<<" model="<<model<<" r4="<<std::hex<<actual.r4<<std::dec<<'\n';return 1;}if(relocationCalls)return 2;if(metadata.sourceCount!=1||!metadata.sources[0].completed||metadata.sources[0].model!=model)return 2;for(unsigned i=0;i<metadata.nodeCount;++i){const auto& node=metadata.nodes[i];if(node.hasRuntime)check("manifest-runtime",n,node.runtime,view(node.record));check("manifest-arguments",n,node.arguments,node.record+(node.hasRuntime?1u:0u));check("manifest-owner",n,node.source==c::noSource?-1:int(node.source),node.stop?-1:0);}
  wr(Reg_R1,expected.r1);wr(Reg_R2,expected.r2);wr(Reg_R3,expected.r3);c::Registers original{expected.r4,0};run(0x54c07,original,n%10);expected={reg(Reg_R1),reg(Reg_R2),reg(Reg_R3),original.r4};
  check("emit-r1",n,actual.r1,expected.r1);check("emit-r2",n,actual.r2,expected.r2);check("emit-r3",n,actual.r3,expected.r3);check("emit-r4",n,actual.r4,expected.r4);check("emit-frame",n,view(0x57da3),get(0x57da3));compare(n,"emit-memory");
  if(model==4||model==6){const auto found=std::find(descriptors.begin(),descriptors.end(),0x5aefa);if(found==descriptors.end())return 2;const auto runtime=c::Word(0x2000+16*unsigned(found-descriptors.begin()));unsigned fills=0;for(unsigned at=0x70000;at<actual.r3;++at)if(view(at)==runtime){check("compiled-fill-immediate",n,view(at+1),0x1f03);++fills;}check("compiled-fill-count",n,fills,1);}
  c::Registers first{0x70000,0},second=first;const auto censusStatus=c::census(read,writable,journal,first,1,addressing);if(censusStatus!=c::Status::applied){std::cerr<<"source census status="<<unsigned(censusStatus)<<" model="<<model<<" n="<<n<<std::endl;return 1;}run(0x54c2a,second,n%10);compare(n,"source-census");
  first.r4=second.r4=0x70000;const auto physicalStatus=c::physical(read,writable,journal,first,1,c::Word(n%10),addressing);if(physicalStatus!=c::Status::applied){std::cerr<<"source physical status="<<unsigned(physicalStatus)<<" model="<<model<<" n="<<n<<std::endl;return 1;}run(0x54c72,second,n%10);check("source-physical-y0",n,first.y0,second.y0);compare(n,"source-physical");
 }

 std::uint64_t characterCases=0;
 for(auto wrapper:{0x5de27u,0x5ddfbu,0x5de59u,0x5dea3u,0x5dee7u})for(unsigned n=0;n<128;++n){
  for(unsigned at=0x70000;at<0x77800;++at)put(at,rng());
  put(0x1f8c,0x72000);put(0x1f8d,0x72000);put(0x1f8e,0x72800);put(0x1f97,0x73000);put(0x1f98,0x73000);put(0x1f99,0x73800);put(0x1f9a,0x76000);put(0x1f9b,0);put(0x1f9c,0);
  put(0x54d04,0x74000);put(0x54d05,0x74000);put(0x54d06,0x74800);put(0x54d07,0x77000);put(0x54d08,0);put(0x57da3,0x75000);
  for(unsigned i=0;i<descriptors.size();++i)put(descriptors[i],0x2000+16*i);
  put(0x71000,0x400000|wrapper);put(0x71001,0x60000+n*2);put(0x71002,0x61000+n*2);put(0x71003,0xa80711);put(0x71004,0xa80712);put(0x71005,c::terminator);
  for(unsigned at=0x50000;at<0x60000;++at)native[at]=get(at);for(unsigned at=0x70000;at<0x77800;++at)native[at]=get(at);for(unsigned at=0x1f8c;at<0x1fa6;++at)native[at]=get(at);journal.clear();
  b::Registers actual{0,0,0x70000,0x71000};c::Emission metadata;
  const auto relocation=[](unsigned,const auto&,const auto&,auto&)noexcept{return c::Status::missingRelocation;};
  if(c::emit(*resources,read,writable,journal,actual,relocation,addressing,&metadata)!=c::Status::applied)throw std::runtime_error("Character emission rejected");
  if(metadata.sourceCount!=1||!metadata.sources[0].completed||metadata.sources[0].model!=c::noSource||metadata.sources[0].wrapper!=wrapper)throw std::runtime_error("Character manifest");
  wr(Reg_R1,0);wr(Reg_R2,0);wr(Reg_R3,0x70000);c::Registers expected{0x71000,0};run(0x54c07,expected,n%8+1);
  check("character-r1",n,actual.r1,reg(Reg_R1));check("character-r2",n,actual.r2,reg(Reg_R2));check("character-r3",n,actual.r3,reg(Reg_R3));check("character-r4",n,actual.r4,expected.r4);check("character-frame",n,view(0x57da3),get(0x57da3));compare(n,"character-emitted");
  c::Registers first{0x70000,0},second=first;if(c::census(read,writable,journal,first,1,addressing)!=c::Status::applied)throw std::runtime_error("Character census");run(0x54c2a,second,n%8+1);compare(n,"character-census");
  first.r4=second.r4=0x70000;if(c::physical(read,writable,journal,first,1,c::Word(n%8+1),addressing)!=c::Status::applied)throw std::runtime_error("Character physical");run(0x54c72,second,n%8+1);compare(n,"character-physical");check("character-used",n,first.y0,second.y0);++characterCases;
 }

 std::uint64_t bootstrapAllocations=0,bootstrapMisses=0;
 const auto allocateHigh=[&](c::Word count,const auto& input,const auto& target,auto& ordered)->std::optional<c::Word>{
  b::Access<std::decay_t<decltype(input)>,std::decay_t<decltype(target)>> access(input,target,ordered);namespace rc=virion::ti2::resource_completion;rc::State state;state.configured=true;state.heap={native.data()+0x6f8bd,0x6f8bd,0x50743};state.free.base=0x53983;state.free.limit=0x53b03;
  const auto end=access.read(0x53b04),total=access.read(0x53b06),sentinel=access.read(0x53981),sentinelSize=access.read(0x53982);if(!end||!total||!sentinel||!sentinelSize)return {};state.free.end=b::bits(*end);state.free.total=*total;state.free.sentinelStart=*sentinel;state.free.sentinelSize=*sentinelSize;
  for(unsigned i=0;i<192;++i){const auto first=access.read(0x53983+2*i),size=access.read(0x53984+2*i);if(!first||!size)return {};state.free.entries[i]={b::bits(*first),*size};}
  const auto before=state.free;const auto result=rc::allocateInterval(state,count,true);++bootstrapAllocations;if(result.status==rc::Status::exhausted){++bootstrapMisses;return {};}if(result.status!=rc::Status::applied)return {};
  for(unsigned i=0;i<192;++i)if(state.free.entries[i].size!=before.entries[i].size)if(!access.write(0x53984+2*i,state.free.entries[i].size))return {};
  if(!access.write(0x53b06,state.free.total))return {};return c::Word(result.first);
 };
 for(unsigned n=0;n<128;++n){
  for(unsigned at=0x53981;at<0x53b07;++at)put(at,0);const unsigned size=n%4==0?6400:n%4==1?6000:n%4==2?16384:5120;put(0x53983,0x70000);put(0x53984,size);put(0x53b03,0x53983);put(0x53b04,0x53985);if(n%4==3){put(0x53985,0x73000);put(0x53986,512);put(0x53b04,0x53987);}put(0x53b05,0x53b03);put(0x53b06,n%7?size:1);put(0x550a9,0);
  for(unsigned at=0x1f8c;at<0x1fa6;++at)native[at]=get(at);for(unsigned at=0x50000;at<0x60000;++at)native[at]=get(at);journal.clear();
  if(c::bootstrap(read,writable,journal,allocateHigh,addressing)!=c::Status::applied)return 1;c::Registers expected{0,0};run(0x551cc,expected,6);
  for(unsigned at=0x53981;at<0x53b07;++at)check("bootstrap-free",n,view(at),get(at));for(unsigned at=0x1f8c;at<0x1fa6;++at)check("bootstrap-globals",n,view(at),get(at));for(auto at:{0x57da3u,0x57e30u,0x550a9u,0x54d04u,0x54d05u,0x54d06u,0x54d08u,0x54dbau,0x54dbbu,0x54dbcu})check("bootstrap-pointers",n,view(at),get(at));
  for(auto at:{0x1f8du,0x1f98u,0x54d05u,0x54dbbu,0x1f9bu,0x54d08u}){put(at,n+1);if(!journal.stage(at,c::Word(n+1)))return 2;}
  const auto calls=bootstrapAllocations;if(c::bootstrap(read,writable,journal,allocateHigh,addressing)!=c::Status::applied)return 1;if(bootstrapAllocations!=calls)return 2;run(0x551cc,expected,6);for(auto at:{0x57da3u,0x1f8du,0x1f98u,0x54d05u,0x54dbbu,0x1f9bu,0x54d08u})check("bootstrap-retained",n,view(at),get(at));
 }
 for(unsigned n=0;n<32;++n){put(0x54d04,0x74000);put(0x54d07,0x77000);put(0x54d08,n);for(unsigned i=0;i<n;++i)put(0x74002+3*i,rng());for(unsigned at=0x74000;at<0x77800;++at)native[at]=get(at);for(unsigned at=0x54d04;at<=0x54d08;++at)native[at]=get(at);journal.clear();if(c::initializeGlobals(read,writable,journal,addressing)!=c::Status::applied)return 1;c::Registers expected{0,0};run(0x54d3f,expected,6);for(unsigned at=0x77000;at<0x77800;++at)check("global-count-zero-and-positive",n,view(at),get(at));}
 namespace pc=virion::ti2::program_code;std::uint64_t realLoaderCalls=0,realLoaderMisses=0;
 for(unsigned model=0;model<8;++model)for(unsigned n=0;n<8;++n){
  for(unsigned at=0x70000;at<0x7c100;++at)put(at,rng());
  put(0x1f8c,0x72000);put(0x1f8d,0x72000);put(0x1f8e,0x72800);put(0x1f97,0x73000);put(0x1f98,0x73000);put(0x1f99,0x73800);put(0x1f9a,0xe00);put(0x1f9b,0);put(0x1f9c,0);put(0x54d04,0x74000);put(0x54d05,0x74000);put(0x54d06,0x74800);put(0x54d07,0x77000);put(0x54d08,0);put(0x57da3,0xc00);put(0x54dba,0x76400);put(0x54dbb,0x76400);put(0x54dbc,0x76800);
  const unsigned pool=n%2?0x78000:0x2000;put(0x57d05,0x77900);put(0x57d06,0x77902);put(0x77900,pool);put(0x77901,n%4==0?0:n%4==1?128:16384);put(0x53b06,0x20000);
  for(unsigned i=0;i<descriptors.size();++i)put(descriptors[i],originalEntries[i]);
  put(0x71000,0x400000|resources->source(model)->wrapper);for(unsigned i=0;i<13;++i)put(0x71001+i,0x60000+64*i);put(0x7100d,0xa80111);put(0x7100e,c::terminator);
  for(unsigned at=0;at<0x2000;++at)native[at]=get(at);for(unsigned at=0x50000;at<0x60000;++at)native[at]=get(at);for(unsigned at=0x70000;at<0x7c100;++at)native[at]=get(at);journal.clear();pc::Programs programs;pc::Registers loaderRegisters;
  const auto pWritable=[](unsigned at){return at<0x100000;};
  const auto relocation=[&](unsigned descriptor,const auto& input,const auto& writableX,auto& ordered){bool allocated=false;const auto s=pc::relocate(descriptor,input,writableX,pWritable,{0x20000,true},ordered,programs,loaderRegisters,&allocated);++realLoaderCalls;if(!allocated)++realLoaderMisses;return s==pc::Status::applied?c::Status::applied:s==pc::Status::capacity?c::Status::capacity:s==pc::Status::invalidInput?c::Status::invalidInput:c::Status::missingMemory;};
  b::Registers actual{0,0,0x70000,0x71000};c::Emission metadata;const auto emitted=c::emit(*resources,read,writable,journal,actual,relocation,addressing,&metadata);if(emitted!=c::Status::applied){std::cerr<<"real loader emit status="<<unsigned(emitted)<<" model="<<model<<" n="<<n<<std::endl;return 1;}
  if(metadata.sourceCount!=1||!metadata.sources[0].completed||metadata.sources[0].model!=model)return 2;for(unsigned i=0;i<metadata.nodeCount;++i){const auto& node=metadata.nodes[i];if(node.hasRuntime)check("real-manifest-runtime",n,node.runtime,view(node.record));check("real-manifest-arguments",n,node.arguments,node.record+(node.hasRuntime?1u:0u));check("real-manifest-owner",n,node.source==c::noSource?-1:int(node.source),node.stop?-1:0);}
  wr(Reg_R1,0);wr(Reg_R2,0);wr(Reg_R3,0x70000);c::Registers expected{0x71000,0};run(0x54c07,expected,9);check("real-loader-r3",n,actual.r3,reg(Reg_R3));check("real-loader-r4",n,actual.r4,expected.r4);compare(n,"real-loader-compiled");
  for(auto descriptor:descriptors)check("real-loader-entry",n,view(descriptor),get(descriptor));for(unsigned at=0x77900;at<0x77902;++at)check("real-loader-free",n,view(at),get(at));check("real-loader-total",n,view(0x53b06),get(0x53b06));
  for(std::size_t i=0;i<programs.writes.size();++i){const auto* w=programs.writes.at(i);if(programs.writes.latest(w->address)!=w->value)continue;check("real-loader-onchip-p",n,w->value,b::stored(memory.get(MemArea_P,w->address)));}
  for(unsigned at=0x78000;at<0x7c100;++at)check("real-loader-external-xp",n,view(at),get(at));
  c::Registers first{0x70000,0},second=first;const auto censusStatus=c::census(read,writable,journal,first,1,addressing);if(censusStatus!=c::Status::applied)return 1;run(0x54c2a,second,9);compare(n,"real-loader-census");first.r4=second.r4=0x70000;const auto physicalStatus=c::physical(read,writable,journal,first,1,9,addressing);if(physicalStatus!=c::Status::applied)return 1;run(0x54c72,second,9);check("real-loader-physical-used",n,first.y0,second.y0);compare(n,"real-loader-physical");
 }
 std::cout<<"PASS descriptor census/physical/global publication cases="<<(3328+constructorCases)<<" bootstrapAllocations="<<bootstrapAllocations<<" bootstrapMisses="<<bootstrapMisses<<" realLoaderCalls="<<realLoaderCalls<<" realLoaderMisses="<<realLoaderMisses<<" constructorAliasCases="<<constructorCases<<" fixedCharacterCases="<<characterCases<<" checks="<<checked<<" maxError=0\n";
}

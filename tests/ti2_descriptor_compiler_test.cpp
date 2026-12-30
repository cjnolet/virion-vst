#include "virion/ti2_descriptor_compiler.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace c=virion::ti2::descriptor_compiler;namespace b=virion::ti2::source_bindings;
static b::Resources templates(){
 std::array<unsigned,b::Resources::byteSize/4> words{};constexpr std::array<unsigned,8> header{{0x42445356,1,8,13,0x567c9,7,0x57da5,0x57dc4}},wrappers{{0x567d3,0x569f9,0x567ea,0x56814,0x5685f,0x568ed,0x568a2,0x56973}},masks{{0x1000,0x1017,0x1f0b,0x1f8f,0x1f4b,0x1feb,0x1f4b,0x1feb}};
 for(unsigned i=0;i<8;++i)words[i]=header[i];unsigned cursor=8;for(unsigned model=0;model<8;++model){const unsigned body=wrappers[model]+5;words[cursor++]=model;words[cursor++]=wrappers[model];words[cursor++]=body;for(unsigned i=0;i<13;++i)words[cursor++]=(i==12?0xa80000u:i==10?0x980000u:0x900000u)|((masks[model]&(1u<<i))?body+i:0u);}
 std::array<unsigned char,b::Resources::byteSize> bytes{};for(unsigned i=0;i<words.size();++i)for(unsigned k=0;k<4;++k)bytes[4*i+k]=static_cast<unsigned char>((words[i]>>(8*k))&255u);const auto resource=b::Resources::parse(bytes.data(),bytes.size());assert(resource);return *resource;
}
struct Fixture {
 std::vector<c::Word> memory=std::vector<c::Word>(0x80000);
 void setup(bool forced=false,bool incomplete=false){
  memory[0x1f8c]=memory[0x1f8d]=0x72000;memory[0x1f8e]=0x72800;memory[0x1f97]=memory[0x1f98]=0x73000;memory[0x1f99]=0x73800;memory[0x1f9a]=0x76000;memory[0x1f9b]=memory[0x1f9c]=0;
  memory[0x54d04]=memory[0x54d05]=0x74000;memory[0x54d06]=0x74800;memory[0x54d07]=0x77000;memory[0x54d08]=0;
  for(unsigned i=0;i<8;++i){memory[0x1f8f+i]=int(c::censusHandlers[i]);memory[0x1f9e +i]=int(c::physicalHandlers[i]);}
  unsigned at=0x70000;const auto put=[&](unsigned value){memory[at++]=b::stored(value);};
  put(0xa00010);if(!incomplete)put(0x900010);if(forced)put(0xf83);put(0xa00020);put(0x900020);if(incomplete)put(0x900010);put(0xf8d);put(0xa80030);put(0x980030);put(0xa80040);put(0x980040);put(0xb00050);put(0xb00050);put(0x1f03);put(0x800000);put(0x880000);put(0xb80000);put(c::terminator);
 }
};
static bool same(const c::Journal& a,const c::Journal& b){if(a.size()!=b.size())return false;for(std::size_t i=0;i<a.size();++i)if(a.at(i)->address!=b.at(i)->address||a.at(i)->value!=b.at(i)->value)return false;return true;}
int main(int argc,char** argv){c::Addressing addressing;addressing.actual=true;addressing.m.fill(0xffffff);assert(argc==1||argc==2);auto resource=templates();if(argc==2){std::ifstream file(argv[1],std::ios::binary);std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file),{}};const auto parsed=b::Resources::parse(bytes.data(),bytes.size());assert(parsed);resource=*parsed;}
 Fixture fixture;const auto read=[&](unsigned at)->std::optional<int>{if(at>=fixture.memory.size())return {};return fixture.memory[at];};const auto writable=[&](unsigned at){return at<fixture.memory.size();};
 c::Journal journal;const auto value=[&](unsigned at){if(const auto v=journal.latest(at))return *v;return fixture.memory[at];};
 for(unsigned mode=0;mode<3;++mode){fixture.setup(mode==1,mode==2);journal.clear();c::Registers registers{0x70000,0};assert(c::census(read,writable,journal,registers,1,addressing)==c::Status::applied);registers.r4=0x70000;assert(c::physical(read,writable,journal,registers,1,6,addressing)==c::Status::applied);assert(registers.y0==int(mode?98:97));assert(value(0x1f9b)==registers.y0);assert(value(0x54d08)==1);assert(journal.stage(0x74002,123));assert(c::initializeGlobals(read,writable,journal,addressing)==c::Status::applied&&value(0x77000)==123);}
 fixture.setup();journal.clear();assert(journal.stage(0x77001,77));const auto before=journal;const c::Registers initial{0x70000,991};auto registers=initial;
 auto unknown=addressing;unknown.actual=false;assert(c::census(read,writable,journal,registers,1,unknown)==c::Status::invalidInput&&same(journal,before));unknown=addressing;unknown.m[4]=0;assert(c::census(read,writable,journal,registers,1,unknown)==c::Status::invalidInput&&same(journal,before));
 assert(c::census(read,writable,journal,registers,0,addressing)==c::Status::invalidInput&&same(journal,before)&&registers.r4==initial.r4);
 fixture.memory[0x1f93]++;assert(c::census(read,writable,journal,registers,1,addressing)==c::Status::unknownHandler&&same(journal,before)&&registers.r4==initial.r4);fixture.memory[0x1f93]--;
 const auto failRead=[&](unsigned at)->std::optional<int>{if(at==0x7000f)return {};return read(at);};assert(c::census(failRead,writable,journal,registers,1,addressing)==c::Status::missingMemory&&same(journal,before)&&registers.r4==initial.r4);
 fixture.memory[0x70000]=b::stored(0x900099);assert(c::census(read,writable,journal,registers,1,addressing)==c::Status::missingDefinition&&same(journal,before));fixture.setup();fixture.memory[0x1f8e]=0x72000;assert(c::census(read,writable,journal,registers,1,addressing)==c::Status::capacity&&same(journal,before));
 fixture.setup();journal.clear();assert(c::census(read,writable,journal,registers,1,addressing)==c::Status::applied);const auto census=journal;registers=initial;const auto reject=[&](unsigned at){return writable(at)&&at!=0x73002;};assert(c::physical(read,reject,journal,registers,1,6,addressing)==c::Status::missingMemory&&same(journal,census)&&registers.r4==initial.r4);
 fixture.setup();journal.clear();fixture.memory[0x71000]=0x56792;fixture.memory[0x71001]=0x1f03;fixture.memory[0x71002]=b::stored(0xa80777);fixture.memory[0x71003]=c::terminator;fixture.memory[0x56792]=0x1200;fixture.memory[0x56793]=0x5678c;fixture.memory[c::terminator]=0x1300;fixture.memory[c::terminator+1]=0x54c1b;
 const auto relocation=[](unsigned,const auto&,const auto&,auto&)noexcept{return c::Status::missingRelocation;};c::Emission metadata;b::Registers emitted{0,0,0x70000,0x71000};assert(c::emit(resource,read,writable,journal,emitted,relocation,addressing,&metadata)==c::Status::applied&&emitted.r3==0x70005&&value(0x70001)==0x1f03&&metadata.nodeCount==2&&metadata.nodes[0].descriptor==0x56792&&metadata.nodes[0].arguments==0x70001&&metadata.nodes[0].count==2&&metadata.nodes[1].stop);
 fixture.memory[0x56792]=0x56798;journal.clear();metadata.nodeCount=99;const auto untouched=emitted;emitted={0,0,0x70000,0x71000};assert(c::emit(resource,read,writable,journal,emitted,relocation,addressing,&metadata)==c::Status::missingRelocation&&journal.size()==0&&emitted.r3==0x70000&&metadata.nodeCount==99);emitted=untouched;

 // Cold bootstrap consumes five explicit actual high-allocation outcomes;
 // retained reset consumes none. Missing/zero outcomes preserve all stores.
 fixture.memory[0x550a9]=0;journal.clear();assert(journal.stage(0x77001,91));unsigned allocations=0;
 const auto high=[&](int count,const auto&,const auto&,auto&)->std::optional<int>{constexpr std::array<int,5> counts{{128,4000,400,80,200}};assert(allocations<counts.size()&&count==counts[allocations]);return 0xb0000-int(allocations++)*8192;};
 assert(c::bootstrap(read,writable,journal,high,addressing)==c::Status::applied&&allocations==5&&value(0x57da3)==0xc00&&value(0x550a9)==65536&&value(0x1f8e)-value(0x1f8c)==4000&&value(0x54dbc)-value(0x54dba)==200);
 assert(journal.stage(0x1f8d,value(0x1f8c)+2)&&journal.stage(0x54d08,9));const auto noAllocation=[](int,const auto&,const auto&,auto&)->std::optional<int>{assert(false);return {};};
 assert(c::bootstrap(read,writable,journal,noAllocation,addressing)==c::Status::applied&&value(0x1f8d)==value(0x1f8c)&&value(0x54d08)==0);
 journal.clear();assert(journal.stage(0x77001,91));const auto beforeMissing=journal;const auto missing=[](int,const auto&,const auto&,auto&)->std::optional<int>{return {};};assert(c::bootstrap(read,writable,journal,missing,addressing)==c::Status::missingAllocation&&same(journal,beforeMissing));const auto zero=[](int,const auto&,const auto&,auto&)->std::optional<int>{return 0;};assert(c::bootstrap(read,writable,journal,zero,addressing)==c::Status::missingAllocation&&same(journal,beforeMissing));
 fixture.memory[0x54d08]=1;const auto globals=[](int count,unsigned chain,const auto&,const auto&,auto&)->std::optional<int>{assert(count==1&&chain==0x1f4e);return 0x77000;};assert(c::preparePhysicalStorage(read,writable,journal,globals,addressing)==c::Status::applied&&value(0x1f9a)==0xe00&&value(0x54d07)==0x77000);
 fixture.memory[0x550a9]=65536;fixture.memory[0x56792]=0x1200;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned visit=0;visit<512;++visit){fixture.setup(visit%2, false);journal.clear();assert(c::bootstrap(read,writable,journal,noAllocation,addressing)==c::Status::applied);registers={0x70000,0};assert(c::census(read,writable,journal,registers,1,addressing)==c::Status::applied);registers.r4=0x70000;assert(c::physical(read,writable,journal,registers,1,6,addressing)==c::Status::applied);assert(c::initializeGlobals(read,writable,journal,addressing)==c::Status::applied);emitted={0,0,0x70100,0x71000};assert(c::emit(resource,read,writable,journal,emitted,relocation,addressing,&metadata)==c::Status::applied&&metadata.nodeCount==2);}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 std::cout<<"PASS original descriptor constructor emission, reference census, scalar/vector lifetimes, global deduplication, preserved immediates, guarded relocation, transaction rollback and512 allocation-free visits\n";
}

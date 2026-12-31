#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
namespace g=virion::ti2::canonical_graph_construction;
static g::bindings::Resources templates(){
 std::array<unsigned,g::bindings::Resources::byteSize/4> words{};constexpr std::array<unsigned,8> header{{0x42445356,1,8,13,0x567c9,7,0x57da5,0x57dc4}},wrappers{{0x567d3,0x569f9,0x567ea,0x56814,0x5685f,0x568ed,0x568a2,0x56973}},masks{{0x1000,0x1017,0x1f0b,0x1f8f,0x1f4b,0x1feb,0x1f4b,0x1feb}};
 for(unsigned i=0;i<8;++i)words[i]=header[i];unsigned cursor=8;for(unsigned model=0;model<8;++model){const unsigned body=wrappers[model]+5;words[cursor++]=model;words[cursor++]=wrappers[model];words[cursor++]=body;for(unsigned i=0;i<13;++i)words[cursor++]=(i==12?0xa80000u:i==10?0x980000u:0x900000u)|((masks[model]&(1u<<i))?body+i:0u);}
 std::array<unsigned char,g::bindings::Resources::byteSize> bytes{};for(unsigned i=0;i<words.size();++i)for(unsigned k=0;k<4;++k)bytes[4*i+k]=static_cast<unsigned char>((words[i]>>(8*k))&255u);const auto resource=g::bindings::Resources::parse(bytes.data(),bytes.size());assert(resource);return *resource;
}
int main(int argc,char**argv){auto engine=std::make_unique<virion::Engine>();assert(argc==1||argc==2);std::optional<g::bindings::Resources> sources=templates();if(argc==2){std::ifstream file(argv[1],std::ios::binary);std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file),{}};sources=g::bindings::Resources::parse(bytes.data(),bytes.size());assert(sources);}
 std::vector<int> x(0xc0000),y(0x20000);const auto read=[&](g::Space area,unsigned at)->std::optional<int>{if(at>=0xc0000)return {};return area==g::Space::x||at>=0x20000?x[at]:y[at];};const auto writable=[](unsigned at){return at<0xc0000;};
 const auto setup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);x[0x54132]=0x72040;x[0x1f3a]=0x100000;y[0x16]=1;x[0x53b03]=0x53983;x[0x53b04]=0x53985;x[0x53b05]=0x53b03;x[0x53b06]=0x20000;x[0x53983]=0x80000;x[0x53984]=0x20000;x[0x1f63]=x[0x1f66]=x[0x1f69]=0x71000;x[0x71000]=0x72000;x[0x71001]=11;x[0x71002]=22;x[0x71003]=0x54c22;x[0x72000]=0x50000;x[0x72001]=0x5678c;x[0x72003]=2;x[0x54c23]=0x54c1b;x[0x57d05]=0x57cfd;x[0x57d06]=0x57cff;x[0x57cfd]=0x124c;x[0x57cfe]=64;x[0x50000]=1;x[0x50001]=2;x[0x50002]=3;};
 for(auto phase:{g::Phase::control5513D,g::Phase::audio55177}){
  setup();auto plan=std::make_unique<g::Plan>();assert(plan->initialize(0x72040,0x100000));g::Registers r;r.m.fill(0xffffff);r.x1=0x12345;const auto initial=r;virion::ti2::program_code::Programs programs;auto journal=std::make_unique<virion::ti2::wave_cache::Writes>();
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=engine->constructTI2CanonicalGraph(phase,*sources,*plan,r,programs,read,writable,writable,*journal);allocation_probe::trackAllocations=false;
  assert(status&&!allocation_probe::allocations&&programs.writes.size()==0&&programs.stores==4&&r.r[5]==0x54c1b&&r.m==initial.m);
  const unsigned graph=phase==g::Phase::control5513D?0:2,root=graph==2?0x1f6a:0x1f64,length=graph==2?0x1f6b:0x1f65,count=graph==2?1:2;
  assert(plan->emitted[graph]&&journal->latest(root)==0x80002&&journal->latest(length)==5&&journal->latest(0x53b06)==0x20000-int(count*7)-3);
  assert(journal->latest(0x200124c)==0x200&&journal->latest(0x200124d)==1&&journal->latest(0x200124e)==2&&journal->latest(0x200124f)==3&&!journal->latest(0x124d));
  std::size_t debug=journal->size(),patch=debug,body=debug;for(std::size_t i=0;i<journal->size();++i){const auto& w=*journal->at(i);if(w.address==0x200124c)debug=i;if(w.address==0x72000&&w.value==0x124d)patch=i;if(w.address==0x200124d)body=i;}assert(debug<patch&&patch<body);
  assert(journal->latest(0x100002c)==int(graph==2?8:9));if(graph==0)assert(plan->emitted[1]&&journal->latest(0x1f67)==0x80009);
 }
 setup();auto plan=std::make_unique<g::Plan>();assert(plan->initialize(0x72040,0x100000));g::Registers r;r.m.fill(0xffffff);r.x1=0x12345;const auto original=r;virion::ti2::program_code::Programs programs;auto journal=std::make_unique<virion::ti2::wave_cache::Writes>();assert(journal->stage(7,9));
 const auto missing=[&](g::Space area,unsigned at)->std::optional<int>{if(area==g::Space::x&&at==0x50002)return {};return read(area,at);};assert(!engine->constructTI2CanonicalGraph(g::Phase::audio55177,*sources,*plan,r,programs,missing,writable,writable,*journal)&&journal->size()==1&&!plan->emitted[2]&&r.r==original.r&&programs.stores==0);
 const auto noProgram=[](unsigned at){return at<0x124e;};assert(!engine->constructTI2CanonicalGraph(g::Phase::audio55177,*sources,*plan,r,programs,read,writable,noProgram,*journal)&&journal->size()==1&&!plan->emitted[2]&&r.r==original.r&&programs.stores==0);
 x[0x54132]=0x72041;assert(engine->constructTI2CanonicalGraph(g::Phase::audio55177,*sources,*plan,r,programs,read,writable,writable,*journal).status==g::Status::invalidInput&&journal->size()==1);x[0x54132]=0x72040;
 while(journal->size()<journal->capacity())assert(journal->stage(7,9));assert(engine->constructTI2CanonicalGraph(g::Phase::audio55177,*sources,*plan,r,programs,read,writable,writable,*journal).status==g::Status::capacity&&!plan->emitted[2]&&r.r==original.r&&programs.stores==0);
 std::cout<<"PASS actual graph allocation/compiler/relocation/shrink composition, ordered independentP/X stores, owner checks, fulltransaction rollback and zero allocations\n";
}

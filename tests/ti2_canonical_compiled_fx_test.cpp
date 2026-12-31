#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace g=virion::ti2::canonical_graph_construction;
namespace b=virion::ti2::source_bindings;
namespace f=virion::ti2::canonical_compiled_fx;
static b::Resources templates(){
 std::array<unsigned,b::Resources::byteSize/4> words{};constexpr std::array<unsigned,8> header{{0x42445356,1,8,13,0x567c9,7,0x57da5,0x57dc4}},wrappers{{0x567d3,0x569f9,0x567ea,0x56814,0x5685f,0x568ed,0x568a2,0x56973}},masks{{0x1000,0x1017,0x1f0b,0x1f8f,0x1f4b,0x1feb,0x1f4b,0x1feb}};
 for(unsigned i=0;i<8;++i)words[i]=header[i];unsigned cursor=8;for(unsigned model=0;model<8;++model){const unsigned body=wrappers[model]+5;words[cursor++]=model;words[cursor++]=wrappers[model];words[cursor++]=body;for(unsigned i=0;i<13;++i)words[cursor++]=(i==12?0xa80000u:i==10?0x980000u:0x900000u)|((masks[model]&(1u<<i))?body+i:0u);}
 std::array<unsigned char,b::Resources::byteSize> bytes{};for(unsigned i=0;i<words.size();++i)for(unsigned k=0;k<4;++k)bytes[4*i+k]=static_cast<unsigned char>((words[i]>>(8*k))&255u);const auto resource=b::Resources::parse(bytes.data(),bytes.size());assert(resource);return *resource;
}
int main(){
 auto engine=std::make_unique<virion::Engine>();const auto sources=templates();
 std::vector<int> x(0xc0000),y(0x20000),p(0x20000),authentic(0xc0000);
 // Synthetic code words validate copying and admission only. The native
 // gain body is checked independently against actual firmware references.
 const auto* spec=virion::ti2::canonical_fx_code::spec(0x5ee65);assert(spec);const unsigned descriptor=spec->source-6;
 x[descriptor]=int(spec->source);x[descriptor+1]=int(spec->constructor);x[descriptor+3]=int(spec->words-1);
 for(unsigned i=0;i<spec->words;++i)x[spec->source+i]=int(0x100+i);
 authentic=x;
 x[0x54132]=0x72040;x[0x1f3a]=0x100000;y[0x16]=1;
 x[0x53b03]=0x53983;x[0x53b04]=0x53985;x[0x53b05]=0x53b03;x[0x53b06]=0x20000;x[0x53983]=0x80000;x[0x53984]=0x20000;
 x[0x1f69]=0x71000;x[0x71000]=int(descriptor);x[0x71001]=0x73000;x[0x71002]=0x73001;x[0x71003]=0x73002;x[0x71004]=g::compiler::terminator;
 x[0x73000]=0;x[0x73001]=0x200000;x[0x73002]=17;
 x[0x54c23]=0x54c1b;x[0x57d05]=0x57cfd;x[0x57d06]=0x57cff;x[0x57cfd]=0x124c;x[0x57cfe]=128;
 const auto read=[&](g::Space area,unsigned at)->std::optional<int>{if(at>=0xc0000)return {};return area==g::Space::x||at>=0x20000?x[at]:y[at];};
 const auto code=[&](unsigned at)->std::optional<int>{if(at>=0xc0000)return {};return at>=0x20000?x[at]:p[at];};
 const auto original=[&](unsigned at)->std::optional<int>{if(at>=authentic.size())return {};return authentic[at];};
 const auto writable=[](unsigned at){return at<0xc0000;};g::Registers r;r.m.fill(0xffffff);g::Plan plan;assert(plan.initialize(0x72040,0x100000));
 virion::ti2::program_code::Programs programs;auto writes=std::make_unique<virion::ti2::wave_cache::Writes>();
 assert(engine->constructTI2CanonicalGraph(g::Phase::audio55177,sources,plan,r,programs,read,writable,writable,*writes));
 f::Bindings bindings;unsigned entry=99;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto admitted=engine->prepareTI2CanonicalFXBindings(plan,2,0xe85,read,code,original,*writes,bindings,entry);
 allocation_probe::trackAllocations=false;
 assert(admitted&&!allocation_probe::allocations&&bindings.size()==1&&entry==0x124d);
 const unsigned runtimeEntry=entry;
 const auto failCode=[&](unsigned at)->std::optional<int>{if(at==runtimeEntry+spec->words-2)return {};return code(at);};
 // Pending code forwards before the backing reader, so a missing backing
 // word cannot invalidate an actual staged publication.
 assert(engine->prepareTI2CanonicalFXBindings(plan,2,0xe85,read,failCode,original,*writes,bindings,entry));
 // The real allocator can replace the extra prefetch slot with its next
 // debug header. Admission must preserve that authentic sharing behavior.
 assert(writes->stage((2u<<24)|(runtimeEntry+spec->words-1),0x200));
 assert(engine->prepareTI2CanonicalFXBindings(plan,2,0xe85,read,code,original,*writes,bindings,entry));
 f::Bindings sentinel;assert(sentinel.add(0x56373,0x14000,20));bindings=sentinel;entry=99;
 const auto unchanged=[&](){assert(entry==99&&bindings.size()==1&&bindings.source(0x56373)&&bindings.source(0x56373)->actual==0x14000&&!bindings.source(0x5ee65));};
 assert(writes->stage((2u<<24)|(runtimeEntry+spec->words-2),777));
 assert(engine->prepareTI2CanonicalFXBindings(plan,2,0xe85,read,code,original,*writes,bindings,entry).status==f::Status::unsupportedGraph);unchanged();
 assert(writes->stage((2u<<24)|(runtimeEntry+spec->words-2),authentic[spec->source+spec->words-2]));
 const auto missingOriginal=[&](unsigned at)->std::optional<int>{if(at==spec->source+spec->words-2)return {};return original(at);};
 assert(engine->prepareTI2CanonicalFXBindings(plan,2,0xe85,read,code,missingOriginal,*writes,bindings,entry).status==f::Status::missingWord);unchanged();
 auto stale=plan;stale.identity=17;assert(engine->prepareTI2CanonicalFXBindings(stale,2,0xe85,read,code,original,*writes,bindings,entry).status==f::Status::invalidSequence);unchanged();
 auto unsupported=plan;unsupported.graphs[2].nodes[0].constructor=0x5678c;
 assert(engine->prepareTI2CanonicalFXBindings(unsupported,2,0xe85,read,code,original,*writes,bindings,entry).status==f::Status::unsupportedGraph);unchanged();
 assert(engine->prepareTI2CanonicalFXBindings(plan,2,0xe85,read,code,original,*writes,bindings,entry)&&entry==runtimeEntry&&bindings.source(0x5ee65)&&!bindings.source(0x56373));
 // Publish the actual compiler stores to the same retained canonical bank.
 for(std::size_t i=0;i<writes->size();++i){const auto& w=*writes->at(i);const unsigned area=w.address>>24,at=w.address&0xffffffu;if(at>=0x20000||area==0)x[at]=w.value;else if(area==1)y[at]=w.value;else p[at]=w.value;}
 writes->clear();auto frameWrites=std::make_unique<virion::ti2::program_context::Journal>();r.r[3]=plan.graphs[2].nodes[0].arguments;r.r[5]=entry;
 virion::ti2::canonical_registers::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto processed=engine->processTI2CanonicalFXGraph(entry,0xe85,0,r,read,*frameWrites,&stack,0,1,&bindings);
 allocation_probe::trackAllocations=false;
 assert(processed&&processed.nodes==1&&frameWrites->latest(0x73002)==0x11000&&!allocation_probe::allocations);
 std::cout<<"PASS real construction-to-native gain binding, pending P/X publication, authenticated-body equality, owner/manifest/code rejection, atomic metadata and zero allocations\n";
}

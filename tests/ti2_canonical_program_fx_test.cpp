#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace f=virion::ti2::canonical_program_fx;
namespace g=virion::ti2::canonical_graph_construction;
static bool same(const f::Registers&a,const f::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 auto engine=std::make_unique<virion::Engine>();auto plan=std::make_unique<g::Plan>();assert(plan->initialize(0x72040,0x100000));
 const auto* spec=virion::ti2::canonical_fx_code::spec(0x5ee65);assert(spec);
 std::map<unsigned,int> memory{{0x54132,0x72040},{0x1f3a,0x100000},{0x1f4f,0x200000},{0x55c5e,17},{0x53c5d,0},
  {0x54147,1},{0x1f72,0},{0x1f73,0},{0x1f74,0},{0x1f6d,0},{0x548de,0},{0x1f55,0},{0x1f57,0},
  {0x1000029,0},{0x1000016,1},{0x1000048,0},{0x73000,0},{0x73002,77}};
 for(unsigned i=0;i<7;++i)memory[0x4f000+i]=0; // Actual external X/Y/P alias.
 for(unsigned graph:{0u,2u}){
  auto& manifest=plan->graphs[graph];plan->emitted[graph]=true;manifest.nodeCount=2;
  auto& node=manifest.nodes[0];node.descriptor=spec->source-6;node.constructor=spec->constructor;node.record=0x70000+graph*0x100;node.arguments=node.record+1;node.count=3;node.runtime=0x12000;node.hasRuntime=true;
  auto& stop=manifest.nodes[1];stop.descriptor=g::compiler::terminator;stop.constructor=0x54c1b;stop.record=node.record+4;stop.arguments=stop.record+1;stop.count=1;stop.runtime=graph==0?0xe1e:0xe85;stop.hasRuntime=true;stop.stop=true;
  memory[graph==0?0x1f64:0x1f6a]=int(node.record);memory[graph==0?0x1f65:0x1f6b]=6;
  memory[node.record]=node.runtime;memory[node.arguments]=0x73000;memory[node.arguments+1]=0x1f02;memory[node.arguments+2]=0x73002;memory[stop.record]=stop.runtime;memory[stop.arguments]=int(g::compiler::terminator);
 }
 std::map<unsigned,int> original{{spec->source-5,int(spec->constructor)},{spec->source-3,int(spec->words-1)}};
 for(unsigned i=0;i<spec->words;++i){original[spec->source+i]=int(0x100+i);memory[0x2012000+i]=int(0x100+i);}
 const auto read=[&](f::Space area,unsigned at)->std::optional<int>{const auto found=memory.find(virion::ti2::wave_cache::key(area,at));return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 const auto code=[&](unsigned at)->std::optional<int>{const auto found=memory.find(at<0x20000?0x2000000u|at:at);return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 const auto authentic=[&](unsigned at)->std::optional<int>{const auto found=original.find(at);return found==original.end()?std::nullopt:std::optional<int>{found->second};};
 f::Registers input;input.m.fill(0xffffff);input.r[7]=0x4a800;f::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 auto writes=std::make_unique<f::Journal>();
 for(auto entry:{f::Entry::controlE04,f::Entry::audioE65}){
  auto r=input;writes->clear();assert(writes->stage(7,9));
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto result=engine->processTI2CanonicalProgramFX(entry,*plan,0,r,read,code,authentic,*writes,&stack,0x13579,1);
  allocation_probe::trackAllocations=false;
  assert(result&&!allocation_probe::allocations&&writes->latest(0x73002)==0x11000&&writes->latest(7)==9);
  assert(writes->latest(0x1f4f)==0x200000&&r.r[5]==(entry==f::Entry::controlE04?0xe1eu:0xe85u));
  // A missing cost word occurs after the native graph writes its output.
  // The complete prefix, graph, return and incoming pending store roll back.
  const auto late=[&](f::Space area,unsigned at)->std::optional<int>{return area==f::Space::x&&at==0x548de?std::nullopt:read(area,at);};
  r=input;writes->clear();assert(writes->stage(7,9));
  assert(engine->processTI2CanonicalProgramFX(entry,*plan,0,r,late,code,authentic,*writes,&stack,0,1).status==f::Status::missingWord);
  assert(same(r,input)&&writes->size()==1&&writes->latest(7)==9);
  memory[0x2012000+spec->words-2]^=1;
  assert(engine->processTI2CanonicalProgramFX(entry,*plan,0,r,read,code,authentic,*writes,&stack,0,1).status==f::Status::unsupportedGraph);
  assert(same(r,input)&&writes->size()==1);memory[0x2012000+spec->words-2]^=1;
  auto stale=*plan;stale.identity=7;assert(engine->processTI2CanonicalProgramFX(entry,stale,0,r,read,code,authentic,*writes,&stack,0,1).status==f::Status::invalidSequence);
  assert(same(r,input)&&writes->size()==1);
  assert(engine->processTI2CanonicalProgramFX(entry,*plan,0,r,read,code,authentic,*writes,nullptr,0,1).status==f::Status::invalidInput);
  assert(engine->processTI2CanonicalProgramFX(entry,*plan,0,r,read,code,authentic,*writes,&stack,std::nullopt,1).status==f::Status::invalidInput);
  assert(engine->processTI2CanonicalProgramFX(entry,*plan,0x400,r,read,code,authentic,*writes,&stack,0,1).status==f::Status::invalidInput);
  dsp_lab::runtime::FixedWriteJournal<int,unsigned,8> small;assert(small.stage(7,9));
  assert(engine->processTI2CanonicalProgramFX(entry,*plan,0,r,read,code,authentic,small,&stack,0,1).status==f::Status::capacity&&same(r,input)&&small.size()==1);
  auto empty=*plan;const unsigned graph=entry==f::Entry::controlE04?0:2;
  auto& manifest=empty.graphs[graph];manifest.nodes[0]=manifest.nodes[1];manifest.nodeCount=1;
  const unsigned root=graph==0?0x1f64:0x1f6a;
  const auto savedRoot=memory[root];memory[root]=int(manifest.nodes[0].record);memory[root+1]=2;writes->clear();
  assert(engine->processTI2CanonicalProgramFX(entry,empty,0,r,read,code,authentic,*writes,&stack,0,1)&&!writes->latest(0x73002));
  memory[root]=savedRoot;memory[root+1]=6;
 }
 // E65's actual selected special owner bypasses its threaded audio graph.
 memory[0x53c5d]=0x72040;memory[0x1f50]=0x71000;memory[0x1f51]=0x71010;
 memory[0x1f3c]=3;memory[0x1f49]=9;memory[0x1f48]=13;memory[0x1f3e]=0;
 memory[0x55247]=0x74000;memory[0x54139]=0;memory[0x1000028]=4;
 memory[0x4f002]=4;memory[0x4f006]=1;
 for(unsigned i=0;i<32;++i)memory[0x71000+i]=int(i+1);
 auto special=input;writes->clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto selected=engine->processTI2CanonicalProgramFX(f::Entry::audioE65,*plan,0,special,read,code,authentic,*writes,&stack,0x13579,1);
 allocation_probe::trackAllocations=false;
 assert(selected&&!allocation_probe::allocations&&writes->latest(0x1f57)==0x18000&&writes->latest(0x1f49)==5&&!writes->latest(0x73002));
 assert(writes->latest(0x74004)==1&&writes->latest(0x74024)==2&&writes->latest(0x71000)==0);
 std::cout<<"PASS native E04/E65 supervisor prefix/geometry/compiled FX/return and special audio dispatch, forwarded actual input, late and epoch rollback, mode/stack/capacity admission and zero allocations\n";
}

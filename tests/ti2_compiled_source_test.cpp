#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace s=virion::ti2::compiled_source;namespace c=virion::ti2::canonical_wave;namespace d=virion::ti2::descriptor_compiler;
struct Memory {
 std::array<int,0xc0000> x{};std::array<int,0x20000> y{};unsigned blocked=0xffffffffu;
 std::optional<int> read(s::Space bank,unsigned at)const noexcept{if(at>=x.size()||virion::ti2::wave_cache::key(bank,at)==blocked)return {};return bank==s::Space::y&&at<y.size()?y[at]:x[at];}
 void apply(const s::Journal& writes){for(std::size_t i=0;i<writes.size();++i){const auto& e=*writes.at(i);const unsigned at=e.address&0xffffffu;(e.address>>24?y[at]:x[at])=e.value;}}
};
static d::Emission manifest(unsigned input=0xc00,unsigned output=0xe00){d::Emission e;e.sourceCount=1;e.nodeCount=1;e.sources[0]={0,0x567d3,0x71001,0x70000,0x70003,0,1,d::noSource,true};e.nodes[0]={0x56792,0x5678c,0x70000,0x70001,2,0,0x56798,true,false};(void)input;(void)output;return e;}
int main(){auto m=std::make_unique<Memory>();auto writes=std::make_unique<s::Journal>();auto saved=std::make_unique<s::Journal>();const auto read=[&](s::Space bank,unsigned at)noexcept{return m->read(bank,at);};
 auto e=std::make_unique<d::Emission>(manifest());m->x[0x70000]=0x56798;m->x[0x70001]=0xc00;m->x[0x70002]=0xe00;m->y[0x16]=1;m->y[0x22]=64;m->y[0x25]=32;m->y[0x27]=7;
 for(unsigned i=0;i<80;++i){m->y[0xc00+i]=int(i)*15739-100000;m->x[0xc00+i]=int(i)*1713+900000;m->x[0xe00+i]=123;}
 const auto beforeX=m->x;const auto beforeY=m->y;s::Result result;result.model=77;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(s::process(*e,0,read,*writes,result)==s::Status::applied);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&m->x==beforeX&&m->y==beforeY&&result.model==0&&result.output==0xe00&&result.frames==64&&result.offset==7);
 for(unsigned i=0;i<64;++i)assert(writes->latest(0xe00+7+i)==m->y[0xc00+7+i]);
 *saved=*writes;const auto oldResult=result;m->blocked=virion::ti2::wave_cache::key(s::Space::y,0xc00+7+65);
 assert(s::process(*e,0,read,*writes,result)==s::Status::missingWord&&writes->size()==saved->size()&&result.output==oldResult.output&&m->x==beforeX&&m->y==beforeY);m->blocked=0xffffffffu;
 auto bad=*e;bad.nodes[0].runtime=0x56799;assert(s::process(bad,0,read,*writes,result)==s::Status::invalidInput&&writes->size()==saved->size());bad=*e;bad.nodes[0].constructor=0;assert(s::process(bad,0,read,*writes,result)==s::Status::invalidInput);bad=*e;bad.nodes[0].constructor=0x54dfe;bad.nodes[0].count=41;assert(s::process(bad,0,read,*writes,result)==s::Status::invalidInput);bad=*e;bad.sources[0].nodeCount=1025;assert(s::process(bad,0,read,*writes,result)==s::Status::invalidInput);
 writes->clear();for(unsigned i=0;i<s::Journal::capacity();++i)assert(writes->stage(0x111,int(i)));assert(s::process(*e,0,read,*writes,result)==s::Status::capacity&&writes->size()==s::Journal::capacity());
 // Genuine bank alias contract: external Y/X share one physical payload. The
 // original copy's two-word lookahead is observed when output follows input.
 writes->clear();m->x[0x70001]=0x80000;m->x[0x70002]=0x80001;for(unsigned i=0;i<80;++i)m->x[0x80000+i]=int(i)*911;const auto external=m->x;
 assert(s::process(*e,0,read,*writes,result)==s::Status::applied);for(unsigned i=0;i<64;++i)assert(writes->latest(0x80001+7+i)==external[0x80000+7+i]);
 // Engine endpoints admit only active native voice generations and the Engine
 // instance that bound the actual compiler manifest. They allocate nothing.
 auto engine=std::make_unique<virion::Engine>();engine->prepare(48000);engine->noteOn(60,100);unsigned voice=0;while(voice<virion::Engine::voiceCount&&!engine->ti2WordVoiceGeneration(voice))++voice;assert(voice<virion::Engine::voiceCount);
 auto owner=std::make_unique<s::Owner>();assert(engine->bindTI2CompiledSource(voice,0,*e,0,*owner));auto worker=std::make_unique<virion::Engine>(*engine);writes->clear();assert(worker->processTI2CompiledSource(voice,0,*owner,read,*writes,result)==s::Status::ownerMismatch&&writes->size()==0);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(engine->processTI2CompiledSource(voice,0,*owner,read,*writes,result)==s::Status::applied);allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 auto ownerCopy=std::make_unique<s::Owner>(*owner);owner->invalidate();assert(engine->processTI2CompiledSource(voice,0,*owner,read,*writes,result)==s::Status::ownerMismatch);writes->clear();assert(engine->processTI2CompiledSource(voice,0,*ownerCopy,read,*writes,result)==s::Status::applied);engine->panic();assert(engine->processTI2CompiledSource(voice,0,*ownerCopy,read,*writes,result)==s::Status::ownerMismatch);
 engine->noteOn(60,100);assert(engine->processTI2CompiledSource(voice,0,*ownerCopy,read,*writes,result)==s::Status::ownerMismatch);assert(engine->bindTI2CompiledSource(voice,0,*e,0,*ownerCopy));
 *engine=*worker;assert(engine->processTI2CompiledSource(voice,0,*ownerCopy,read,*writes,result)==s::Status::ownerMismatch);assert(engine->bindTI2CompiledSource(voice,0,*e,0,*ownerCopy));engine->resetVoiceAssignment();engine->noteOn(60,100);assert(engine->processTI2CompiledSource(voice,0,*ownerCopy,read,*writes,result)==s::Status::ownerMismatch);
 // Pending scale0 consumes real words; absent interpolation/prefetch words
 // reject atomically rather than becoming a fabricated successful zero visit.
 writes->clear();m->y[0x22]=64;m->y[0x25]=32;m->y[0x26]=31;m->y[0x27]=0;m->y[0x17]=0x7fffff;m->y[0x34]=0;m->y[0x35]=0x5fb96;m->y[0x37]=0;m->y[0x38]=0x8000;m->y[0x39]=0;m->x[0x5fb96]=234567;m->x[0x5fb97]=-765432;
 assert(c::render(read,*writes,0x1000,0x1400)==c::Status::applied);for(unsigned i=0;i<64;++i)assert(writes->latest(0x1400+i)==234567);*saved=*writes;m->blocked=0x5fb97;assert(c::render(read,*writes,0x1000,0x1400)==c::Status::missingWord&&writes->size()==saved->size());m->blocked=0xffffffffu;
 writes->clear();m->y[0x37]=0x400000;m->y[0x39]=1;m->blocked=0x1000+66;assert(c::render(read,*writes,0x1000,0x1400)==c::Status::missingWord&&writes->size()==0);
 std::cout<<"PASS synthetic compiled-source contract: bank/overlap/pending reads, atomic rollback/capacity, value/copy/generation ownership, Engine hooks, zero processing allocations\n";
}

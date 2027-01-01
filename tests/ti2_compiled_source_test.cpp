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

static void checkLiveRecords() {
 constexpr unsigned master=0x74000,live=0x70000;
 constexpr s::LiveRecords records{master,live,19};
 auto memory=std::make_unique<Memory>();
 auto writes=std::make_unique<s::Journal>();
 auto emission=std::make_unique<d::Emission>();
 auto& x=memory->x;
 auto& y=memory->y;
 emission->sourceCount=2;
 emission->nodeCount=6;
 emission->sources[0]={0,0x567d3,0x71001,master+2,master+15,0,4,d::noSource,true};
 emission->sources[1]={0,0x567d3,0x7100f,master+15,master+18,4,1,d::noSource,true};
 emission->nodes[0]={0x56792,0x5678c,master+2,master+3,2,0,0x56798,true,false};
 emission->nodes[1]={0x54e05,0x54dfe,master+5,master+6,3,0,0x54e0b,true,false};
 emission->nodes[2]={0x5b8a5,0x5b89f,master+9,master+10,2,0,0x5b8ab,true,false};
 emission->nodes[3]={0x5b8a5,0x5b89f,master+12,master+13,2,0,0x5b8ab,true,false};
 emission->nodes[4]={0x56792,0x5678c,master+15,master+16,2,1,0x56798,true,false};
 emission->nodes[5]={0x5641b,0x56e19,master+18,master+19,0,d::noSource,0x56421,true,false};

 // Two sources share an entry PC. Their live control pointers and history
 // are authoritative, with a work-node prefix preceding the invocation.
 constexpr std::array<int,19> masterWords{{0x563dd,0,0x56798,0xc00,0xe00,
   0x54e0b,0x60000,99,4,0x5b8ab,0x60001,0x60003,0x5b8ab,0x60002,0x60004,
   0x56798,0xc40,0xe40,0x56421}};
 for(unsigned i=0;i<masterWords.size();++i)x[master+i]=x[live+i]=masterWords[i];
 x[live+7]=57;
 x[0x60000]=-57;
 x[0x60001]=666;
 x[0x60002]=-777;
 y[0x16]=1;
 y[0x22]=4;
 y[0x25]=2;
 y[0x27]=1;
 for(unsigned i=0;i<8;++i){y[0xc00+i]=100+int(i);y[0xc40+i]=-100-int(i);}

 unsigned masterReads=0;
 const auto read=[&](s::Space bank,unsigned at)noexcept {
  if(bank==s::Space::x&&at>=master&&at<master+records.words)++masterReads;
  return memory->read(bank,at);
 };
 s::Result result;
 allocation_probe::allocations=0;
 allocation_probe::trackAllocations=true;
 assert(s::processLive(*emission,records,0x56798,live+3,read,*writes,result)==s::Status::applied);
 allocation_probe::trackAllocations=false;
 assert(allocation_probe::allocations==0&&masterReads==0);
 assert(result.model==0&&result.source==0&&result.nodes==3&&result.output==0xe00);
 assert(result.successorRecord==live+15&&result.r3==live+16&&result.r5==0x56798);
 assert(writes->latest(live+7)==-57&&!writes->latest(master+7)&&!writes->latest(0x60003));
 assert(writes->latest(0x60004)==-777);
 for(unsigned i=1;i<=4;++i)assert(writes->latest(0xe00+i)==y[0xc00+i]);

 // Incoming pending history is forwarded, and the two embedded addresses
 // are unchanged by the work record relocation. A later call with the same
 // PC follows the cursor to source index 1 and its non-source successor.
 assert(writes->stage(live+7,88));
 assert(s::processLive(*emission,0,records,0x56798,live+3,read,*writes,result)==s::Status::applied);
 assert(result.nodes==4&&writes->latest(0x60003)==666);
 assert(s::processLive(*emission,records,result.r5,result.r3,read,*writes,result)==s::Status::applied);
 assert(result.source==1&&result.nodes==1&&result.output==0xe40);
 assert(result.successorRecord==live+18&&result.r3==live+19&&result.r5==0x56421);
 for(unsigned i=1;i<=4;++i)assert(writes->latest(0xe40+i)==y[0xc40+i]);

 // Branching directly to the authenticated successor is a valid local exit.
 // Test receives the real successor cursor but never executes that node here.
 assert(writes->stage(live+7,57)&&writes->stage(live+8,7));
 assert(s::processLive(*emission,records,0x56798,live+3,read,*writes,result)==s::Status::applied);
 assert(result.nodes==2&&result.successorRecord==live+15&&result.r3==live+16);

 auto saved=std::make_unique<s::Journal>(*writes);
 const auto savedResult=result;
 const auto unchanged=[&] {
  assert(writes->size()==saved->size());
  for(std::size_t i=0;i<saved->size();++i){
   assert(writes->at(i)->address==saved->at(i)->address);
   assert(writes->at(i)->value==saved->at(i)->value);
  }
  assert(result.source==savedResult.source&&result.nodes==savedResult.nodes&&result.output==savedResult.output);
  assert(result.successorRecord==savedResult.successorRecord&&result.r3==savedResult.r3&&result.r5==savedResult.r5);
 };
 const auto invoke=[&] {return s::processLive(*emission,records,0x56798,live+3,read,*writes,result);};
 assert(s::processLive(*emission,records,0x563dd,live+1,read,*writes,result)==s::Status::noInvocation);unchanged();
 assert(s::processLive(*emission,records,0x54e0b,live+6,read,*writes,result)==s::Status::invalidInput);unchanged();
 assert(s::processLive(*emission,records,0x56799,live+3,read,*writes,result)==s::Status::invalidInput);unchanged();
 assert(s::processLive(*emission,1,records,0x56798,live+3,read,*writes,result)==s::Status::invalidInput);unchanged();
 assert(s::processLive(*emission,{master,0xbffffu,19},0x56798,0xc0000,read,*writes,result)==s::Status::invalidInput);unchanged();
 assert(s::processLive(*emission,{master,live,15},0x56798,live+3,read,*writes,result)==s::Status::invalidInput);unchanged();

 const auto validNode=emission->nodes[3];
 ++emission->nodes[3].record;
 assert(invoke()==s::Status::invalidInput);unchanged();
 emission->nodes[3]=validNode;
 emission->nodes[3].source=1;
 assert(invoke()==s::Status::unsupportedNode);unchanged();
 emission->nodes[3]=validNode;

 x[live+5]=0x54e0c;
 assert(invoke()==s::Status::invalidInput);unchanged();
 x[live+5]=0x54e0b;
 memory->blocked=live+15;
 allocation_probe::allocations=0;
 allocation_probe::trackAllocations=true;
 assert(invoke()==s::Status::missingWord);
 allocation_probe::trackAllocations=false;
 assert(allocation_probe::allocations==0);unchanged();
 memory->blocked=0xffffffffu;
 x[live+15]=0x56421;
 assert(invoke()==s::Status::invalidInput);unchanged();
 x[live+15]=0x56798;

 // A live fixup into the middle of an argument record cannot dispatch.
 assert(writes->stage(live+7,57)&&writes->stage(live+8,2));
 *saved=*writes;
 assert(invoke()==s::Status::invalidInput);unchanged();
 assert(masterReads==0&&x[master+7]==99&&x[live+7]==57);
}

int main(){auto m=std::make_unique<Memory>();auto writes=std::make_unique<s::Journal>();auto saved=std::make_unique<s::Journal>();const auto read=[&](s::Space bank,unsigned at)noexcept{return m->read(bank,at);};
 checkLiveRecords();
 auto e=std::make_unique<d::Emission>(manifest());m->x[0x70000]=0x56798;m->x[0x70001]=0xc00;m->x[0x70002]=0xe00;m->y[0x16]=1;m->y[0x22]=64;m->y[0x25]=32;m->y[0x27]=7;
 for(unsigned i=0;i<80;++i){m->y[0xc00+i]=int(i)*15739-100000;m->x[0xc00+i]=int(i)*1713+900000;m->x[0xe00+i]=123;}
 const auto beforeX=m->x;const auto beforeY=m->y;s::Result result;result.model=77;result.n3=0x21;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(s::process(*e,0,read,*writes,result)==s::Status::applied);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&m->x==beforeX&&m->y==beforeY&&result.model==0&&result.output==0xe00&&result.frames==64&&result.offset==7);
 assert(!result.n3);
 for(unsigned i=0;i<64;++i)assert(writes->latest(0xe00+7+i)==m->y[0xc00+7+i]);
 *saved=*writes;result.n3=0x21;const auto oldResult=result;m->blocked=virion::ti2::wave_cache::key(s::Space::y,0xc00+7+65);
 assert(s::process(*e,0,read,*writes,result)==s::Status::missingWord&&writes->size()==saved->size()&&result.output==oldResult.output&&result.n3==oldResult.n3&&m->x==beforeX&&m->y==beforeY);m->blocked=0xffffffffu;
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
 writes->clear();
 const auto programCode=[](unsigned at)->std::optional<int>{
  if(at==0x58059||at==0x1444||at==0x74044)return 0x057415;
  return {};
 };
 const s::HyperSawProgramState<decltype(programCode)> program{programCode};
 d::EmittedNode event;
 event.constructor=0x57ffb;event.descriptor=0x5800f;event.runtime=0x1400;
 assert(program(event,false,*writes)==s::Status::applied&&writes->latest(0x2001444)==0x051415);
 assert(program(event,true,*writes)==s::Status::applied&&writes->latest(0x2001444)==0x057415);
 assert(writes->stage(0x2001444,0x005555));
 assert(program(event,false,*writes)==s::Status::invalidInput&&writes->size()==3);
 event.runtime=0x74000;
 assert(program(event,false,*writes)==s::Status::applied&&writes->latest(0x74044)==0x051415);
 event.runtime=0x1500;
 assert(program(event,false,*writes)==s::Status::missingWord&&writes->size()==4);
 std::cout<<"PASS compiled-source contracts, retained records, rollback, engine ownership and HyperSaw branch publication with external aliasing\n";
}

#include "virion/ti2_canonical_cache_service.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace c=virion::ti2::wave_cache;namespace s=virion::ti2::canonical_cache_service;namespace event=c::service;namespace r=virion::ti2::resource_completion;
int main(int argc,char** argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value&31u))):dsp.writeReg(reg,TReg24(value&0xffffff));if(!ok)throw std::runtime_error("register write");};
 std::vector<int> expectedCode(0x20000);for(unsigned at=0;at<expectedCode.size();++at)expectedCode[at]=get(MemArea_P,at);
 const auto fixtureCode=[&](unsigned at,unsigned value){if(at>=expectedCode.size())throw std::runtime_error("fixture P address");dsp.memWriteP(at,value);expectedCode[at]=int(dsp_lab::sign_extend(value&0xffffffu,24));};
 const auto reg=[&](EReg rr){TReg24 value;dsp.readReg(rr,value);return unsigned(value.var);};
 const auto accumulator=[&](){TReg8 a2;dsp.readReg(Reg_A2,a2);return dsp_lab::sign_extend((std::uint64_t(a2.var)<<48)|(std::uint64_t(reg(Reg_A1))<<24)|reg(Reg_A0),56);};
 const auto setA=[&](std::int64_t a){wr(Reg_A0,unsigned(a));wr(Reg_A1,unsigned(std::uint64_t(a)>>24));dsp.writeReg(Reg_A2,TReg8(unsigned(std::uint64_t(a)>>48)&255));};
 const auto regs=[&](){virion::ti2::canonical_registers::State v;v.a=accumulator();TReg56 b;dsp.readReg(Reg_B,b);v.b=dsp_lab::sign_extend(b.var,56);for(unsigned i=0;i<8;++i){v.r[i]=reg(EReg(Reg_R0+i));v.n[i]=reg(EReg(Reg_N0+i));v.m[i]=reg(EReg(Reg_M0+i));}v.x0=c::Word(dsp_lab::sign_extend(reg(Reg_X0),24));v.x1=c::Word(dsp_lab::sign_extend(reg(Reg_X1),24));v.y0=c::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));v.y1=c::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));return v;};
 const auto run=[&](unsigned first,unsigned second=0,unsigned limit=4000000){for(unsigned n=0;n<limit;++n){const auto pc=unsigned(dsp.getPC().var);if(pc==first||(second&&pc==second))return pc;dsp.execInterpreter();}std::cerr<<"timeout pc="<<std::hex<<dsp.getPC().var<<" first="<<first<<" second="<<second<<'\n';throw std::runtime_error("original timeout");};
 const auto start=[&](unsigned entry){fixtureCode(0x1e00,0x0bf080);fixtureCode(0x1e01,entry);dsp.setPC(0x1e00);};
 auto scratch=std::make_unique<s::Scratch>();auto result=std::make_unique<s::Result>();auto action=std::make_unique<c::Plan>();
 std::vector<int> x(0xc0000),y(0x20000);const unsigned heapBase=0x90000,heapWords=0x20000;
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at)y[at]=get(MemArea_Y,at);};snapshot();
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{if(at>=x.size())return {};return (space==c::Space::y&&at<0x20000?y:x)[at];};
 std::uint64_t nativePrefixes=0;
 const auto nativeStep=[&](const r::State& manager,const s::Cursor& cursor){const unsigned observedR7=reg(Reg_R7);allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=s::step(read,manager,cursor,observedR7,*scratch,*result);allocation_probe::trackAllocations=false;if(allocation_probe::allocations)throw std::runtime_error("native cache allocation");++nativePrefixes;return status;};
 const auto both=[&](c::Space space,unsigned at,int value){put(space==c::Space::x?MemArea_X:MemArea_Y,at,value);(space==c::Space::y&&at<0x20000?y:x)[at]=value;};
 const auto commit=[&](const c::Writes& writes){for(unsigned i=0;i<writes.size();++i){const auto* w=writes.at(i);(w->address&0x1000000?y:x)[w->address&0xffffff]=w->value;}};
 const auto publish=[&](const r::State& m){const auto& f=m.free;x[0x53981]=f.sentinelStart;x[0x53982]=f.sentinelSize;x[0x53b03]=int(f.base);x[0x53b04]=int(f.end);x[0x53b05]=int(f.limit);x[0x53b06]=f.total;x[0x53b07]=int(m.savedR3_53B07);x[0x53b0d]=int(m.savedChain53B0D);for(unsigned i=0;i<192;++i){x[f.base+2*i]=int(f.entries[i].first);x[f.base+2*i+1]=f.entries[i].size;}};
 std::uint64_t checks=0;unsigned budgetCases=0,ageRows=0,irqs=0,cpuServices=0,frames=0,invocations=0,sources=0,pauses=0;
 const auto equal=[&](const char* stage,unsigned n,unsigned at,int wanted,int actual){++checks;if(wanted!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<std::dec<<" native="<<wanted<<" original="<<actual<<'\n';throw std::runtime_error("mismatch");}};
 const auto compare=[&](const char* stage,unsigned n,bool heap){
  (void)heap;
  for(unsigned at=0;at<x.size();++at)equal(stage,n,at,x[at],get(MemArea_X,at));
  for(unsigned at=0;at<y.size();++at){equal(stage,n,0x1000000|at,y[at],get(MemArea_Y,at));equal(stage,n,0x2000000|at,expectedCode[at],get(MemArea_P,at));}
 };
 const auto compareRegisters=[&](const s::Registers& wanted,const char* stage,unsigned n){const auto actual=regs();for(unsigned i=0;i<8;++i){equal(stage,n,i,int(wanted.r[i]),int(actual.r[i]));equal(stage,n,8+i,int(wanted.n[i]),int(actual.n[i]));equal(stage,n,16+i,int(wanted.m[i]),int(actual.m[i]));}for(unsigned i=0;i<4;++i){const std::array<int,4> a{{wanted.x0,wanted.x1,wanted.y0,wanted.y1}},b{{actual.x0,actual.x1,actual.y0,actual.y1}};equal(stage,n,24+i,a[i],b[i]);}checks+=2;if(wanted.a!=actual.a||wanted.b!=actual.b){std::cerr<<stage<<" case="<<n<<" A="<<std::hex<<wanted.a<<"/"<<actual.a<<" B="<<wanted.b<<"/"<<actual.b<<'\n';throw std::runtime_error("full accumulator mismatch");}};
 const auto compareBoundary=[&](const s::Cursor& cursor,const char* stage,unsigned n){compareRegisters(cursor.registers,stage,n);const unsigned depth=cursor.phase==s::Phase::done?0u:cursor.phase==s::Phase::ageRow?2u:1u;TReg5 sc;if(!dsp.readReg(Reg_SC,sc))throw std::runtime_error("SC read");equal(stage,n,30,depth,reg(Reg_SP));equal(stage,n,31,depth,unsigned(sc.var));equal(stage,n,32,0x12345,reg(Reg_LA));equal(stage,n,33,7,reg(Reg_LC));};
 std::mt19937 rng(900090);const auto word=[&](){return int(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 const auto reset=[&](){px.getDMA().setDCR(0,0);wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);for(unsigned i=0;i<8;++i){wr(EReg(Reg_M0+i),0xffffff);wr(EReg(Reg_N0+i),0);wr(EReg(Reg_R0+i),0);}wr(Reg_R3,0x71234);setA(0);};
 const auto cleanup=[&](){px.getDMA().setDCR(0,0);dsp.fastForward(0x10000,0x10000);px.getDMA().exec();const auto p=memory.get(MemArea_P,0x18),q=memory.get(MemArea_P,0x19);fixtureCode(0x18,0);fixtureCode(0x19,0);for(unsigned at=0x1e10;at<0x1e60;++at)fixtureCode(at,0);for(unsigned i=0;i<8&&dsp.hasPendingInterrupt(0x18);++i){reset();wr(Reg_SR,0);dsp.setPC(0x1e10);run(0x1e60);}fixtureCode(0x18,p);fixtureCode(0x19,q);if(dsp.hasPendingInterrupt(0x18))throw std::runtime_error("stale DMA");};
 const auto manager=[&](){r::State m;m.configured=true;m.heap={x.data()+heapBase,heapBase,heapWords};m.free.base=0x53983;m.free.end=0x53985;m.free.limit=0x53b03;m.free.total=0x10000;m.free.entries[0]={heapBase+0x10000,0x10000};m.originalR3=0x71234;m.savedR3_53B07=0x75678;m.savedChain53B0D=0x7abcd;return m;};
 const auto install=[&](r::State& m){cleanup();reset();publish(m);for(unsigned at=0x53981;at<=0x53b0d;++at)put(MemArea_X,at,x[at]);for(unsigned i=0;i<4;++i)both(c::Space::x,0x53b09+i,0);both(c::Space::y,0x4d,m.sourceY4D);both(c::Space::y,0x4c,-1);both(c::Space::y,0x16,1);for(unsigned i=0;i<heapWords;++i)both(c::Space::x,heapBase+i,word());for(unsigned at=0x200;at<0xa00;++at){both(c::Space::x,at,word());both(c::Space::y,at,word());}for(unsigned at=0x5fb99;at<=0x5fbaa;++at)both(c::Space::y,at,0);for(unsigned i=0;i<100;++i)both(c::Space::x,0x5ff2c+2*i,0);both(c::Space::y,0x5fbd1,1);both(c::Space::y,0x55247,0x4a000);both(c::Space::x,0x5524a,0);both(c::Space::x,0x55249,0);wr(Reg_R7,0x4a800);snapshot();};
 const auto compareDma=[&](const r::State& m,const char* stage,unsigned n){equal(stage,n,0xffffef,int(m.dma.source),int(px.getDMA().getDSR(0)));equal(stage,n,0xffffee,int(m.dma.destination),int(px.getDMA().getDDR(0)));equal(stage,n,0xffffed,m.dma.counter,int(px.getDMA().getDCO(0)));equal(stage,n,0xffffec,int(m.dma.control&0x7fffffu),int(px.getDMA().getDCR(0)&0x7fffffu));if(m.dma.pendingBlock&&!(px.getDMA().getDCR(0)&0x800000)&&!dsp.hasPendingInterrupt(0x18))throw std::runtime_error("cleared DMA without real pending event");};
 const auto complete=[&](r::State& m,event::Transfer transfer,unsigned n){
  const auto savedPC=unsigned(dsp.getPC().var);dsp.fastForward(0x10000,0x10000);px.getDMA().exec();if(!dsp.hasPendingInterrupt(0x18)||px.getDMA().getDCR(0)&0x800000)throw std::runtime_error("missing genuine event");
  // Idle at a controlled published prefix while the actual pending DMA IRQ
  // enters. No cache-loop instruction is speculatively run by this fixture.
  for(unsigned at=0x1e80;at<0x1ea0;++at)fixtureCode(at,0);dsp.setPC(0x1e80);wr(Reg_SR,reg(Reg_SR)&~0x300u);
  for(unsigned i=0;unsigned(dsp.getPC().var)!=0xdb5&&unsigned(dsp.getPC().var)!=0xdb7;++i){if(i==1000)throw std::runtime_error("IRQ entry timeout");dsp.execInterpreter();}
  event::DmaEvent event;event.token=transfer.token;event.vector=0x18;event.source=px.getDMA().getDSR(0);event.destination=px.getDMA().getDDR(0);event.counter=int(px.getDMA().getDCO(0));event.control=px.getDMA().getDCR(0);event.context={reg(Reg_R6),reg(Reg_M6),accumulator()};
  if(event::completeDma(read,m,transfer,event,*action)!=event::Status::applied)throw std::runtime_error("native IRQ admission");commit(action->writes);m=action->manager;publish(m);
  bool entered=false;for(unsigned i=0;i<1000;++i){const auto before=unsigned(dsp.getPC().var);dsp.execInterpreter();if(before==0xddd){entered=true;break;}if(i==999)throw std::runtime_error("IRQ timeout");}dsp.setPC(savedPC);
  if(!entered)throw std::runtime_error("IRQ missing");compare("IRQ",n,true);compareDma(m,"IRQdma",n);++irqs;
 };
 const auto cpuService=[&](r::State& m,unsigned n){const auto boundary=unsigned(dsp.getPC().var);if(event::serviceCompleted(read,m,*action)!=event::Status::applied)throw std::runtime_error("native CPU admission");commit(action->writes);m=action->manager;publish(m);fixtureCode(0x1e10,0x0bf080);fixtureCode(0x1e11,0x53c24);dsp.setPC(0x1e10);run(0x1e12);dsp.setPC(boundary);compare("CPU",n,true);++cpuServices;};
 for(unsigned n=0;n<1024;++n){auto m=manager();install(m);const unsigned distance=std::array<unsigned,8>{{0,7,8,3576,3583,3584,3592,8191}}[n%8];both(c::Space::x,0x55249,n%4==0?0x700001:n%4==1?-1:0);wr(Reg_R7,0x4a800+distance);both(c::Space::y,0x5fba9,0);both(c::Space::y,0x5fba8,word());auto cursor=*s::begin(regs(),0x300);cursor.phase=n%2?s::Phase::entryBudget:s::Phase::frameBudget;
  if(nativeStep(m,cursor)!=s::Status::applied)throw std::runtime_error("budget admission");commit(result->plan.writes);m=result->plan.manager;publish(m);start(n%2?0x5fbac:0x5fbbd);if(n%2)run(0x1e02);else run(result->cursor.phase==s::Phase::frame?0x5fca2:0x5fbc2);compare("budget",n,false);compareBoundary(result->cursor,"budgetRegisters",n);++budgetCases;
 }
 for(unsigned n=0;n<32;++n){auto m=manager();m.sourceY4D=word();install(m);for(unsigned i=0;i<8;++i){const unsigned at=heapBase+4096*i;both(c::Space::x,0x5ff2c+2*i,int(at));both(c::Space::x,at,2);both(c::Space::x,at+1,4096);}both(c::Space::y,0x5fba9,0);
  auto cursor=*s::begin(regs(),0x300);start(0x5fbab);unsigned steps=0;std::optional<event::Transfer> transfer;
  while(cursor.phase!=s::Phase::done){if(++steps>200)throw std::runtime_error("age steps");const auto before=cursor;const auto old=m;
   if(nativeStep(m,cursor)!=s::Status::applied)throw std::runtime_error("age native");commit(result->plan.writes);m=result->plan.manager;publish(m);cursor=result->cursor;
   if(before.phase==s::Phase::ageBegin)run(0x5fbde);
   else if(before.phase==s::Phase::ageRow){dsp.execInterpreter();run(cursor.phase==s::Phase::entryBudget?0x5fbac:0x5fbde);++ageRows;}
   else if(before.phase==s::Phase::entryBudget)run(0x1e02);
   else throw std::runtime_error("unexpected age phase");
   const auto issued=event::issued(old,m);if(issued)transfer=issued;compare("age",n,issued.has_value());compareBoundary(cursor,"ageRegisters",n);
   if(before.phase==s::Phase::ageRow&&unsigned(before.registers.a/0x1000000)<0x5ff2c+14&&((unsigned(before.registers.a/0x1000000)-0x5ff2c)/2)%(1+n%2)==n%2){
    while(m.dma.token()){if(!transfer)throw std::runtime_error("lost transfer");const auto previous=m;complete(m,*transfer,n);transfer=event::issued(previous,m);}compare("ageInterleave",n,true);
   }
  }
  setA(dsp_lab::sign_extend((std::uint64_t(rng())<<24)^rng(),56));wr(Reg_R6,rng()&0xffffff);wr(Reg_M6,std::array<unsigned,5>{{0xffffff,0,63,255,8191}}[n%5]);m.sourceY4D=word();both(c::Space::y,0x4d,m.sourceY4D);
  while(m.dma.token()){if(!transfer)throw std::runtime_error("last transfer");const auto previous=m;complete(m,*transfer,n);transfer=event::issued(previous,m);}cpuService(m,n);compare("ageDone",n,true);
 }

 const auto advanceOriginal=[&](const s::Cursor& before,const s::Cursor& cursor,unsigned& sourceFrames,unsigned& invocationFrames){
    switch(before.phase){
    case s::Phase::ageBegin:run(cursor.phase==s::Phase::ageRow?0x5fbde:0x5fbac);break;
    case s::Phase::ageRow:dsp.execInterpreter();run(cursor.phase==s::Phase::entryBudget?0x5fbac:0x5fbde);++ageRows;break;
    case s::Phase::entryBudget:run(cursor.phase==s::Phase::done?0x1e02:cursor.phase==s::Phase::selectPending?0x5fc2a:0x5fbb8);break;
    case s::Phase::selectPending:run(cursor.phase==s::Phase::done?0x1e02:0x5fc4b);break;
    case s::Phase::savePending:run(0x5fc4d);break;
    case s::Phase::decode:run(0x5fc4f);break;
    case s::Phase::metadata:run(cursor.phase==s::Phase::restoreFailure?0x5fbc5:0x5fbbd);break;
    case s::Phase::frameBudget:run(cursor.phase==s::Phase::frame?0x5fca2:0x5fbc2);break;
    case s::Phase::frame:run(cursor.phase==s::Phase::frameBudget?0x5fca1:0x5fd06);++frames;++sourceFrames;++invocationFrames;break;
    case s::Phase::saveResume:run(0x5fca2);break;
    case s::Phase::restorePause:run(0x1e02);++pauses;break;
    case s::Phase::restoreFinish:run(0x5fd08);break;
    case s::Phase::restoreFailure:run(0x5fbc7);break;
    case s::Phase::releaseFailedSpectrum:run(0x1e02);break;
    case s::Phase::releaseSpectrum:run(0x5fd09);break;
    case s::Phase::clearActive:run(0x5fc2a);break;
    case s::Phase::done:throw std::runtime_error("unreachable phase");
    }
 };
 for(unsigned id=0;id<100;++id){auto m=manager();m.free.total=heapWords;m.free.entries[0]={heapBase,int(heapWords)};install(m);for(unsigned i=0;i<heapWords;++i)both(c::Space::x,heapBase+i,0);both(c::Space::y,0x5fbd1,2);
  both(c::Space::x,0x71000,int(id*65536));c::Lookup request;c::Writes requested;if(c::lookup(int(id*65536),read,requested,request)!=c::Status::applied||request.queued!=(id!=0))throw std::runtime_error("request");commit(requested);wr(Reg_R0,0x71000);start(0x5fc06);run(0x1e02);compare("request",id,false);
  unsigned sourceFrames=0,loops=0;bool finished=false;std::optional<event::Transfer> transfer;
  while(!finished){if(++loops>256)throw std::runtime_error("invocation loop");++invocations;auto cursor=*s::begin(regs(),reg(Reg_SR));start(0x5fbab);unsigned invocationFrames=0;
   while(cursor.phase!=s::Phase::done){const auto before=cursor;const auto old=m;
    if(before.phase==s::Phase::frameBudget&&invocationFrames&&invocationFrames%3==0)wr(Reg_R7,0x4a000+((unsigned(x[0x55247])-0x4a000+0x800+3840)&0x1fff));
    const auto status=nativeStep(m,cursor);if(status!=s::Status::applied){std::cerr<<"service status="<<unsigned(status)<<" phase="<<unsigned(before.phase)<<" id="<<id<<'\n';throw std::runtime_error("full native admission");}
    bool touchedHeap=false;for(unsigned i=0;i<result->plan.writes.size();++i){const auto at=result->plan.writes.at(i)->address;if(at>=heapBase&&at<heapBase+heapWords)touchedHeap=true;}
    commit(result->plan.writes);m=result->plan.manager;publish(m);cursor=result->cursor;
    advanceOriginal(before,cursor,sourceFrames,invocationFrames);
    if(const auto issued=event::issued(old,m))transfer=issued;compare("fullPrefix",id,touchedHeap);compareBoundary(cursor,"fullPrefixRegisters",id);if(m.dma.token())compareDma(m,"fullPrefixDMA",id);
   }
   while(m.dma.token()){if(!transfer)throw std::runtime_error("frame lost DMA");const auto previous=m;complete(m,*transfer,id);transfer=event::issued(previous,m);}
   cpuService(m,id);compare("fullInvocation",id,true);
   if(cursor.completion==s::Completion::idle)finished=true;
   else {virion::ti2::graph_budget::RingMeter meter;meter.peak55249=x[0x55249];auto reader=x[0x55247];if(!meter.advance(reader))throw std::runtime_error("reader advance");x[0x55247]=reader;x[0x55249]=meter.peak55249;start(0x55284);run(0x1e02);wr(Reg_R7,0x4a000+((unsigned(reader)-0x4a000+0x800)&0x1fff));compare("reader",id,false);}
  }
  equal("frames",id,0,int(sourceFrames),id?get(MemArea_X,unsigned(x[0x5ff2b+2*id])+1):0);
  c::Lookup hit;if(c::lookup(int(id*65536),read,requested,hit)!=c::Status::applied||hit.queued||hit.definition!=(id?unsigned(x[0x5ff2c+2*id]):0x5fb87u))throw std::runtime_error("cache hit");commit(requested);wr(Reg_R0,0x71000);start(0x5fc06);run(0x1e02);equal("hitDefinition",id,0,int(hit.definition),int(reg(Reg_R0)));compare("cacheHit",id,true);++sources;
 }
 // Actual checked-null metadata allocation after both successful low
 // allocations. The service must restore/free and return, retaining pending DMA.
 {
  const unsigned id=1;const unsigned source=unsigned(x[0x5ff2b+2*id]);
  const auto exponent=unsigned(x[source]),sourceCount=unsigned(x[source+1]);
  if(exponent>16||!sourceCount)throw std::runtime_error("failure source header");
  const unsigned words=(sourceCount<<exponent)+3;
  auto m=manager();m.free.total=int(0xe00+words);m.free.entries[0]={heapBase,int(0xe00+words)};install(m);
  both(c::Space::y,0x5fbd1,2);both(c::Space::x,0x71000,int(id*65536));
  c::Lookup request;c::Writes requested;if(c::lookup(int(id*65536),read,requested,request)!=c::Status::applied||!request.queued)throw std::runtime_error("failure request");commit(requested);wr(Reg_R0,0x71000);start(0x5fc06);run(0x1e02);
  auto cursor=*s::begin(regs(),reg(Reg_SR));start(0x5fbab);unsigned sourceFrames=0,invocationFrames=0,steps=0;
  while(cursor.phase!=s::Phase::done){if(++steps>32)throw std::runtime_error("failure steps");const auto before=cursor;
   if(nativeStep(m,cursor)!=s::Status::applied)throw std::runtime_error("failure native admission");
   commit(result->plan.writes);m=result->plan.manager;publish(m);cursor=result->cursor;
   advanceOriginal(before,cursor,sourceFrames,invocationFrames);compare("allocationFailure",id,true);compareBoundary(cursor,"allocationFailureRegisters",id);if(m.dma.token())compareDma(m,"allocationFailureDMA",id);
  }
  if(cursor.completion!=s::Completion::allocationFailure||sourceFrames||!m.dma.token())throw std::runtime_error("failure completion");
 }
 std::cout<<"PASS canonical full-register cache service budget_cases="<<budgetCases<<" age_rows="<<ageRows<<" genuine_irqs="<<irqs<<" cpu_services="<<cpuServices<<" sources="<<sources<<" frames="<<frames<<" invocations="<<invocations<<" pauses="<<pauses<<" checked_allocation_failures=1 native_prefixes="<<nativePrefixes<<" native_allocations=0 exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}

#include "virion/ti2_canonical_builder_workspace.hpp"
#include "virion/ti2_wave_cache_service.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace c=virion::ti2::wave_cache;namespace s=virion::ti2::canonical_builder_workspace;namespace event=c::service;namespace r=virion::ti2::resource_completion;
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
 auto scratch=std::make_unique<s::ReleaseScratch>();auto result=std::make_unique<s::ReleaseResult>();auto action=std::make_unique<c::Plan>();
 std::vector<int> x(0xc0000),y(0x20000);const unsigned heapBase=0x90000,heapWords=0x20000;
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at)y[at]=get(MemArea_Y,at);};snapshot();
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{if(at>=x.size())return {};return (space==c::Space::y&&at<0x20000?y:x)[at];};
 std::uint64_t nativePrefixes=0;
 const auto nativeStep=[&](const r::State& manager,const s::ReleaseCursor& cursor){allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=s::releaseStep(read,manager,cursor,*scratch,*result);allocation_probe::trackAllocations=false;if(allocation_probe::allocations)throw std::runtime_error("native cache allocation");++nativePrefixes;return status;};
 const auto both=[&](c::Space space,unsigned at,int value){put(space==c::Space::x?MemArea_X:MemArea_Y,at,value);(space==c::Space::y&&at<0x20000?y:x)[at]=value;};
 const auto commit=[&](const auto& writes){for(unsigned i=0;i<writes.size();++i){const auto* w=writes.at(i);(w->address&0x1000000?y:x)[w->address&0xffffff]=w->value;}};
 const auto publish=[&](const r::State& m){const auto& f=m.free;x[0x53981]=f.sentinelStart;x[0x53982]=f.sentinelSize;x[0x53b03]=int(f.base);x[0x53b04]=int(f.end);x[0x53b05]=int(f.limit);x[0x53b06]=f.total;x[0x53b07]=int(m.savedR3_53B07);x[0x53b0d]=int(m.savedChain53B0D);for(unsigned i=0;i<192;++i){x[f.base+2*i]=int(f.entries[i].first);x[f.base+2*i+1]=f.entries[i].size;}};
 std::uint64_t checks=0;unsigned irqs=0,cpuServices=0;
 const auto equal=[&](const char* stage,unsigned n,unsigned at,int wanted,int actual){++checks;if(wanted!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<std::dec<<" native="<<wanted<<" original="<<actual<<'\n';throw std::runtime_error("mismatch");}};
 const auto compare=[&](const char* stage,unsigned n,bool heap){
  (void)heap;
  for(unsigned at=0;at<x.size();++at)equal(stage,n,at,x[at],get(MemArea_X,at));
  for(unsigned at=0;at<y.size();++at){equal(stage,n,0x1000000|at,y[at],get(MemArea_Y,at));equal(stage,n,0x2000000|at,expectedCode[at],get(MemArea_P,at));}
 };
 const auto compareRegisters=[&](const s::Registers& wanted,const char* stage,unsigned n){const auto actual=regs();for(unsigned i=0;i<8;++i){equal(stage,n,i,int(wanted.r[i]),int(actual.r[i]));equal(stage,n,8+i,int(wanted.n[i]),int(actual.n[i]));equal(stage,n,16+i,int(wanted.m[i]),int(actual.m[i]));}for(unsigned i=0;i<4;++i){const std::array<int,4> a{{wanted.x0,wanted.x1,wanted.y0,wanted.y1}},b{{actual.x0,actual.x1,actual.y0,actual.y1}};equal(stage,n,24+i,a[i],b[i]);}checks+=2;if(wanted.a!=actual.a||wanted.b!=actual.b){std::cerr<<stage<<" case="<<n<<" A="<<std::hex<<wanted.a<<"/"<<actual.a<<" B="<<wanted.b<<"/"<<actual.b<<'\n';throw std::runtime_error("full accumulator mismatch");}};
 const auto compareBoundary=[&](const s::ReleaseCursor& cursor,const char* stage,unsigned n){compareRegisters(cursor.registers,stage,n);const unsigned depth=cursor.phase==s::ReleasePhase::done?0u:1u;TReg5 sc;if(!dsp.readReg(Reg_SC,sc))throw std::runtime_error("SC read");equal(stage,n,30,depth,reg(Reg_SP));equal(stage,n,31,depth,unsigned(sc.var));equal(stage,n,32,0x12345,reg(Reg_LA));equal(stage,n,33,7,reg(Reg_LC));};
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
 const auto cpuService=[&](r::State& m,const s::Registers& actual,unsigned n){
  auto native=actual;virion::ti2::canonical_release::Journal cpu;
  if(virion::ti2::canonical_release::process(virion::ti2::canonical_release::Entry::poll53C24,native,read,cpu)!=virion::ti2::canonical_release::Status::applied)throw std::runtime_error("native CPU register service");
  if(event::serviceCompleted(read,m,*action)!=event::Status::applied)throw std::runtime_error("native CPU resource service");
  // The journal and manager are complementary publications. Free-table
  // totals/cursors live in manager, so comparing only journal writes omits
  // the final reclaimed pool even when the complete action is correct.
  commit(action->writes);m=action->manager;publish(m);
  for(unsigned i=0;i<cpu.size();++i){const auto e=*cpu.at(i);const auto expected=read(c::Space(e.address>>24),e.address&0xffffffu);if(!expected||*expected!=*cpu.latest(e.address)){
   fixtureCode(0x1e10,0x0bf080);fixtureCode(0x1e11,0x53c24);wr(Reg_SR,0x300);dsp.setPC(0x1e10);run(0x1e12);
   std::cerr<<"CPU/resource divergence case="<<n<<" address="<<std::hex<<e.address<<" cpu="<<*cpu.latest(e.address)<<" resource="<<(expected?*expected:0)<<" original="<<get(e.address>>24?MemArea_Y:MemArea_X,e.address&0xffffffu)<<'\n';
   throw std::runtime_error("CPU/resource service disagreement");}}
  fixtureCode(0x1e10,0x0bf080);fixtureCode(0x1e11,0x53c24);wr(Reg_SR,0x300);dsp.setPC(0x1e10);run(0x1e12);compare("CPU",n,true);compareRegisters(native,"CPUregisters",n);++cpuServices;
 };
 unsigned allocatingCalls=0,releaseCalls=0,idleCalls=0;
 for(unsigned n=0;n<24;++n){
  auto m=manager();m.sourceY4D=word()|1;
  if(n%3==0){m.free.end+=2;m.free.entries[0].first=heapBase+0x1000;m.free.entries[1]={heapBase+0x18000,512};m.free.total+=512;}
  install(m);both(c::Space::x,0x550a9,0);const auto beforeTotal=m.free.total;
  auto native=regs();virion::ti2::program_context::Journal initialized;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto initializedStatus=s::process(s::Entry::initialize551CC,native,read,initialized);allocation_probe::trackAllocations=false;
  if(initializedStatus!=s::Status::applied||allocation_probe::allocations)throw std::runtime_error("native initialization");
  commit(initialized);if(virion::ti2::canonical_resources::gatherManager(read,m)!=c::Status::applied)throw std::runtime_error("allocation manager publication");publish(m);
  start(0x551cc);run(0x1e02);compare("initialize",n,true);compareBoundary({native,s::ReleasePhase::done},"initializeRegisters",n);++allocatingCalls;
  s::ReleaseCursor cursor{native,s::ReleasePhase::begin};start(0x55222);std::optional<event::Transfer> transfer;unsigned prefixes=0;
  while(cursor.phase!=s::ReleasePhase::done){
   const auto old=m;if(nativeStep(m,cursor)!=c::Status::applied)throw std::runtime_error("release admission");
   commit(result->plan.writes);m=result->plan.manager;publish(m);cursor=result->cursor;
   const unsigned boundary=cursor.phase==s::ReleasePhase::pool400?0x5522e:cursor.phase==s::ReleasePhase::pool80?0x55234:cursor.phase==s::ReleasePhase::pool200?0x5523a:cursor.phase==s::ReleasePhase::pool128?0x55240:0x1e02;
   run(boundary);compare("release",n,true);compareBoundary(cursor,"releaseRegisters",n);compareDma(m,"releaseDMA",n);
   if(const auto issued=event::issued(old,m))transfer=issued;++prefixes;
   if(cursor.phase!=s::ReleasePhase::done&&(n%3==0||(n%3==1&&prefixes%2==0))){
    while(m.dma.token()){if(!transfer)throw std::runtime_error("lost actual transfer");const auto previous=m;complete(m,*transfer,n);transfer=event::issued(previous,m);wr(Reg_SR,0x300);}
    compareBoundary(cursor,"afterIRQRegisters",n);
   }
  }
  if(prefixes!=5||!m.dma.token())throw std::runtime_error("missing queued CPU return");++releaseCalls;
  s::ReleaseCursor idle{cursor.registers,s::ReleasePhase::begin};const auto priorToken=m.dma.token();
  if(nativeStep(m,idle)!=c::Status::applied||result->cursor.phase!=s::ReleasePhase::done||result->commands.size()||result->plan.writes.size()||result->plan.manager.dma.token()->issue!=priorToken->issue)throw std::runtime_error("idle released an owner");
  start(0x55222);run(0x1e02);cursor=result->cursor;compare("idle",n,true);compareBoundary(cursor,"idleRegisters",n);++idleCalls;
  while(m.dma.token()){if(!transfer)throw std::runtime_error("lost final transfer");const auto previous=m;complete(m,*transfer,n);transfer=event::issued(previous,m);wr(Reg_SR,0x300);}
  compareBoundary(cursor,"returnedIRQRegisters",n);cpuService(m,cursor.registers,n);
  if(m.free.total!=beforeTotal||m.dma.token())throw std::runtime_error("unreclaimed workspace");
 }
 std::cout<<"PASS canonical builder workspace initialization and staged55222 release through genuine DMA IRQs, independent RAM/resource/CPU/register publications allocating_calls="<<allocatingCalls<<" release_calls="<<releaseCalls<<" idle_calls="<<idleCalls<<" genuine_irqs="<<irqs<<" cpu_services="<<cpuServices<<" native_prefixes="<<nativePrefixes<<" native_allocations=0 exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

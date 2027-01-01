#include "virion/engine.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace s=virion::ti2::canonical_wait_epoch;
int main(int argc,char**argv){try{
 auto engine=std::make_unique<virion::Engine>();if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value&31u))):dsp.writeReg(reg,TReg24(value&0xffffffu));if(!ok)throw std::runtime_error("register write");};
 const auto reg=[&](EReg rr){TReg24 value;if(!dsp.readReg(rr,value))throw std::runtime_error("register read");return unsigned(value.var);};
 const auto regs=[&](){s::Registers v;TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);v.a=dsp_lab::sign_extend(a.var,56);v.b=dsp_lab::sign_extend(b.var,56);for(unsigned i=0;i<8;++i){v.r[i]=reg(EReg(Reg_R0+i));v.n[i]=reg(EReg(Reg_N0+i));v.m[i]=reg(EReg(Reg_M0+i));}v.x0=s::Word(dsp_lab::sign_extend(reg(Reg_X0),24));v.x1=s::Word(dsp_lab::sign_extend(reg(Reg_X1),24));v.y0=s::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));v.y1=s::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));return v;};
 std::vector<int>x(0xc0000),y(0x20000),p(0x20000);auto writes=std::make_unique<virion::ti2::program_context::Journal>();
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at){y[at]=get(MemArea_Y,at);p[at]=get(MemArea_P,at);}};
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(area==s::Space::x&&at==0xffffb3)return int(dsp_lab::sign_extend(px.getEsai().readStatusRegister(),24));if(at>=x.size())return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 std::mt19937 rng(552175);const auto word=[&](){return int(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0;unsigned boundaries=0,polls=0,wraps=0,mainTails=0,clearedTails=0;std::array<unsigned,9> phases{};
 const auto equal=[&](const char* stage,unsigned n,unsigned at,std::int64_t expected,std::int64_t actual){++checks;if(expected!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<" native="<<expected<<" original="<<actual<<std::dec<<'\n';throw std::runtime_error("mismatch");}};
 const auto compare=[&](unsigned n,unsigned pc,unsigned depth,const s::Registers& wanted){
  const auto actual=regs();
  for(unsigned i=0;i<8;++i){equal("R",n,i,wanted.r[i],actual.r[i]);equal("N",n,i,wanted.n[i],actual.n[i]);equal("M",n,i,wanted.m[i],actual.m[i]);}
  equal("X0",n,pc,wanted.x0,actual.x0);equal("X1",n,pc,wanted.x1,actual.x1);equal("Y0",n,pc,wanted.y0,actual.y0);equal("Y1",n,pc,wanted.y1,actual.y1);equal("A",n,pc,wanted.a,actual.a);equal("B",n,pc,wanted.b,actual.b);
  equal("SP",n,pc,depth,reg(Reg_SP));TReg5 sc;dsp.readReg(Reg_SC,sc);equal("SC",n,pc,depth,sc.var);
  equal("SSH",n,pc,depth==2?0x5525f:0x1e02,reg(Reg_SSH));
  equal("LA",n,pc,0x12345,reg(Reg_LA));equal("LC",n,pc,7,reg(Reg_LC));
  for(unsigned at=0;at<x.size();++at)equal("X",n,at,x[at],get(MemArea_X,at));
  for(unsigned at=0;at<y.size();++at){equal("Y",n,at,y[at],get(MemArea_Y,at));equal("P",n,at,p[at],get(MemArea_P,at));}
  if(dsp.hasPendingInterrupts())throw std::runtime_error("unexpected interrupt");
 };
 const auto publish=[&](){
  for(unsigned i=0;i<writes->size();++i){
   const auto e=*writes->at(i);const auto at=e.address&0xffffffu;
   (e.address&0x1000000?y:x).at(at)=e.value;
  }
 };
 for(unsigned n=0;n<96;++n){
  wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x600+i*3);wr(EReg(Reg_N0+i),rng());wr(EReg(Reg_M0+i),0xffffff);}const unsigned observedR7=n%3==0?0x4a800:n%3==1?0x4bff0:0x4b000;wr(Reg_R7,observedR7);for(auto rr:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1})wr(rr,rng());dsp.writeReg(Reg_A,TReg56((std::uint64_t(rng())<<24)^rng()));dsp.writeReg(Reg_B,TReg56((std::uint64_t(rng())<<24)^rng()));
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x27,0);put(MemArea_Y,0x55247,n%3==2&&n&1?0x4b800:0x4a000);put(MemArea_X,0x5524a,n%3==1?0x80:0);put(MemArea_X,0x55249,0);put(MemArea_X,0x5524c,0);put(MemArea_Y,0x55251,0x1800);put(MemArea_Y,0x55252,int(n%4));
  for(unsigned at=0x2000;at<0x3000;++at)put(MemArea_Y,at,n&1?word():int(rng()%0x100000));for(unsigned at=0x4a000;at<0x4c000;++at)put(MemArea_Y,at,n&1?word():int(rng()%0x100000));
  for(unsigned row=0;row<n%4;++row){const unsigned at=0x1800+5*row,kind=(n+row)%3;put(MemArea_Y,at,std::array<int,3>{{0x55435,0x55440,0x55452}}[kind]);put(MemArea_X,at+1,kind?int(row):int(0x2000+row*0x100));put(MemArea_Y,at+3,(n+row)&1);put(MemArea_Y,at+4,int(n%6)-2);}
  const bool fromMain=!(n&1u);
  if(fromMain){
   put(MemArea_Y,0x6f819,0x6e000);
   for(unsigned a:{0x545fcu,0x54b6fu,0x548cfu,0x548d0u,0x5412fu,0x548d8u,0x548d4u,0x5412eu,0x548dcu,0x548d3u,0x548ddu})
    put(MemArea_X,a,word());
   put(MemArea_Y,0x55252,1);
   put(MemArea_Y,0x1800,0x55440);put(MemArea_X,0x1801,1);
   put(MemArea_Y,0x1803,0);put(MemArea_Y,0x1804,0);
  }
  const auto entry=fromMain?0x53865u:0x55257u;
  put(MemArea_P,0x1e00,0xbf080);put(MemArea_P,0x1e01,entry);snapshot();s::Cursor cursor;cursor.registers=regs();s::Cursor output;
  dsp.setPC(0x1e00);dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=entry)throw std::runtime_error("original wait entry");
  if(fromMain){
   writes->clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
   const auto prepared=s::prepareFromMainTail(cursor.registers,read,*writes,cursor);
   allocation_probe::trackAllocations=false;
   if(!prepared||prepared.nextEntry!=0x55257||allocation_probe::allocations){
    std::cerr<<"tail failed n="<<n<<" status="<<unsigned(prepared.status)<<" endpoint="<<std::hex<<prepared.endpoint<<"\n";
    throw std::runtime_error("native main-tail preparation");
   }
   clearedTails+=writes->size()>64;
   publish();
   for(unsigned i=0;unsigned(dsp.getPC().var)!=0x55257;++i){
    if(i==100000)throw std::runtime_error("original main-tail timeout");dsp.execInterpreter();
   }
   compare(n,0x55257,1,cursor.registers);++mainTails;
  }
  unsigned pollIndex=0;
  for(unsigned count=0;cursor.phase!=s::Phase::complete53840;++count){
   if(count>32)throw std::runtime_error("wait fixture timeout");const auto prior=cursor.phase;++phases[unsigned(prior)];
   if(prior==s::Phase::pollBegin5200A||prior==s::Phase::pollFalling5200C||prior==s::Phase::pollRising5200E){
    // Declared status-register samples, not a simulated SSI clock or IRQ.
    const std::array<unsigned,5> observations=n&1?std::array<unsigned,5>{{0x2000,0x2000,0,0,0x2000}}:std::array<unsigned,5>{{0,0,0x2000,0x2000,0x2000}};
    px.getEsai().writestatusRegister(observations[std::min(pollIndex,4u)]);++pollIndex;++polls;
   }
   if(prior==s::Phase::budget55259&&pollIndex){
    // Explicit retained-peak intervention terminates this CPU-flow fixture.
    // It is not evidence of original clock/cost ownership or a live epoch.
    x[0x55249]=0x400000;put(MemArea_X,0x55249,0x400000);
   }
   writes->clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=engine->stepTI2CanonicalWaitEpoch(cursor,read,*writes,output);allocation_probe::trackAllocations=false;
   if(!result||allocation_probe::allocations){std::cerr<<"native rejected n="<<n<<" phase="<<unsigned(prior)<<" status="<<unsigned(result.status)<<" entry="<<std::hex<<result.endpoint<<'\n';throw std::runtime_error("native rejected");}
   publish();
   unsigned stop=0;
   switch(prior){
    case s::Phase::output55257:stop=0x55259;break;
    case s::Phase::budget55259:stop=output.phase==s::Phase::retire55253?0x55253:0x5525d;break;
    case s::Phase::pollBegin5200A:case s::Phase::pollFalling5200C:case s::Phase::pollRising5200E:stop=output.phase==s::Phase::pollFalling5200C?0x5200c:output.phase==s::Phase::pollRising5200E?0x5200e:0x5525f;break;
    case s::Phase::afterPoll5525F:stop=0x55259;break;case s::Phase::retire55253:stop=0x55254;break;case s::Phase::advance55254:stop=0x53840;if(output.registers.b<s::I(0x4b800)*0x1000000)++wraps;break;case s::Phase::complete53840:throw std::runtime_error("finished input");
   }
   // Execute even when a genuine polling branch returns to the same PC.
   dsp.execInterpreter();for(unsigned i=0;unsigned(dsp.getPC().var)!=stop;++i){if(i==100000)throw std::runtime_error("reference timeout");dsp.execInterpreter();}
   const unsigned depth=output.phase==s::Phase::pollFalling5200C||output.phase==s::Phase::pollRising5200E?2:1;
   compare(n,stop,depth,output.registers);cursor=output;++boundaries;
  }
 }
 for(unsigned i=0;i<8;++i)if(!phases[i])throw std::runtime_error("missing wait phase");if(!polls||!wraps)throw std::runtime_error("missing wait branch");
 if(mainTails!=48||!clearedTails||mainTails==clearedTails)throw std::runtime_error("missing idle-buffer clear or budget bypass");
 std::cout<<"PASS native53865/55257/55259/55253 load/cleanup/output/wait/poll/retire/reader CPU composition with declared status samples and retained-peak intervention; full physical RAM/registers scenarios=96 boundaries="<<boundaries<<" main_tails="<<mainTails<<" cleared_tails="<<clearedTails<<" poll_samples="<<polls<<" exact_checks="<<checks<<" native_allocations=0 max_error=0\n";

 unsigned quietBridges=0, retirements=0, renewedWaits=0, highPointers=0;
 for(unsigned pointer:{0x4a800u,0x4bfe0u,0x4bfe1u,0x4bff0u})for(int peak:{0,0x400000}){
  wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_R7,pointer);
  wr(Reg_LA,0x12345);wr(Reg_LC,7);
  put(MemArea_Y,0x55247,pointer==0x4a800?0x4a000:0x4b800);
  put(MemArea_X,0x5524a,0);put(MemArea_X,0x55249,peak);
  put(MemArea_P,0x1e01,0x5525f);
  dsp.setPC(0x1e00);dsp.execInterpreter();
  if(dsp.getPC().var!=0x5525f)throw std::runtime_error("original quiet bridge entry");
  snapshot();
  const s::Cursor cursor{regs(),s::Phase::afterPoll5525F};
  const unsigned available=pointer>0x4bfe0?43u:40u;
  s::Cursor output;
  writes->clear();
  if(!writes->stage(0x1000,77))throw std::runtime_error("quiet-bridge atomicity probe setup");
  for(const auto limit:{s::BridgeInterval{available-1,true,false},s::BridgeInterval{available,false,false},
                       s::BridgeInterval{available,true,true}}){
   if(s::stepQuietBridge(cursor,read,*writes,limit,output).status!=s::BridgeStatus::eventBoundary||
      output.phase!=s::Phase::output55257||writes->size()!=1||writes->latest(0x1000)!=77)
    throw std::runtime_error("quiet bridge mutated state at an unowned event boundary");
  }
  writes->clear();
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto bridge=s::stepQuietBridge(cursor,read,*writes,{available,true,false},output);
  allocation_probe::trackAllocations=false;
  if(!bridge||allocation_probe::allocations)throw std::runtime_error("quiet bridge rejected a complete interval");
  publish();
  const auto beforeInstructions=dsp.getInstructionCounter(),beforeCycles=dsp.getCycles();
  for(unsigned step=0;dsp.getPC().var!=0x5525d&&dsp.getPC().var!=0x55253;++step){
   if(step>=64)throw std::runtime_error("original quiet bridge watchdog");
   dsp.execInterpreter();
  }
  equal("bridge continuation",pointer,0x5525f,bridge.continuation,dsp.getPC().var);
  equal("bridge instructions",pointer,0x5525f,bridge.instructions,dsp.getInstructionCounter()-beforeInstructions);
  equal("bridge model cycles",pointer,0x5525f,bridge.cycles,dsp.getCycles()-beforeCycles);
  compare(pointer,bridge.continuation,1,output.registers);
  ++quietBridges;
  highPointers+=pointer>0x4bfe0;
  retirements+=bridge.continuation==0x55253;
  renewedWaits+=bridge.continuation==0x5525d;
 }
 if(!highPointers||!retirements||!renewedWaits)throw std::runtime_error("quiet bridge comparison is incomplete");
 std::cout<<"PASS original quiet wait bridges="<<quietBridges<<" high_pointer="<<highPointers
          <<" retirements="<<retirements<<" renewed_waits="<<renewedWaits
          <<" event_rejections="<<3*quietBridges<<" native_allocations=0\n";

 unsigned completedRetirements=0, wrapsAtRetirement=0;
 for(unsigned pointer:{0x4a000u,0x4b800u})for(int rows=0;rows<=3;++rows){
  wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_M1,0xffffff);
  wr(Reg_LA,0x12345);wr(Reg_LC,7);
  put(MemArea_Y,0x55247,int(pointer));put(MemArea_X,0x55249,0x400000);
  put(MemArea_Y,0x55251,0x1800);put(MemArea_Y,0x55252,rows);
  for(int row=0;row<rows;++row){
   put(MemArea_Y,0x1803+5*unsigned(row),1);
   put(MemArea_Y,0x1804+5*unsigned(row),0x54321);
  }
  put(MemArea_P,0x1e01,0x55253);
  dsp.setPC(0x1e00);dsp.execInterpreter();
  if(dsp.getPC().var!=0x55253)throw std::runtime_error("original retirement entry");
  snapshot();
  const s::Cursor cursor{regs(),s::Phase::retire55253};
  s::Cursor output;
  const unsigned available=17u+7u*unsigned(rows);
  writes->clear();
  if(s::stepQuietRetirement(cursor,read,*writes,{available-1,true,false},output).status!=s::BridgeStatus::eventBoundary||
     output.phase!=s::Phase::output55257||writes->size())throw std::runtime_error("retirement accepted a due prelude");
  if(rows){
   const auto active=virion::ti2::wave_cache::key(s::Space::y,0x1803);
   if(!writes->stage(active,0)||
      s::stepQuietRetirement(cursor,read,*writes,{available,true,false},output).status!=s::BridgeStatus::unknownTiming||
      output.phase!=s::Phase::output55257||writes->size()!=1||writes->latest(active)!=0)
    throw std::runtime_error("retirement accepted an unqualified descriptor timing");
   writes->clear();
  }
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto retired=s::stepQuietRetirement(cursor,read,*writes,{available,true,false},output);
  allocation_probe::trackAllocations=false;
  if(!retired||allocation_probe::allocations)throw std::runtime_error("quiet retirement rejected a complete interval");
  publish();
  const auto beforeInstructions=dsp.getInstructionCounter(),beforeCycles=dsp.getCycles();
  for(unsigned step=0;dsp.getPC().var!=0x53840;++step){
   if(step>=64)throw std::runtime_error("original retirement watchdog");
   dsp.execInterpreter();
  }
  equal("retirement continuation",pointer,0x55253,retired.continuation,dsp.getPC().var);
  equal("retirement instructions",pointer,0x55253,retired.instructions,dsp.getInstructionCounter()-beforeInstructions);
  equal("retirement model cycles",pointer,0x55253,retired.cycles,dsp.getCycles()-beforeCycles);
  compare(pointer,retired.continuation,1,output.registers);
  ++completedRetirements;
  wrapsAtRetirement+=pointer==0x4b800;
 }
 std::cout<<"PASS original clocked retirements="<<completedRetirements
          <<" wrapped_cursors="<<wrapsAtRetirement<<" native_allocations=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

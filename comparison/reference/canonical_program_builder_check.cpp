#include "virion/engine.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace s=virion::ti2::canonical_program_builder;namespace r=virion::ti2::resource_completion;
int main(int argc,char**argv){try{
 auto engine=std::make_unique<virion::Engine>();if(argc!=3)return 2;std::ifstream rf(argv[2],std::ios::binary);std::vector<unsigned char> rb{std::istreambuf_iterator<char>(rf),{}};const auto sources=virion::ti2::source_bindings::Resources::parse(rb.data(),rb.size());if(!sources)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){if(area==MemArea_P)dsp.memWriteP(at,unsigned(value)&0xffffffu);else memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value&31u))):dsp.writeReg(reg,TReg24(value&0xffffffu));if(!ok)throw std::runtime_error("register write");};
 const auto reg=[&](EReg rr){TReg24 value;if(!dsp.readReg(rr,value))throw std::runtime_error("register read");return unsigned(value.var);};
 const auto regs=[&](){s::Registers v;TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);v.a=dsp_lab::sign_extend(a.var,56);v.b=dsp_lab::sign_extend(b.var,56);for(unsigned i=0;i<8;++i){v.r[i]=reg(EReg(Reg_R0+i));v.n[i]=reg(EReg(Reg_N0+i));v.m[i]=reg(EReg(Reg_M0+i));}v.x0=s::Word(dsp_lab::sign_extend(reg(Reg_X0),24));v.x1=s::Word(dsp_lab::sign_extend(reg(Reg_X1),24));v.y0=s::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));v.y1=s::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));return v;};
 const auto run=[&](unsigned stop){for(unsigned n=0;n<2000000;++n){if(unsigned(dsp.getPC().var)==stop)return;dsp.execInterpreter();}std::cerr<<"timeout pc="<<std::hex<<dsp.getPC().var<<" stop="<<stop<<'\n';throw std::runtime_error("reference timeout");};
 std::vector<int>x(0xc0000),y(0x20000),p(0x20000),initialX(x.size()),initialP(p.size());for(unsigned at=0;at<initialX.size();++at)initialX[at]=get(MemArea_X,at);for(unsigned at=0;at<initialP.size();++at)initialP[at]=get(MemArea_P,at);auto scratch=std::make_unique<s::Scratch>();auto output=std::make_unique<s::Output>();auto manifest=std::make_unique<s::Graph>();
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at){y[at]=get(MemArea_Y,at);p[at]=get(MemArea_P,at);}};
 std::array<unsigned,64> readTrace{};unsigned traceCount=0;const auto read=[&](s::Space area,unsigned at)->std::optional<int>{readTrace[traceCount++%readTrace.size()]=virion::ti2::wave_cache::key(area,at);if(at>=x.size())return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};const auto writable=[](unsigned at){return at<0xc0000;};
 std::mt19937 rng(550551);const auto word=[&](){return int(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 const auto reset=[&](){wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x600+i*3);wr(EReg(Reg_N0+i),rng());wr(EReg(Reg_M0+i),0xffffff);}wr(Reg_R7,0x4a800);for(auto rr:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1})wr(rr,rng());dsp.writeReg(Reg_A,TReg56((std::uint64_t(rng())<<24)^rng()));dsp.writeReg(Reg_B,TReg56((std::uint64_t(rng())<<24)^rng()));};
 const auto cleanup=[&](){px.getDMA().setDCR(0,0);dsp.fastForward(0x10000,0x10000);px.getDMA().exec();const auto a=get(MemArea_P,0x18),b=get(MemArea_P,0x19);put(MemArea_P,0x18,0);put(MemArea_P,0x19,0);for(unsigned at=0x1e10;at<0x1e60;++at)put(MemArea_P,at,0);for(unsigned i=0;i<8&&dsp.hasPendingInterrupt(0x18);++i){reset();wr(Reg_SR,0);dsp.setPC(0x1e10);run(0x1e60);}put(MemArea_P,0x18,a);put(MemArea_P,0x19,b);if(dsp.hasPendingInterrupt(0x18))throw std::runtime_error("stale IRQ");};
 const auto publish=[&](const r::State& m){const auto& f=m.free;x[0x53981]=f.sentinelStart;x[0x53982]=f.sentinelSize;x[0x53b03]=int(f.base);x[0x53b04]=int(f.end);x[0x53b05]=int(f.limit);x[0x53b06]=f.total;x[0x53b07]=int(m.savedR3_53B07);x[0x53b0d]=int(m.savedChain53B0D);for(unsigned i=0;i<192;++i){x[f.base+2*i]=int(f.entries[i].first);x[f.base+2*i+1]=f.entries[i].size;}};
 std::uint64_t checks=0,codeStores=0;unsigned boundaries=0,builds=0,issued=0;std::array<unsigned,17> visits{};std::array<unsigned,8> models{};
 const auto equal=[&](const char* stage,unsigned n,unsigned at,std::int64_t expected,std::int64_t actual){++checks;if(expected!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<" native="<<expected<<" original="<<actual<<std::dec<<'\n';throw std::runtime_error("mismatch");}};
 for(unsigned n=0;n<48;++n){
  cleanup();reset();
  for(unsigned at=0x4f000;at<0x60000;++at)put(MemArea_X,at,initialX[at]);for(unsigned at=0x124c;at<0x1c02;++at)put(MemArea_P,at,initialP[at]);
  for(unsigned at=0x6f800;at<0x6fa00;++at)put(MemArea_X,at,0);
  put(MemArea_X,0x6f801,0x6f900);put(MemArea_X,0x6f803,0x70000);put(MemArea_X,0x6f902,0x100000);put(MemArea_X,0x6f903,0x80000);
  put(MemArea_X,0x6f92b,0x71000);put(MemArea_X,0x6f92e,0x71010);put(MemArea_X,0x6f931,0x71020);
  put(MemArea_X,0x54131,n<32?0x6f800:0);put(MemArea_X,0x54132,0);put(MemArea_X,0x54133,0);
  put(MemArea_X,0x53b03,0x53983);put(MemArea_X,0x53b04,0x53985);put(MemArea_X,0x53b05,0x53b03);put(MemArea_X,0x53b06,0x10000);put(MemArea_X,0x53981,0);put(MemArea_X,0x53982,0);
  for(unsigned i=0;i<192;++i){put(MemArea_X,0x53983+2*i,i?0:0x90000);put(MemArea_X,0x53984+2*i,i?0:0x10000);}for(unsigned at=0x53b07;at<=0x53b0d;++at)put(MemArea_X,at,0);
  for(unsigned at=0x90000;at<0xb0000;++at)put(MemArea_X,at,word());
  put(MemArea_X,0x550a3,n%8==7?0:0x10000);put(MemArea_X,0x550a4,0x550e4);put(MemArea_X,0x550a6,n%8==6?65:0);put(MemArea_X,0x550a7,n&1);put(MemArea_X,0x550a8,0x400);put(MemArea_X,0x550a9,0);
  put(MemArea_X,0x55249,0);put(MemArea_X,0x5524a,0);put(MemArea_X,0x5524f,0);put(MemArea_X,0x55250,0);put(MemArea_Y,0x55247,0x4a000);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,1);put(MemArea_Y,0x4d,word());put(MemArea_Y,0x4c,-1);
  put(MemArea_X,0x54c23,0x54c1b);put(MemArea_X,0x72000,0x1000);put(MemArea_X,0x72001,0x5678c);
  for(unsigned graph=0;graph<3;++graph){const unsigned at=0x71000+graph*0x10;put(MemArea_X,at,0x72000);put(MemArea_X,at+1,n%2?int(0xa00001+graph):11);put(MemArea_X,at+2,n%2?int(0x900001+graph):22);put(MemArea_X,at+3,0x54c22);}
  put(MemArea_X,0x57d05,0x57cfd);put(MemArea_X,0x57d06,0x57cff);put(MemArea_X,0x57cfd,0x124c);put(MemArea_X,0x57cfe,0x9b4);put(MemArea_X,0x1f04,0x10000);put(MemArea_X,0x1f03,0);
  if(n<32){const unsigned model=n/4;put(MemArea_X,0x6f931,0x72100);put(MemArea_X,0x72100,int(0x400000u|sources->source(model)->wrapper));for(unsigned i=0;i<13;++i)put(MemArea_X,0x72101+i,int(0x60000+64*i));put(MemArea_X,0x7210d,0xa80111);put(MemArea_X,0x7210e,0x54c22);}
  put(MemArea_P,0x1e00,0xbf080);put(MemArea_P,0x1e01,0x550aa);snapshot();
  r::State manager;manager.configured=true;manager.heap={x.data()+0x90000,0x90000,0x20000};if(virion::ti2::canonical_resources::gatherManager(read,manager)!=virion::ti2::wave_cache::Status::applied)throw std::runtime_error("manager setup");
  s::Cursor cursor;cursor.registers=regs();s::Programs programs;*manifest={};dsp.setPC(0x1e00);run(0x550aa);
  for(unsigned count=0;cursor.phase!=s::Phase::done;++count){
   if(count>100)throw std::runtime_error("native loop");const auto prior=cursor.phase;++visits[unsigned(prior)];
   if((prior==s::Phase::constructControl||prior==s::Phase::constructAudio)&&!manifest->prepared)if(!manifest->initialize(unsigned(x[0x54132]),x[0x1f3a]))throw std::runtime_error("actual manifest admission");
   allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=engine->stepTI2CanonicalProgramBuilder(cursor,manager,*sources,manifest.get(),programs,read,writable,writable,*scratch,*output);allocation_probe::trackAllocations=false;
   if(!result||allocation_probe::allocations){std::cerr<<"rejected case="<<n<<" phase="<<unsigned(prior)<<" status="<<unsigned(result.status)<<" entry="<<std::hex<<result.entry<<" last reads:";for(unsigned i=0;i<readTrace.size();++i){const auto key=readTrace[(traceCount+i)%readTrace.size()];std::cerr<<' '<<key<<':'<<((key&0xffffff)<x.size()?(key&0x1000000?y:x)[key&0xffffff]:0);}std::cerr<<'\n';throw std::runtime_error("native rejected");}
   for(unsigned i=0;i<output->plan.writes.size();++i){const auto e=*output->plan.writes.at(i);const auto area=e.address>>24;(area==2?p:area==1?y:x)[e.address&0xffffff]=e.value;}
   if(output->graph)*manifest=*output->graph;if(output->plan.manager.dma.issue!=manager.dma.issue)++issued;manager=output->plan.manager;publish(manager);programs=output->programs;cursor=output->cursor;
   unsigned stop=0;
   if(prior==s::Phase::begin550AA||prior==s::Phase::resume550C0){switch(cursor.phase){case s::Phase::select550E4:stop=0x550e4;break;case s::Phase::load550F9:stop=0x550f9;break;case s::Phase::load55103:stop=0x55103;break;case s::Phase::load5510D:stop=0x5510d;break;case s::Phase::load55117:stop=0x55117;break;case s::Phase::load55121:stop=0x55121;break;case s::Phase::done:stop=0x1e02;break;default:throw std::runtime_error("budget boundary");}}
   else switch(prior){
    case s::Phase::select550E4:stop=cursor.phase==s::Phase::release55222?0x55222:0x550f7;break;
    case s::Phase::load550F9:stop=0x55101;break;case s::Phase::load55103:stop=0x5510b;break;case s::Phase::load5510D:stop=0x55115;break;case s::Phase::load55117:stop=0x5511f;break;case s::Phase::load55121:stop=0x55129;break;
    case s::Phase::constructControl:stop=0x550f8;break;case s::Phase::constructAudio:stop=0x55102;break;case s::Phase::censusControl:stop=0x5510c;break;case s::Phase::censusAudio:stop=0x55116;break;case s::Phase::storageControl:stop=0x55120;break;case s::Phase::storageAudio:stop=0x5512b;break;case s::Phase::finish5512B:stop=0x55131;break;
    case s::Phase::release55222:stop=cursor.phase==s::Phase::done?0x1e02:cursor.release==virion::ti2::canonical_builder_workspace::ReleasePhase::pool400?0x5522e:cursor.release==virion::ti2::canonical_builder_workspace::ReleasePhase::pool80?0x55234:cursor.release==virion::ti2::canonical_builder_workspace::ReleasePhase::pool200?0x5523a:0x55240;break;
    default:throw std::runtime_error("phase boundary");
   }
   run(stop);const auto actual=regs();for(unsigned i=0;i<8;++i){equal("R",n,i,cursor.registers.r[i],actual.r[i]);equal("N",n,i,cursor.registers.n[i],actual.n[i]);equal("M",n,i,cursor.registers.m[i],actual.m[i]);}
   equal("X0",n,unsigned(prior),cursor.registers.x0,actual.x0);equal("X1",n,unsigned(prior),cursor.registers.x1,actual.x1);equal("Y0",n,unsigned(prior),cursor.registers.y0,actual.y0);equal("Y1",n,unsigned(prior),cursor.registers.y1,actual.y1);equal("A",n,unsigned(prior),cursor.registers.a,actual.a);equal("B",n,unsigned(prior),cursor.registers.b,actual.b);
   const unsigned depth=cursor.phase==s::Phase::done?0:1;equal("SP",n,unsigned(prior),depth,reg(Reg_SP));TReg5 sc;dsp.readReg(Reg_SC,sc);equal("SC",n,unsigned(prior),depth,sc.var);equal("LA",n,unsigned(prior),0x12345,reg(Reg_LA));equal("LC",n,unsigned(prior),7,reg(Reg_LC));
   for(unsigned at=0;at<x.size();++at)equal("X",n,at,x[at],get(MemArea_X,at));for(unsigned at=0;at<y.size();++at){equal("Y",n,at,y[at],get(MemArea_Y,at));equal("P",n,at,p[at],get(MemArea_P,at));}++boundaries;
  }
  if(manifest->prepared){if(!manifest->emitted[0]||!manifest->emitted[1]||!manifest->emitted[2]||!manager.dma.token())throw std::runtime_error("missing graph or genuine retained release owner");for(const auto& graph:manifest->graphs)for(unsigned i=0;i<graph.sourceCount;++i)if(graph.sources[i].model<models.size())++models[graph.sources[i].model];codeStores+=programs.stores;++builds;}
 }
 cleanup();for(unsigned i=0;i<16;++i)if(!visits[i])throw std::runtime_error("missing phase");for(auto count:models)if(!count)throw std::runtime_error("missing actual source model");if(!codeStores)throw std::runtime_error("missing real code relocation");
 std::cout<<"PASS native staged550AA builder budget/scan/context/all graph construction/storage/activation/queued release through real caller boundaries; IRQs held, no event admitted; scenarios=48 builds="<<builds<<" boundaries="<<boundaries<<" DMA_issues="<<issued<<" code_stores="<<codeStores<<" models=";for(auto count:models)std::cout<<count<<',';std::cout<<" exact_checks="<<checks<<" native_allocations=0 max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

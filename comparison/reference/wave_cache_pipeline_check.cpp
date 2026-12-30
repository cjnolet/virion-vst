#include "virion/ti2_wave_cache_fft.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace c=virion::ti2::wave_cache;namespace f=c::fft;namespace r=virion::ti2::resource_completion;
int main(int argc,char**argv){try{if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);{std::ifstream in(argv[1]);unsigned area,at,w;while(in>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!in.eof())return 2;}
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
 std::vector<int> x(0xc0000),y(0x20000);for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i)y[i]=get(MemArea_Y,i);
 const auto put=[&](c::Space s,unsigned at,int v){memory.set(s==c::Space::x?MemArea_X:MemArea_Y,at,unsigned(v)&0xffffffu);(s==c::Space::y&&at<0x20000?y:x)[at]=v;};
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{if(at>=x.size())return {};return (s==c::Space::y&&at<0x20000?y:x)[at];};
 const auto commit=[&](const auto& writes){for(unsigned i=0;i<writes.size();++i){const auto* e=writes.at(i);(e->address&0x1000000u?y:x)[e->address&0xffffffu]=e->value;}};
 const auto publishManager=[&](const r::State& m){const auto& free=m.free;x[0x53b03]=int(free.base);x[0x53b04]=int(free.end);x[0x53b05]=int(free.limit);x[0x53b06]=free.total;x[0x53b07]=int(m.savedR3_53B07);x[0x53b0d]=int(m.savedChain53B0D);for(unsigned i=0;i<192;++i){x[free.base+2*i]=int(free.entries[i].first);x[free.base+2*i+1]=free.entries[i].size;}};
 const auto run=[&](unsigned entry,unsigned stop){wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);dsp.memWriteP(0x1e00,0x0bf080);dsp.memWriteP(0x1e01,entry);dsp.setPC(0x1e00);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1e02&&(!stop||unsigned(dsp.getPC().var)!=stop)&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1e02&&unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("phase timeout");};
 std::uint64_t checks=0,frames=0,stores=0;unsigned maxStores=0;std::mt19937 rng(870089);
 const auto check=[&](const char* stage,unsigned id,unsigned at,int wanted,int actual){++checks;if(wanted!=actual){std::cerr<<"FAIL "<<stage<<" id="<<id<<" at="<<std::hex<<at<<std::dec<<" native="<<wanted<<" original="<<actual<<'\n';throw std::runtime_error("pipeline mismatch");}};
 const auto full=[&](const char* stage,unsigned id){for(unsigned i=0;i<x.size();++i)check(stage,id,i,x[i],get(MemArea_X,i));for(unsigned i=0x200;i<0xa00;++i)check(stage,id,0x1000000|i,y[i],get(MemArea_Y,i));};
 auto plan=std::make_unique<c::Plan>();auto scratch=std::make_unique<f::Scratch>();auto fftPlan=std::make_unique<f::Plan>();
 std::array<unsigned,100> sources{};for(unsigned i=0;i<100;++i)sources[i]=unsigned(x[0x5ff2b+2*i])&0xffffffu;
 for(unsigned id=1;id<100;++id){
  r::State manager;manager.configured=true;manager.heap={x.data()+0x90000,0x90000,0x20000};manager.free.base=0x53983;manager.free.end=0x53985;manager.free.limit=0x53b03;manager.free.total=0x20000;manager.free.entries[0]={0x90000,0x20000};manager.originalR3=0x71234;manager.savedR3_53B07=0x75678;manager.savedChain53B0D=0x7abcd;
  px.getDMA().setDCR(0,0);for(unsigned i=0;i<0x20000;++i)put(c::Space::x,0x90000+i,int(dsp_lab::sign_extend(rng()&0xffffffu,24)));publishManager(manager);for(unsigned i=0;i<192;++i){put(c::Space::x,manager.free.base+2*i,int(manager.free.entries[i].first));put(c::Space::x,manager.free.base+2*i+1,manager.free.entries[i].size);}for(unsigned at:{0x53b03u,0x53b04u,0x53b05u,0x53b06u,0x53b07u,0x53b0du})put(c::Space::x,at,x[at]);put(c::Space::x,manager.free.base-2,manager.free.sentinelStart);put(c::Space::x,manager.free.base-1,manager.free.sentinelSize);for(unsigned i=0;i<4;++i)put(c::Space::x,0x53b09+i,0);put(c::Space::y,0x4d,manager.sourceY4D);put(c::Space::y,0x4c,-1);put(c::Space::y,0x16,1);wr(Reg_R3,manager.originalR3);
  for(unsigned i=0x200;i<0xa00;++i){put(c::Space::x,i,int(dsp_lab::sign_extend(rng()&0xffffffu,24)));put(c::Space::y,i,int(dsp_lab::sign_extend(rng()&0xffffffu,24)));}
  const unsigned source=sources[id];for(unsigned i=0;i<4;++i)put(c::Space::y,std::array<unsigned,4>{{0x5fb9e,0x5fba4,0x5fba6,0x5fba7}}[i],x[source+i]);put(c::Space::y,0x5fba2,int(source+4));put(c::Space::y,0x5fba3,int(0x5ff2c+2*id));const unsigned expectedFrames=unsigned(x[0x5fba4]);
  if(c::saveWorkspace(read,manager,*plan)!=c::Status::applied)throw std::runtime_error("save admission");commit(plan->writes);manager=plan->manager;publishManager(manager);run(0x5fdfb,0);full("workspace",id);
  c::Spectrum spectrum;if(c::decodeSpectrum(read,manager,*plan,spectrum)!=c::Status::applied)throw std::runtime_error("decode admission");commit(plan->writes);manager=plan->manager;publishManager(manager);run(0x5fdb1,0);full("decode",id);
  c::Metadata metadata;if(c::buildMetadata(read,manager,*plan,metadata)!=c::Status::applied)throw std::runtime_error("metadata admission");commit(plan->writes);manager=plan->manager;publishManager(manager);run(0x5fc4f,0x5fca1);full("metadata",id);
  f::Registers actual;for(unsigned i=0;i<8;++i){TReg24 rr,nn,mm;dsp.readReg(EReg(Reg_R0+i),rr);dsp.readReg(EReg(Reg_N0+i),nn);dsp.readReg(EReg(Reg_M0+i),mm);actual.r[i]=unsigned(rr.var);actual.n[i]=unsigned(nn.var);actual.m[i]=unsigned(mm.var);}actual.r[3]=metadata.bandRecipe;
  for(unsigned frame=0;frame<expectedFrames;++frame){f::FrameResult result;const auto status=f::produceFrame(read,actual,0x300,*scratch,*fftPlan,result);if(status!=c::Status::applied){std::cerr<<"frame admission id="<<id<<" frame="<<frame<<" status="<<unsigned(status)<<'\n';throw std::runtime_error("frame admission");}commit(fftPlan->writes);actual=fftPlan->registers;stores+=fftPlan->writes.size();maxStores=std::max(maxStores,unsigned(fftPlan->writes.size()));
   dsp.setPC(0x5fca2);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x5fca1&&unsigned(dsp.getPC().var)!=0x5fd06&&steps++<2000000)dsp.execInterpreter();check("continuation",id,frame,int(result.nextEntry),dsp.getPC().var);check("remaining",id,frame,result.remaining,int(expectedFrames-frame-1));++frames;
  }
  full("all frames",id);check("output span",id,metadata.first,int(actual.r[4]-metadata.data),int(metadata.allocationWords-45));
 }
 std::cout<<"PASS actual packed→workspace→decode→metadata→all FFT bands resources=99 frames="<<frames<<" exactChecks="<<checks<<" stores="<<stores<<" maxFrameStores="<<maxStores<<" scheduling=explicit-budget-admission no-free-or-event-inference\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "virion/ti2_wave_cache_fft.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <memory>
#include <vector>
using namespace dsp56k;namespace f=virion::ti2::wave_cache::fft;namespace wc=virion::ti2::wave_cache;
static int sw(unsigned w){return int(dsp_lab::sign_extend(w&0xffffffu,24));}
int main(int argc,char** argv){try{if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);std::ifstream seed(argv[1]);unsigned area,at,bits;while(seed>>std::hex>>area>>at>>bits)memory.set(EMemArea(area),at,bits);if(!seed.eof())return 2;std::mt19937 rng(870088);std::uint64_t checks=0,stores=0;unsigned maximum=0;const auto get=[&](EMemArea s,unsigned a){return sw(memory.get(s,a));};const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto check=[&](const char* label,std::int64_t a,std::int64_t b,unsigned trial,unsigned pos){if(a!=b){std::cerr<<"FAIL "<<label<<" trial="<<trial<<" at="<<std::hex<<pos<<std::dec<<" native="<<a<<" actual="<<b<<'\n';throw std::runtime_error("comparison");}++checks;};
 auto scratch=std::make_unique<f::Scratch>();auto native=std::make_unique<f::Plan>();std::vector<int> x(0xc0000),y(0x20000);for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i)y[i]=get(MemArea_Y,i);
 const auto put=[&](wc::Space s,unsigned a,int value){memory.set(s==wc::Space::x?MemArea_X:MemArea_Y,a,unsigned(value)&0xffffffu);(s==wc::Space::y&&a<0x20000?y:x)[a]=value;};
 const auto read=[&](wc::Space s,unsigned a)->std::optional<int>{if(a>=x.size())return {};return (s==wc::Space::y&&a<0x20000?y:x)[a];};
 for(unsigned trial=0;trial<64;++trial){const unsigned row=unsigned(x[0x5fe51+trial%4])&0xffffffu,bands=unsigned(x[row+1]),recipe=row+2+4*bands,outputAt=trial%4==3?0x76000:0x80000;
  for(unsigned i=0x200;i<0xa00;++i){put(wc::Space::x,i,sw(rng()));put(wc::Space::y,i,sw(rng()));}for(unsigned i=0;i<512;++i){put(wc::Space::x,0x800+i,wc::transfer(4*f::unit*x[0x5f886+i]));put(wc::Space::y,0x800+i,wc::transfer(4*f::unit*x[0x5f786+i]));}
  for(unsigned i=0;i<1024;++i)put(wc::Space::x,0x76000+i,sw(rng()));for(unsigned i=0;i<4096;++i)if(outputAt!=0x76000)put(wc::Space::x,outputAt+i,sw(rng()));
  put(wc::Space::y,0x16,1);put(wc::Space::y,0x5fba0,int(recipe));put(wc::Space::y,0x5fba1,int(outputAt));put(wc::Space::y,0x5fba2,0x76000);put(wc::Space::y,0x5fba5,1+int(trial%3));
  f::Registers actual;actual.r[3]=recipe;actual.m.fill(0xffffff);actual.r[7]=rng()&0xffffffu;actual.n[7]=rng()&0xffffffu;actual.m[7]=31;
  f::FrameResult result;const auto status=f::produceFrame(read,actual,0,*scratch,*native,result);check("status",unsigned(status),unsigned(wc::Status::applied),trial,0);maximum=std::max(maximum,unsigned(native->writes.size()));stores+=native->writes.size();
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),actual.r[i]);wr(EReg(Reg_N0+i),actual.n[i]);wr(EReg(Reg_M0+i),actual.m[i]);}wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);dsp.setPC(0x5fca2);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x5fca1&&unsigned(dsp.getPC().var)!=0x5fd06&&steps++<2000000)dsp.execInterpreter();check("next",result.nextEntry,unsigned(dsp.getPC().var),trial,steps);
  for(unsigned i=0;i<native->writes.size();++i){const auto* e=native->writes.at(i);const unsigned a=e->address&0xffffffu;(e->address&0x1000000u?y:x)[a]=e->value;}
  for(unsigned i=0;i<x.size();++i)check("X",x[i],get(MemArea_X,i),trial,i);for(unsigned i=0x200;i<0xa00;++i)check("Y",y[i],get(MemArea_Y,i),trial,i);
  for(unsigned i=0;i<8;++i){TReg24 r,n,m;dsp.readReg(EReg(Reg_R0+i),r);dsp.readReg(EReg(Reg_N0+i),n);dsp.readReg(EReg(Reg_M0+i),m);check("R",native->registers.r[i],unsigned(r.var),trial,i);check("N",native->registers.n[i],unsigned(n.var),trial,i);check("M",native->registers.m[i],unsigned(m.var),trial,i);}
 }
 std::cout<<"PASS cache frame exactChecks="<<checks<<" contexts=64 actualGeometry=4 decodedOutputAliases=16 stores="<<stores<<" maxStores="<<maximum<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

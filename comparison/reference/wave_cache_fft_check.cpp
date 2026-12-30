#include "virion/ti2_wave_cache_fft.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <memory>
using namespace dsp56k;namespace f=virion::ti2::wave_cache::fft;namespace wc=virion::ti2::wave_cache;
static int sw(unsigned w){return int(dsp_lab::sign_extend(w&0xffffffu,24));}
int main(int argc,char** argv){try{if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);std::ifstream seed(argv[1]);unsigned area,at,bits;while(seed>>std::hex>>area>>at>>bits)memory.set(EMemArea(area),at,bits);if(!seed.eof())return 2;std::mt19937 rng(870087);std::uint64_t checks=0;const auto put=[&](EMemArea s,unsigned a,int v){memory.set(s,a,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea s,unsigned a){return sw(memory.get(s,a));};const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto check=[&](const char* label,std::int64_t a,std::int64_t b,unsigned trial,unsigned pos){if(a!=b){std::cerr<<"FAIL "<<label<<" trial="<<trial<<" at="<<std::hex<<pos<<std::dec<<" native="<<a<<" actual="<<b<<'\n';throw std::runtime_error("comparison");}++checks;};
 auto scratch=std::make_unique<f::Scratch>();auto native=std::make_unique<f::Plan>();
 for(unsigned trial=0;trial<224;++trial){const unsigned exponent=3+trial%7;std::array<int,0xa00> x{},y{};std::array<int,7> state{};
  for(unsigned i=0;i<x.size();++i){x[i]=sw(rng());y[i]=sw(rng());put(MemArea_X,i,x[i]);put(MemArea_Y,i,y[i]);}if(trial>=112)for(unsigned i=0;i<512;++i){x[0x800+i]=wc::transfer(4*f::unit*get(MemArea_Y,0x5f886+i));y[0x800+i]=wc::transfer(4*f::unit*get(MemArea_Y,0x5f786+i));put(MemArea_X,0x800+i,x[0x800+i]);put(MemArea_Y,0x800+i,y[0x800+i]);}y[0x16]=1;put(MemArea_Y,0x16,1);for(unsigned i=0;i<7;++i){state[i]=sw(rng());put(MemArea_Y,0x5fb99+i,state[i]);}
  const auto read=[&](wc::Space s,unsigned a)->std::optional<int>{if(a<0xa00)return (s==wc::Space::x?x:y)[a];if(a>=0x5fb99&&a<=0x5fb9f)return state[a-0x5fb99];return {};};
  f::Registers actual;actual.y1=int(exponent);for(unsigned i=0;i<8;++i){actual.r[i]=rng()&0xffffffu;actual.n[i]=rng()&0xffffffu;actual.m[i]=std::array<unsigned,6>{{0,0xffffff,7,31,255,511}}[rng()%6];}actual.m[2]=0xffffff;
  const auto status=f::transform(read,actual,0,*scratch,*native);check("status",unsigned(status),unsigned(wc::Status::applied),trial,0);
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),actual.r[i]);wr(EReg(Reg_N0+i),actual.n[i]);wr(EReg(Reg_M0+i),actual.m[i]);}wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_Y1,exponent);memory.set(MemArea_P,0x1fe00,0x0bf080);memory.set(MemArea_P,0x1fe01,0x5fd0d);memory.set(MemArea_P,0x1fe02,0x0af080);memory.set(MemArea_P,0x1fe03,0x1ff00);dsp.setPC(0x1fe00);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ff00&&steps++<500000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ff00)throw std::runtime_error("FFT timeout");
  for(unsigned i=0;i<native->writes.size();++i){const auto* e=native->writes.at(i);const unsigned a=e->address&0xffffffu;if(a<0xa00)(e->address&0x1000000u?y:x)[a]=e->value;else if(a>=0x5fb99&&a<=0x5fb9f)state[a-0x5fb99]=e->value;else throw std::runtime_error("unexpected store");}
  for(unsigned i=0x200;i<0xa00;++i){check("X",x[i],get(MemArea_X,i),trial,i);check("Y",y[i],get(MemArea_Y,i),trial,i);}for(unsigned i=0;i<7;++i)check("scratch",state[i],get(MemArea_Y,0x5fb99+i),trial,0x5fb99+i);
  for(unsigned i=0;i<8;++i){TReg24 r,n,m;dsp.readReg(EReg(Reg_R0+i),r);dsp.readReg(EReg(Reg_N0+i),n);dsp.readReg(EReg(Reg_M0+i),m);check("R",native->registers.r[i],unsigned(r.var),trial,i);check("N",native->registers.n[i],unsigned(n.var),trial,i);check("M",native->registers.m[i],unsigned(m.var),trial,i);}
  for(unsigned i=0;i<4;++i){TReg24 v;dsp.readReg(std::array<EReg,4>{{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1}}[i],v);check("XY",std::array<int,4>{{native->registers.x0,native->registers.x1,native->registers.y0,native->registers.y1}}[i],sw(v.var),trial,i);}
  for(unsigned i=0;i<2;++i){TReg8 hi;TReg24 mid,low;dsp.readReg(i?Reg_B2:Reg_A2,hi);dsp.readReg(i?Reg_B1:Reg_A1,mid);dsp.readReg(i?Reg_B0:Reg_A0,low);const auto actual=dsp_lab::sign_extend((std::uint64_t(hi.var&255)<<48)|(std::uint64_t(unsigned(mid.var)&0xffffffu)<<24)|(unsigned(low.var)&0xffffffu),56);check("AB",i?native->registers.b:native->registers.a,actual,trial,i);}
 }
 std::cout<<"PASS literal cache FFT exactChecks="<<checks<<" cases=224 exponents3..9 generated/actualtwiddle fullbanks/registers\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

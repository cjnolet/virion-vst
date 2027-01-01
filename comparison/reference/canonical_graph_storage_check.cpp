#include "virion/ti2_canonical_graph_storage.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace s=virion::ti2::canonical_graph_storage;namespace c=virion::ti2::descriptor_compiler;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value&31u))):dsp.writeReg(reg,TReg24(value&0xffffffu));if(!ok)throw std::runtime_error("register write");};
 const auto reg=[&](EReg rr){TReg24 value;if(!dsp.readReg(rr,value))throw std::runtime_error("register read");return unsigned(value.var);};
 const auto regs=[&](){s::Registers v;TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);v.a=dsp_lab::sign_extend(a.var,56);v.b=dsp_lab::sign_extend(b.var,56);for(unsigned i=0;i<8;++i){v.r[i]=reg(EReg(Reg_R0+i));v.n[i]=reg(EReg(Reg_N0+i));v.m[i]=reg(EReg(Reg_M0+i));}v.x0=s::Word(dsp_lab::sign_extend(reg(Reg_X0),24));v.x1=s::Word(dsp_lab::sign_extend(reg(Reg_X1),24));v.y0=s::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));v.y1=s::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));return v;};
 const auto run=[&](unsigned entry){put(MemArea_P,0x1e00,0xbf080);put(MemArea_P,0x1e01,int(entry));dsp.setPC(0x1e00);for(unsigned n=0;n<1000000;++n){if(unsigned(dsp.getPC().var)==0x1e02)return;dsp.execInterpreter();}std::cerr<<"timeout entry="<<std::hex<<entry<<" pc="<<dsp.getPC().var<<'\n';throw std::runtime_error("reference timeout");};
 std::vector<int>x(0xc0000),y(0x20000),p(0x20000);auto writes=std::make_unique<s::Journal>();
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at){y[at]=get(MemArea_Y,at);p[at]=get(MemArea_P,at);}};
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 std::mt19937 rng(0x55196);const auto word=[&](){return int(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 const auto resetRegisters=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x600+i*3);wr(EReg(Reg_N0+i),rng());wr(EReg(Reg_M0+i),0xffffff);}for(auto r:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1,Reg_A0,Reg_A1,Reg_A2,Reg_B0,Reg_B1,Reg_B2}){if(r==Reg_A2||r==Reg_B2)dsp.writeReg(r,TReg8(rng()&255));else wr(r,rng());}};
 const auto setup=[&](unsigned n){
  resetRegisters();put(MemArea_X,0x1f8c,0x72000);put(MemArea_X,0x1f8d,0x72000);put(MemArea_X,0x1f8e,0x72800);
  put(MemArea_X,0x1f97,0x73000);put(MemArea_X,0x1f98,0x73000);put(MemArea_X,0x1f99,0x73800);put(MemArea_X,0x1f9a,0xe00);put(MemArea_X,0x1f9b,0);put(MemArea_X,0x1f9c,0);
  put(MemArea_X,0x54d04,0x74000);put(MemArea_X,0x54d05,0x74000);put(MemArea_X,0x54d06,0x74400);put(MemArea_X,0x54d07,0x75000);put(MemArea_X,0x54d08,0);
  put(MemArea_X,0x1f4e,0);put(MemArea_X,0x53b03,0x53983);put(MemArea_X,0x53b04,0x53985);put(MemArea_X,0x53b05,0x53b03);put(MemArea_X,0x53b06,0x10000);put(MemArea_X,0x53983,0x90000);put(MemArea_X,0x53984,0x10000);put(MemArea_X,0x53981,0);put(MemArea_X,0x53982,0);
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x2c,int(n%13));put(MemArea_Y,0x48,int(n%100));
  for(unsigned i=0;i<8;++i){put(MemArea_X,0x1f8f+i,int(c::censusHandlers[i]));put(MemArea_X,0x1f9e +i,int(c::physicalHandlers[i]));}
  for(unsigned at=0x70000;at<0x75800;++at)put(MemArea_X,at,word());
  for(unsigned graph=0;graph<3;++graph){
   const unsigned root=0x70000+graph*0x100,key=100+graph*10;put(MemArea_X,0x1f64+3*graph,int(root));unsigned at=root;
   const auto emit=[&](unsigned v){put(MemArea_X,at++,int(v));};
   emit(0x800003);emit(0x880004);emit(0xb80005);emit(0xc12345);emit(0xa00000|key);emit(0xa80000|(key+1));
   emit(0x900000|key);emit(0x980000|(key+1));emit(0x900000|key);if(n%3){emit(0xb00003);emit(0xb00004);emit(0xb00003);}
   emit(n%2?0xf83:0x5b702);emit(0xa00000|(key+2));emit(0x900000|(key+2));emit(n%2?0xf8d:0x5b714);
   emit(0xa00000|(key+3));emit(0x900000|(key+3));emit(0xa80000|(key+4));emit(0x980000|(key+4));emit(0x54c22);
  }
 };
 std::uint64_t checks=0;const auto equal=[&](const char* stage,unsigned n,unsigned at,std::int64_t wanted,std::int64_t actual){++checks;if(wanted!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<" native="<<wanted<<" original="<<actual<<std::dec<<'\n';throw std::runtime_error("mismatch");}};
 const std::array<unsigned,7> entries{{0x54c2a,0x54c72,0x54d3f,0x55196,0x551a2,0x551aa,0x551c2}};
 unsigned scenarios=0;
 for(unsigned n=0;n<546;++n){
  setup(n);const unsigned which=n%entries.size();
  if(which==1||which>=5){for(unsigned graph=0;graph<3;++graph){wr(Reg_R4,0x70000+graph*0x100);run(0x54c2a);}resetRegisters();}
  if(which==2){put(MemArea_X,0x54d08,int(n%8));for(unsigned i=0;i<n%8;++i)put(MemArea_X,0x74002+3*i,word());}
  if(which==6){for(unsigned graph=0;graph<2;++graph){wr(Reg_R4,0x70000+graph*0x100);run(0x54c72);}resetRegisters();}
  wr(Reg_R4,0x70000);wr(Reg_M1,n%2?7:0xffffff);put(MemArea_P,0x1e00,0xbf080);put(MemArea_P,0x1e01,int(entries[which]));snapshot();auto native=regs();writes->clear();
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=s::process(s::Entry(which),native,read,*writes);allocation_probe::trackAllocations=false;
  if(status!=s::Status::applied||allocation_probe::allocations){std::cerr<<"native rejected entry="<<std::hex<<entries[which]<<" status="<<unsigned(status)<<'\n';throw std::runtime_error("native rejected");}
  for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);(e.address&0x1000000?y:x)[e.address&0xffffff]=e.value;}
  run(entries[which]);const auto actual=regs();for(unsigned i=0;i<8;++i){equal("R",n,i,native.r[i],actual.r[i]);equal("N",n,i,native.n[i],actual.n[i]);equal("M",n,i,native.m[i],actual.m[i]);}
  equal("X0",n,0,native.x0,actual.x0);equal("X1",n,0,native.x1,actual.x1);equal("Y0",n,0,native.y0,actual.y0);equal("Y1",n,0,native.y1,actual.y1);equal("A",n,0,native.a,actual.a);equal("B",n,0,native.b,actual.b);
  equal("SP",n,0,0,reg(Reg_SP));equal("LA",n,0,0x12345,reg(Reg_LA));equal("LC",n,0,7,reg(Reg_LC));TReg5 sc;dsp.readReg(Reg_SC,sc);equal("SC",n,0,0,sc.var);
  for(unsigned at=0;at<x.size();++at)equal("X",n,at,x[at],get(MemArea_X,at));for(unsigned at=0;at<y.size();++at){equal("Y",n,at,y[at],get(MemArea_Y,at));equal("P",n,at,p[at],get(MemArea_P,at));}
  ++scenarios;
 }
 std::cout<<"PASS native graph census/physical/global CPU registers and four builder storage phases; all eight handler classes, conditional/reuse/reference/global cases, actual linked allocation and full physical P/X/Y scenarios="<<scenarios<<" exact_checks="<<checks<<" native_allocations=0 max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

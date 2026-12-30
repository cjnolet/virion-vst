#include "virion/ti2_modern_chorus_graph.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;namespace c=virion::ti2::modern_chorus;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffffu);};const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x&0xffffffu));};
 [[maybe_unused]] const auto node=[&](unsigned entry,const std::vector<int>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x60000+i,args[i]);put(MemArea_X,0x60000+unsigned(args.size()),0x1ee4);wr(Reg_R3,0x60000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x1ee4&&steps++<2000){dsp.execInterpreter();}if(dsp.getPC().var!=0x1ee4)throw std::runtime_error("node timeout");};
 std::uint64_t checked=0;std::mt19937 rng(780081);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};
 const auto check=[&](const char* label,int actual,int expected,unsigned descriptor){if(actual!=expected){std::cerr<<label<<" descriptor="<<std::hex<<descriptor<<std::dec<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error("constructor mismatch");}++checked;};
 for(unsigned n=0;n<2048;++n)for(unsigned descriptor=0x59000;descriptor<0x5f000;++descriptor){const auto arity=c::arity(descriptor);if(!arity||descriptor==0x5ae68)continue;
  c::Record expected;expected.base=0x65000;for(unsigned i=0;i<c::maximumRecordWords;++i){expected.words[i]=word();put(MemArea_X,expected.base+i,expected.words[i]);}std::array<int,6> args{};for(unsigned i=0;i<*arity;++i){args[i]=word();put(MemArea_X,0x66000+i,args[i]);}
  if(!c::initializeRecord(descriptor,expected,args,*arity))throw std::runtime_error("native constructor rejected");
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R3,expected.base);wr(Reg_R4,0x66000);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,get(MemArea_P,descriptor+1));dsp.setPC(0x1ef0);unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ef2)throw std::runtime_error("constructor timeout");
  for(unsigned i=0;i<c::maximumRecordWords;++i)check("footprint",get(MemArea_X,expected.base+i),expected.words[i],descriptor);TReg24 r3,r4;dsp.readReg(Reg_R3,r3);dsp.readReg(Reg_R4,r4);check("R3",int(r3.var),int(expected.base+expected.count),descriptor);check("R4",int(r4.var),int(0x66000+*arity),descriptor);
 }
 std::cout<<"PASS Modern Chorus constructors exact_words="<<checked<<" max_error=0\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

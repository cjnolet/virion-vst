// Private original-word coefficient graph + audio checker; no firmware included.
#include "virion/ti2_biquad_denominator_resources.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace dsp56k;
namespace native=virion::ti2_filterbank;
int main(int argc,char** argv) {
 try {
  if(argc!=3)throw std::runtime_error("usage: biquad-denominator-check memory.words denominator-tables.bin");
  DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
  Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
  std::ifstream seeds(argv[1]);unsigned area=0,address=0,value=0;
  while(seeds>>std::hex>>area>>address>>value) {
   if(area>2||address>=0x100000||value>0xffffff)throw std::runtime_error("bad seed");
   memory.set(EMemArea(area),address,value);
  }
  if(!seeds.eof())throw std::runtime_error("invalid seed");
  if(memory.get(MemArea_P,0x59674)!=0x60db00||memory.get(MemArea_P,0x596a1)!=0x61db00)
   throw std::runtime_error("original processor anchors differ");
  const auto put=[&](EMemArea a,unsigned p,int32_t w){memory.set(a,p,unsigned(w)&0xffffff);};
  const auto get=[&](EMemArea a,unsigned p){const auto w=memory.get(a,p);return w&0x800000?int32_t(w)-0x1000000:int32_t(w);};
  const auto wr=[&](EReg r,unsigned w){dsp.writeReg(r,TReg24(w));};
  const auto run=[&](unsigned entry,const std::vector<unsigned>& args) {
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
   for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);
   for(unsigned j=0;j<args.size();++j)put(MemArea_X,0x70000+j,int32_t(args[j]));
   put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);
   dsp.setPC(entry);unsigned steps=0;
   while(unsigned(dsp.getPC().var)!=0x71000 && steps++<100000)dsp.execInterpreter();
   if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("original helper did not terminate");
  };
  std::ifstream resource(argv[2],std::ios::binary);
  const auto tables=native::loadBiquadDenominatorTables(resource);
  if(!tables)throw std::runtime_error("bad denominator resource");
  std::mt19937 rng(220595);
  unsigned transfers=0;std::uint32_t hash=2166136261u;
  const std::array<int32_t,15> edges{{-0x800000,-0x7fffff,-1,0,1,15,16,0xfffff,0x100000,0x100001,0x13ffff,0x140000,0x63ffff,0x640000,0x7fffff}};
  for(unsigned rate=0;rate<2;++rate)for(unsigned test=0;test<100000;++test) {
   const int32_t f=test<225?edges[test%15]:int32_t(rng()&0xffffff)-0x800000;
   const int32_t r=test<225?edges[test/15]:int32_t(rng()&0xffffff)-0x800000;
   const int32_t shape=int32_t(rng()&0xffffff)-0x800000;
   const auto actual=native::denominator(f,r,shape,tables->rateWords[rate],*tables);
   if(!actual)throw std::runtime_error("native rejected valid words");
   put(MemArea_Y,0x43,tables->rateWords[rate]);
   put(MemArea_X,0x72000,f);put(MemArea_X,0x72001,r);put(MemArea_X,0x72002,shape);
   run(0x595bd,{0x72000,0x72001,0x72002,0});
   for(unsigned j=0;j<2;++j) {
    const auto got=j?actual->f2:actual->f1;
    const auto expected=get(MemArea_Y,0x3b+j);
    if(got!=expected) {
     std::cerr<<"rate="<<rate<<" test="<<test<<" f="<<f<<" r="<<r<<" axis="<<j<<" actual="<<got<<" expected="<<expected<<'\n';
     throw std::runtime_error("denominator differs");
    }
    hash=(hash^unsigned(got))*16777619u;++transfers;
   }
  }
  std::cout<<"PASS contexts=200000 transfers="<<transfers<<" hash="<<hash<<" max_word_error=0\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}

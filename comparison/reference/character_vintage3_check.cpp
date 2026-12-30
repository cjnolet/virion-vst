#include "virion/ti2_character_vintage3.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
int main(int argc,char**argv){
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;
 auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 auto put=[&](EMemArea a,unsigned p,unsigned v){memory.set(a,p,v&0xffffff);};
 auto run=[&](unsigned entry){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();return unsigned(dsp.getPC().var)==0x1ef2;};
 std::mt19937 rng(660066);unsigned constructorWords=0,audioWords=0,receiverWords=0;
 for(unsigned test=0;test<8192;++test){
  const unsigned base=0x72000+test%7;put(MemArea_X,0x57da3,0x74000);put(MemArea_Y,0x16,1);
  for(unsigned i=0;i<4;++i)put(MemArea_X,0x70000+i,rng()&0xffffff);
  for(unsigned i=0;i<256;++i)put(MemArea_X,base+i,rng()&0xffffff);
  std::array<unsigned,256> audio{};for(unsigned i=0;i<audio.size();++i)audio[i]=memory.get(MemArea_X,base+i);
  wr(Reg_R3,base);wr(Reg_R4,0x70000);
  if(!run(0x5e6b0)||reg(Reg_R3)!=base||reg(Reg_R4)!=0x5e6ba)return 1;
  if(memory.get(MemArea_X,0x74000)!=0x70004||memory.get(MemArea_X,0x74001)!=base||memory.get(MemArea_X,0x74002)!=0||memory.get(MemArea_X,0x74003)!=0x74000)return 1;
  constructorWords+=4;
  if(!run(0x57dc4)||reg(Reg_R3)!=base||reg(Reg_R4)!=0x70004||memory.get(MemArea_X,0x57da3)!=0x74000)return 1;
  for(unsigned i=0;i<audio.size();++i){if(memory.get(MemArea_X,base+i)!=audio[i])return 1;++audioWords;}
 }
 for(unsigned ordinal:{225u,226u})for(unsigned n=0;n<66559;++n){
  const unsigned raw=n<1024?(n<128?n*65536:rng()%0x800000):0x7f0001+n-1024;
  put(MemArea_X,0x76000+0x126,0x77000);put(MemArea_X,0x77002,123);put(MemArea_X,0x77027,0);put(MemArea_X,0x54132,0);put(MemArea_X,0x54133,1);wr(Reg_R1,0x76000);wr(Reg_Y0,raw);
  if(!run(ordinal==225?0x57cce:0x57cd3)||memory.get(MemArea_X,ordinal==225?0x566a7:0x566a8)!=raw)return 1;++receiverWords;
 }
 std::cout<<"PASS original Vintage3 constructors/finalizers=8192 constructorWords="<<constructorWords<<" untouchedWords="<<audioWords<<" receiverWords="<<receiverWords<<" generatedAudioWords=0 historyWords=0 maxError=0\n";
}

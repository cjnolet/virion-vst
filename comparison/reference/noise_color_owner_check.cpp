#include "virion/ti2_noise_color.hpp"
#include "virion/ti2_shared_noise_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace color=virion::ti2::noise_color;
int main(int argc,char**argv) {
 if(argc!=6)return 2;
 const std::array<int,2> actualRates{{std::stoi(argv[4]),std::stoi(argv[5])}};
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto load=[&](const char*p,unsigned a){std::ifstream f(p);unsigned w;while(f>>std::hex>>w)memory.set(MemArea_P,a++,w);return f.eof();};
 if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
 std::ifstream resource(argv[3],std::ios::binary);std::array<std::uint8_t,color::Resources::byteSize> bytes{};
 if(!resource.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return 2;
 const auto parsed=color::Resources::parse(bytes.data(),bytes.size());if(!parsed)return 2;const auto&r=*parsed;
 const auto put=[&](EMemArea a,unsigned p,int v){memory.set(a,p,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};
 const auto wr=[&](EReg a,unsigned v){dsp.writeReg(a,TReg24(v));};
 const auto reg=[&](EReg a){TReg24 value;dsp.readReg(a,value);return int(dsp_lab::sign_extend(unsigned(value.var),24));};
 for(unsigned i=0;i<5;++i)put(MemArea_Y,0x46ac4+i,r.shape[i]);
 for(unsigned i=0;i<64;++i)put(MemArea_Y,0x46cc1+i,r.curve[i]);
 for(unsigned i=0;i<33;++i)put(MemArea_Y,0x46d05+i,r.volume.sustain[i]);
 std::mt19937 rng(570057);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
 std::uint64_t checked=0;unsigned lows=0,highs=0;
 for(unsigned test=0;test<16384;++test) {
  const unsigned frames=64u<<(test%4);int q=int(rng()&0x7fffff),rate=word()/8;
  if(test<512)q=int(test%128)<<16;
  if(test%17==0)q=0x400000;if(test%19==0)q=0x400001;if(test%23==0)q=0x3fffff;if(test%29==0)q=0x7fffff;
  std::array<int,512> input{};for(auto&v:input)v=word();
  color::rt::FixedFirstOrder24Q22State state{word(),word()};
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x72000);wr(Reg_R1,0x70000);wr(Reg_R4,0x70169);wr(Reg_R6,0xc00);wr(Reg_M6,frames-1);
  wr(Reg_Y0,unsigned(q));put(MemArea_Y,0xf,int(frames/2));put(MemArea_Y,0x4856e,int(frames/2));put(MemArea_X,0x484b7,rate);
  put(MemArea_X,0x7200f,state.previousInput);put(MemArea_X,0x72010,state.previousOutput);
  for(unsigned i=0;i<frames;++i)put(MemArea_X,0xc00+i,input[i]);
  const auto c=color::produce(r,q,rate);if(!c)return 4;
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,0x4fe5b);dsp.setPC(0x1ef0);
  bool coeffChecked=false;unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000) {
   if(unsigned(dsp.getPC().var)==(c->highpass?0x503f1u:0x503d0u)) {
    if(reg(Reg_Y0)!=c->feed||reg(Reg_Y1)!=c->feedback){std::cerr<<"coefficient FAIL test="<<test<<" color="<<q<<" rate="<<rate<<" high="<<c->highpass<<" feed="<<reg(Reg_Y0)<<" expected="<<c->feed<<" fb="<<reg(Reg_Y1)<<" expected="<<c->feedback<<'\n';return 1;}
    checked+=2;coeffChecked=true;
   }
   dsp.execInterpreter();
  }
  if(!coeffChecked||unsigned(dsp.getPC().var)!=0x1ef2)return 3;
  if(!color::filter(input.data(),frames,*c,state))return 4;
  for(unsigned i=0;i<frames;++i){++checked;if(get(MemArea_X,0xc00+i)!=input[i]){std::cerr<<"audio FAIL test="<<test<<" high="<<c->highpass<<" index="<<i<<" actual="<<get(MemArea_X,0xc00+i)<<" expected="<<input[i]<<'\n';return 1;}}
  checked+=2;if(get(MemArea_X,0x7200f)!=state.previousInput||get(MemArea_X,0x72010)!=state.previousOutput){std::cerr<<"history FAIL test="<<test<<'\n';return 1;}
  (c->highpass?highs:lows)++;
 }
 unsigned coefficientPrefixes=0;
 for(unsigned test=0;test<524288;++test) {
  const int q=std::array<int,4>{{0,0x3f0000,0x400000,0x7f0000}}[(test/65536)%4]+int(test%65536);
  const auto rate=actualRates[test/262144];
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x72000);wr(Reg_R4,0x70169);wr(Reg_R6,0xc00);wr(Reg_M6,63);wr(Reg_Y0,unsigned(q));
  put(MemArea_X,0x484b7,rate);put(MemArea_Y,0x4856e,32);put(MemArea_Y,0xf,32);
  const auto expected=color::produce(r,q,rate);if(!expected)return 4;
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,0x4fe5b);dsp.setPC(0x1ef0);
  unsigned steps=0;bool reached=false;
  while(steps++<1000) {
   const auto pc=unsigned(dsp.getPC().var);
   if(pc==0x503d0||pc==0x503f1) {
    if((pc==0x503f1)!=expected->highpass||reg(Reg_Y0)!=expected->feed||reg(Reg_Y1)!=expected->feedback) {
     std::cerr<<"fractional coefficient FAIL test="<<test<<" color="<<q<<" rate="<<rate<<'\n';return 1;
    }
    checked+=3;reached=true;break;
   }
   if(pc==0x1ef2)break;
   dsp.execInterpreter();
  }
  if(!reached)return 3;++coefficientPrefixes;
 }
 namespace noise=virion::ti2::shared_noise;
 noise::Owner owner;
 color::rt::FixedFirstOrder24Q22State retainedHistory{};
 unsigned operations[7]{};
 for(unsigned test=0;test<32768;++test) {
  if(test%128==0) {
   noise::Buffer initial;for(auto&v:initial)v=word();
   if(!owner.initialize(initial,word()))return 4;
   retainedHistory={word(),word()};
  }
  const unsigned op=test%7,frames=64u<<((test/7)%4);
  int q=int(rng()&0x7fffff);const auto rate=actualRates[(test/3)%2];
  if(test%13==0)q=0x400000;if(test%17==0)q=0x400001;if(test%19==0)q=0x3fffff;
  if(test%23==0)q=0;if(test%29==0)q=0x7fffff;
  const auto amount=op==5?0:(test%4?*color::amount(r,int(rng()&0x7fffff)):word());
  const unsigned graph=op==3||((op==4)&&(test&1))?0x50201:0xa92,callback=op==4?0x6bc:0x685;
  noise::Buffer x{},y{};for(auto&v:x)v=word();for(auto&v:y)v=word();
  color::Scratch scratch{0x70169,word(),int(1+rng()%256)};
  const auto oldHalf=scratch.halfFrames4856E;
  for(unsigned i=0;i<512;++i){put(MemArea_X,0x4c000+i,owner.cells()[i]);put(MemArea_X,0xc00+i,x[i]);put(MemArea_Y,0xc00+i,y[i]);}
  put(MemArea_Y,0x46ac3,owner.output46AC3());put(MemArea_X,0x7200f,retainedHistory.previousInput);put(MemArea_X,0x72010,retainedHistory.previousOutput);
  put(MemArea_X,0x70013,amount);put(MemArea_Y,0x7017c,q);put(MemArea_X,0x70020,int(graph));put(MemArea_X,0x70009,int(callback));
  put(MemArea_X,0x484b7,rate);put(MemArea_Y,0x4847a,scratch.interpolationY4847A);put(MemArea_Y,0xe,0);
  put(MemArea_Y,0x55fd9,int(frames));put(MemArea_Y,0x4856e,oldHalf);put(MemArea_X,0xf,int(frames));put(MemArea_Y,0xf,int(frames/2));
  put(MemArea_Y,2,0x72000);put(MemArea_X,2,0x73000);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,0x70000);wr(Reg_R4,0x70169);wr(Reg_R2,0x4c000);wr(Reg_R6,0xc00);wr(Reg_M6,frames-1);wr(Reg_Y0,unsigned(q));
  unsigned entry=0;
  if(op==6) {
   entry=0x922;
   if(!owner.randomizeFilterSeed())return 4;
  } else if(op==0) {
   entry=0x4fe33;
   if(!owner.generateShared(r,frames,q,rate,retainedHistory,scratch))return 4;
  } else if(op==1) {
   entry=0x4fe48;
   if(!owner.coloredVector(r,frames,q,rate,retainedHistory,false,x,scratch))return 4;
  } else {
   entry=0x4fdf2;
   if(!owner.mix(r,frames,amount,q,rate,graph,callback,retainedHistory,x,y,scratch))return 4;
  }
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=0x1ef2)return 3;
  const auto check=[&](const char*name,unsigned index,int actual,int expected){++checked;if(actual==expected)return true;std::cerr<<"full FAIL test="<<test<<" op="<<op<<" color="<<q<<" rate="<<rate<<" field="<<name<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
  for(unsigned i=0;i<512;++i)if(!check("noise",i,get(MemArea_X,0x4c000+i),owner.cells()[i])||!check("X",i,get(MemArea_X,0xc00+i),x[i])||!check("Y",i,get(MemArea_Y,0xc00+i),y[i]))return 1;
  if(!check("historyInput",0,get(MemArea_X,0x7200f),retainedHistory.previousInput)||!check("historyOutput",0,get(MemArea_X,0x72010),retainedHistory.previousOutput)||
     !check("phasePublication",0,get(MemArea_Y,0x46ac3),owner.output46AC3())||!check("lookupScratch",0,get(MemArea_Y,0x4847a),scratch.interpolationY4847A)||
     !check("halfVector",0,get(MemArea_Y,0x4856e),scratch.halfFrames4856E)||!check("sourceSelector",0,get(MemArea_Y,0xe),scratch.sourceSelectorWrite.value_or(0)))return 1;
  ++operations[op];
 }
 for(unsigned test=0;test<131072;++test) {
  const int q=test<65536?0x7f0000+int(test):test<65664?int(test-65536)<<16:int(rng()&0x7fffff);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,0x70000);wr(Reg_R4,0x70169);
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(unsigned(q))<<24));
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,0x4fe8d);dsp.setPC(0x1ef0);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();
  const auto expected=color::amount(r,q);
  ++checked;if(!expected||unsigned(dsp.getPC().var)!=0x1ef2||get(MemArea_X,0x70013)!=*expected){std::cerr<<"amount FAIL q="<<q<<" actual="<<get(MemArea_X,0x70013)<<" expected="<<expected.value_or(-1)<<'\n';return 1;}
 }
 std::cout<<"PASS shared_visits=32768 global="<<operations[0]<<" colored="<<operations[1]<<" mix="<<operations[2]<<" split="<<operations[3]<<" reused="<<operations[4]<<" zero="<<operations[5]<<" initializer="<<operations[6]<<"\n";
 std::cout<<"PASS coefficient_prefixes="<<coefficientPrefixes<<" exact_fraction_ranges=4 rates=2\n";
 std::cout<<"PASS vectors=16384 low="<<lows<<" high="<<highs<<" amount_receivers=131072 words="<<checked<<" max_word_error=0 seed=570057\n";
}

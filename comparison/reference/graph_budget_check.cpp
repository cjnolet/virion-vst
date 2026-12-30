#include "virion/ti2_graph_budget.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace g=virion::ti2::graph_budget;
int main(int argc,char** argv){
 if(argc!=2)return 2;
 DefaultMemoryValidator v;Peripherals56362 px;Peripherals56367 py;
 Memory memory(v,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream file(argv[1]);unsigned area,address,value;
 while(file>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 auto wr=[&](EReg r,unsigned w){dsp.writeReg(r,TReg24(w));};
 auto rr=[&](EReg r){std::int64_t n=0;dsp.readRegToInt(r,n);return std::uint64_t(n);};
 auto put=[&](EMemArea a,unsigned at,g::Word w){memory.set(a,at,unsigned(w)&0xffffffu);};
 auto get=[&](EMemArea a,unsigned at){return g::Word(dsp_lab::sign_extend(memory.get(a,at),24));};
 auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 auto run=[&](unsigned start,unsigned stop){dsp.setPC(start);for(unsigned n=0;n<2000;++n){if(unsigned(dsp.getPC().var)==stop)return true;dsp.execInterpreter();}std::cerr<<"timeout "<<std::hex<<start<<" "<<dsp.getPC().var<<std::dec<<'\n';return false;};
 auto accumulator=[&](){return dsp_lab::sign_extend((rr(Reg_A2)<<48)|(rr(Reg_A1)<<24)|rr(Reg_A0),56);};
 auto setAccumulator=[&](std::int64_t a){wr(Reg_A0,unsigned(a)&0xffffff);wr(Reg_A1,unsigned(std::uint64_t(a)>>24)&0xffffff);dsp.writeReg(Reg_A2,TReg8(unsigned(std::uint64_t(a)>>48)&255));};
 std::array<g::Word,9> originalThreshold{};for(unsigned i=0;i<9;++i)originalThreshold[i]=get(MemArea_Y,0x548e1+i);
 std::mt19937 rng(370037);unsigned count=0;
 auto randomWord=[&](){return g::Word(dsp_lab::sign_extend(rng()&0xffffff,24));};
 constexpr unsigned addresses[]{0x548ce,0x548cf,0x548d0,0x548d1,0x548d2,0x548d3,0x548d4,0x548d6,0x548d8,0x548d9,0x548da,0x548db,0x548dc,0x548dd,0x543ce,0x545fb,0x5413c,0x548df,0x548e0};
 auto fields=[](g::State& s){return std::array<g::Word*,19>{{&s.net,&s.target,&s.base,&s.rise,&s.filtered,&s.total,&s.governor,&s.limit,&s.busy,&s.reconstruct,&s.retired,&s.extra,&s.previousCost,&s.cost,&s.workLimit,&s.cursor,&s.mode,&s.fastCoefficient,&s.slowCoefficient}};};
 auto save=[&](g::State s){auto f=fields(s);for(unsigned i=0;i<f.size();++i)put(MemArea_X,addresses[i],*f[i]);};
 auto compare=[&](g::State s,unsigned test){auto f=fields(s);for(unsigned i=0;i<f.size();++i)if(get(MemArea_X,addresses[i])!=*f[i]){std::cerr<<"case "<<test<<" field "<<std::hex<<addresses[i]<<std::dec<<" got "<<get(MemArea_X,addresses[i])<<" expected "<<*f[i]<<'\n';return false;}return true;};
 auto state=[&](){g::State s;auto f=fields(s);for(auto p:f)*p=randomWord();s.fastCoefficient=g::Word(rng()%0x400000);s.slowCoefficient=g::Word(rng()%0x400000);return s;};
 for(unsigned n=0;n<32768;++n){
  auto s=state();g::Inputs in{randomWord(),randomWord(),randomWord(),randomWord()};save(s);reset();put(MemArea_X,0x55248,in.measuredLoad);put(MemArea_X,0x545fc,in.background);
  if(!run(0x548fa,0x54902))return 2;setAccumulator(std::int64_t(in.meterAtService)*g::one);
  if(!run(0x54904,0x54909))return 2; if(!run(0x54909,0x54915)||!g::begin(s,in)||!compare(s,n)){std::cerr<<"begin "<<in.measuredLoad<<" "<<in.background<<" "<<in.meterAtService<<" net "<<s.net<<" slow "<<s.slowCoefficient<<"\n";return 1;}++count;
 }
 for(unsigned n=0;n<32768;++n){
  auto s=state();s.governor=g::Word(rng()%0x300000);const auto head=g::Word(rng()&0xfffff);save(s);put(MemArea_X,0x54131,head);reset();
  const auto result=g::low(s,head);if(!result.applied)return 2;
  if(!run(0x5491a,result.continueHigh?0x54953:0x5494c))return 2;
  if(result.continueHigh&&!run(0x54955,0x5495c))return 2;
  if(!compare(s,32768+n))return 1;++count;
 }
 for(unsigned n=0;n<32768;++n){
  auto s=state();save(s);reset();const auto pressure=g::high(s);
  if(!run(0x5495c,0x54991)||!pressure||!compare(s,65536+n))return 1;
  if(accumulator()!=*pressure){std::cerr<<"wide pressure "<<n<<" got "<<accumulator()<<" expected "<<*pressure<<'\n';return 1;}++count;
 }
 for(unsigned n=0;n<32768;++n){
  auto s=state();save(s);reset();const auto pressure=std::int64_t(randomWord())*g::one+(rng()&0xffffff);setAccumulator(pressure);
  if(!run(0x54999,0x549a6)||!g::finishHigh(s,pressure)||!compare(s,98304+n))return 1;++count;
 }
 for(unsigned n=0;n<40960;++n){
  auto s=state();s.net=g::Word(rng()%0x800000);std::array<g::Word,9> table{};for(unsigned i=0;i<9;++i){table[i]=n<32768?randomWord():originalThreshold[i];put(MemArea_Y,0x548e1+i,table[i]);}
  const auto cooldown=n%3==0?0:randomWord();save(s);put(MemArea_X,0x54144,cooldown);put(MemArea_Y,0x16,1);reset();
  const auto result=g::tail(s,cooldown,table);if(!run(0x549a6,0x549e6)||!result.applied||!compare(s,131072+n))return 1;
  if(result.qualityRequest&&get(MemArea_X,0x56267)!=9)return 1;++count;
 }
 for(unsigned n=0;n<32768;++n){auto s=state();save(s);reset();if(!run(0x549e7,0x549f8)||!g::resetAccounting(s)||!compare(s,163840+n))return 1;++count;}
 for(unsigned n=0;n<32768;++n){
  auto s=state();const auto current=g::Word(rng()%0x800000),fallback=g::Word(rng()%0x800000),mult=g::Word(rng()%2048),first=randomWord(),second=randomWord();
  save(s);put(MemArea_X,0x1f5b,current);put(MemArea_X,0x1f59,fallback);put(MemArea_X,0x1f3d,mult);put(MemArea_X,0x1f55,first);put(MemArea_X,0x1f57,second);reset();
  if(!run(0x549f9,0x54a19)||!g::accountProgram(s,current,fallback,mult,first,second)||!compare(s,196608+n))return 1;++count;
 }
 for(unsigned n=0;n<32768;++n){
  g::RingMeter meter;meter.peak55249=randomWord();
  const auto read=g::Word(0x4a000+rng()%8192),bank=g::Word(rng()%64);
  const unsigned pointer=0x4a000+unsigned(bank)*32+rng()%8192;
  auto distance=std::int64_t(pointer)-bank*32-read-2048;if(distance<0)distance+=8192;
  if(distance<0||distance>=8192){--n;continue;}
  reset();wr(Reg_R7,pointer);put(MemArea_Y,0x55247,read);put(MemArea_X,0x5524a,bank);put(MemArea_X,0x55249,meter.peak55249);
  const auto expected=meter.observe(pointer,read,bank);
  if(!expected||!run(0x55267,0x55283)||accumulator()!=*expected*g::one||get(MemArea_X,0x55249)!=meter.peak55249){std::cerr<<"ring "<<n<<" got "<<accumulator()/g::one<<" expected "<<(expected?*expected:-1)<<'\n';return 1;}++count;
  auto advanced=read;if(!meter.advance(advanced)||!run(0x55284,0x55292)||get(MemArea_Y,0x55247)!=advanced||get(MemArea_X,0x55249)!=0)return 1;++count;
 }
 std::cout<<"PASS original graph governor/accounting "<<count<<" cases\n";
}

// Component oracle: actual OsTIrus interpreter, no native audio claim.
#include "virion/ti2_musical_clock.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace s=virion::ti2_control_smooth;
int main(int argc,char** argv){
 if(argc!=3)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto load=[&](const char* path,unsigned address){std::ifstream f(path);unsigned w;while(f>>std::hex>>w)memory.set(MemArea_P,address++,w);return f.eof();};
 if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x5319c)!=0x5ef000)return 2;
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto prepare=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 const auto run=[&](unsigned start,unsigned stop=0u){prepare();dsp.setPC(start);for(unsigned n=0;n<1000;++n){const auto pc=unsigned(dsp.getPC().var);TReg24 sp;dsp.readReg(Reg_SP,sp);if(pc==stop||(memory.get(MemArea_P,pc)==0xc&&sp.var==0))return true;dsp.execInterpreter();}return false;};
 const auto set=[&](EMemArea area,unsigned address,std::int32_t v){memory.set(area,address,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned address){return std::int32_t(dsp_lab::sign_extend(memory.get(area,address),24));};
 std::mt19937 rng(0x5319c);unsigned checks=0;
 for(unsigned i=0;i<100000;++i){
  const auto raw=[&](){return std::int32_t(dsp_lab::sign_extend(rng()&0xffffff,24));};
  s::MusicalProducerInput in{raw(),rng()&0xffffff,raw(),raw(),i<50000?1:raw(),raw()};
  s::MusicalProducerState state{raw(),raw(),raw(),raw(),raw()};
  if(i%5==0)state.secondaryReset=-1;
  if(i%5==1)state.secondaryReset=0;
  if(i%5==2){state.secondaryReset=-65536;state.secondaryPhase=0;}
  if(i%7==0)in.transportWord=0;
  if(i<16){in={0,0,0,0,1,0};state={0,0,-0x800000,0,0};}
  const auto before=state;
  set(MemArea_Y,0x53eb7,in.phaseHigh);set(MemArea_Y,0x53eb8,in.phaseLow);
  set(MemArea_Y,0x53ec0,in.rateWord);set(MemArea_Y,0x5586b,in.scaleWord);set(MemArea_Y,0x16,in.unitWord);
  set(MemArea_X,0x53eba,in.transportWord);set(MemArea_Y,0x48574,state.pulseHistory);
  set(MemArea_X,0xb57,state.secondaryPhase);set(MemArea_Y,0xb57,state.secondaryReset);set(MemArea_Y,0x48573,state.subdivision);
  if(!run(0x5319c)||!run(0x53141))return 2;
  const auto output=s::produceMusicalClock(state,in);if(!output)return 2;
  const std::int32_t actual[]{get(MemArea_X,0xb54),get(MemArea_Y,0x48574),get(MemArea_X,0xb57),get(MemArea_Y,0xb57),get(MemArea_Y,0x48573)};
  const std::int32_t expected[]{output->pulse,state.pulseHistory,state.secondaryPhase,state.secondaryReset,state.subdivision};
  for(unsigned j=0;j<5;++j){if(actual[j]!=expected[j]){
   std::cerr<<"mismatch row "<<i<<" field "<<j<<" actual "<<actual[j]<<" expected "<<expected[j]<<" in "<<in.phaseHigh<<' '<<in.phaseLow<<' '<<in.rateWord<<' '<<in.scaleWord<<' '<<in.unitWord<<' '<<in.transportWord<<" state "<<before.pulseHistory<<' '<<before.secondaryPhase<<' '<<before.secondaryReset<<' '<<before.subdivision<<'\n';return 1;}++checks;}
 }
 unsigned phaseChecks=0;
 for(unsigned i=0;i<20000;++i){
  const auto randomPhase=[&](){return dsp_lab::sign_extend((std::uint64_t(rng())<<16 | (rng()&0xffff))&0xffffffffffff,48);};
  s::MusicalPhaseState phase{randomPhase(),randomPhase(),std::int32_t(dsp_lab::sign_extend(rng()&0xffffff,24)),0};
  const auto setPair=[&](unsigned address,std::int64_t value){set(MemArea_Y,address,std::int32_t(dsp_lab::sign_extend((std::uint64_t(value)>>24)&0xffffff,24)));set(MemArea_Y,address+1,std::int32_t(value&0xffffff));};
  setPair(0x53eb7,phase.tracked);setPair(0x53eb5,phase.target);set(MemArea_Y,0x53ebf,phase.nominalRate);
  if(!run(0x53ed0,0x53ef6)||!s::advanceMusicalPhase(phase))return 2;
  const auto getPair=[&](unsigned address){return std::int64_t(get(MemArea_Y,address))*0x1000000+memory.get(MemArea_Y,address+1);};
  if(getPair(0x53eb7)!=phase.tracked||getPair(0x53eb5)!=phase.target||get(MemArea_Y,0x53ec0)!=phase.rateWord){
   std::cerr<<"phase mismatch row "<<i<<" tracked "<<getPair(0x53eb7)<<' '<<phase.tracked<<" target "<<getPair(0x53eb5)<<' '<<phase.target<<" rate "<<get(MemArea_Y,0x53ec0)<<' '<<phase.rateWord<<'\n';return 1;}
  phaseChecks+=5;
 }
 unsigned tempoChecks=0;
 for(unsigned raw=0;raw<=0x7f0000;raw+=8192){
  const auto expected=s::singleTempoCoordinate(std::int32_t(raw),get(MemArea_P,0x53f7f),get(MemArea_P,0x53f80));
  wr(Reg_Y0,raw);if(!run(0x53f50,0x53f55)||!expected)return 2;
  TReg24 word;dsp.readReg(Reg_Y0,word);
  if(std::int32_t(dsp_lab::sign_extend(word.var,24))!=*expected){std::cerr<<"tempo coordinate mismatch "<<raw<<'\n';return 1;}++tempoChecks;
  for(unsigned row:{0x4f05au,0x4f05eu})for(std::int32_t ratio:{0x400000,0x466666,0x3a2e8c}){
   const auto nominal=s::internalMusicalRate(*expected,get(MemArea_P,row),ratio);if(!nominal)return 2;
   set(MemArea_Y,0x44,get(MemArea_P,row));set(MemArea_Y,0x53f82,ratio);wr(Reg_Y0,unsigned(*expected)&0xffffff);
   if(!run(0x53f62,0x53f6f))return 2;dsp.readReg(Reg_Y0,word);
   if(std::int32_t(dsp_lab::sign_extend(word.var,24))!=*nominal){std::cerr<<"nominal rate mismatch "<<raw<<'\n';return 1;}++tempoChecks;
  }
 }
 unsigned lifecycleChecks=0;
 for(unsigned i=0;i<20000;++i){
  const auto raw=[&](){return std::int32_t(dsp_lab::sign_extend(rng()&0xffffff,24));};
  const auto current=raw(),target=raw(),span=raw();
  set(MemArea_X,0x5586b,current);set(MemArea_X,0x5413b,target);set(MemArea_Y,0x2a,span);
  if(!run(0x5586e,0x55886))return 2;
  if(get(MemArea_X,0x5586b)!=*s::nextMusicalScale(current,target,span)){std::cerr<<"scale mismatch "<<i<<'\n';return 1;}++lifecycleChecks;
  const auto counter=i<2?-0x800000:raw();wr(Reg_R1,0x10000);set(MemArea_X,0x10099,counter);
  if(!run(0x514de,0x514ea))return 2;s::MusicalProducerState state;
  if(!s::latchMusicalPrimary(state,counter)||state.primaryReset!=get(MemArea_X,0x46eaf)){std::cerr<<"primary latch mismatch "<<i<<'\n';return 1;}++lifecycleChecks;
  if(i<16){set(MemArea_X,0xb57,raw());set(MemArea_Y,0xb57,raw());if(!run(0x5313a))return 2;
   s::resetMusicalSecondary(state);if(get(MemArea_X,0xb57)!=state.secondaryPhase||get(MemArea_Y,0xb57)!=state.secondaryReset)return 1;lifecycleChecks+=2;
   set(MemArea_X,0x46eaf,raw());if(!run(0x5635e,0x56361))return 2;s::clearMusicalPrimary(state);if(get(MemArea_X,0x46eaf)!=state.primaryReset)return 1;++lifecycleChecks;}
 }
 unsigned sequenceChecks=0;
 s::MusicalPhaseState phase; s::MusicalProducerState producer;s::resetMusicalSecondary(producer);std::int32_t scale=1023;
 set(MemArea_Y,0x53eb7,0);set(MemArea_Y,0x53eb8,0);set(MemArea_Y,0x53eb5,0);set(MemArea_Y,0x53eb6,0);
 set(MemArea_Y,0x48574,0);set(MemArea_X,0xb57,0);set(MemArea_Y,0xb57,-65536);set(MemArea_Y,0x48573,0);set(MemArea_X,0x46eaf,0);set(MemArea_X,0x53eba,0);
 set(MemArea_Y,0x16,1);set(MemArea_X,0x5586b,scale);
 for(unsigned tick=0;tick<8192;++tick){
  if(tick%64==0){
   const auto coordinate=s::singleTempoCoordinate(std::int32_t((tick/64)*65536),get(MemArea_P,0x53f7f),get(MemArea_P,0x53f80));
   phase.nominalRate=*s::internalMusicalRate(*coordinate,get(MemArea_P,0x4f05e),0x400000);
   set(MemArea_Y,0x53ebf,phase.nominalRate);
  }
  if(tick%97==0){wr(Reg_R1,0x10000);set(MemArea_X,0x10099,-1);if(!run(0x514de,0x514ea))return 2;s::latchMusicalPrimary(producer,-1);}
  if(!run(0x53ed0,0x53ef6)||!run(0x5319c)||!run(0x53141))return 2;
  const auto output=s::advanceAndProduceMusicalClock(phase,producer,scale,1,0);if(!output)return 2;
  const std::int32_t actual[]{get(MemArea_X,0xb54),get(MemArea_Y,0x48574),get(MemArea_X,0xb57),get(MemArea_Y,0xb57),get(MemArea_Y,0x48573),get(MemArea_Y,0x53ec0),get(MemArea_X,0x46eaf)};
  const std::int32_t expected[]{output->pulse,producer.pulseHistory,output->secondaryReset,producer.secondaryReset,producer.subdivision,phase.rateWord,output->primaryReset};
  for(unsigned j=0;j<7;++j){if(actual[j]!=expected[j]){std::cerr<<"sequence mismatch tick "<<tick<<" field "<<j<<'\n';return 1;}++sequenceChecks;}
  const auto target=std::int32_t(192+(tick%1536));const auto span=std::int32_t(64u<<(tick%5));
  set(MemArea_X,0x5413b,target);set(MemArea_Y,0x2a,span);if(!run(0x5586e,0x55886))return 2;
  scale=*s::nextMusicalScale(scale,target,span);
  if(scale!=get(MemArea_X,0x5586b))return 1;++sequenceChecks;
  if(!run(0x5635e,0x56361))return 2;s::clearMusicalPrimary(producer);
 }
 std::cout<<"PASS: "<<checks<<" original producer output/history words, "<<phaseChecks<<" phase tracker words, "<<tempoChecks<<" tempo mapping/rate words, "<<lifecycleChecks<<" lifecycle words, "<<sequenceChecks<<" ordered sequence words\n";
}

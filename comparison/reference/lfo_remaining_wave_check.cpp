#include "virion/ti2_lfo_clock_owner.hpp"
#include "virion/ti2_lfo_control_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace lc=virion::ti2::lfo_clock;namespace lw=virion::ti2::lfo_words;
namespace lo=virion::ti2::lfo_clock_owner;namespace pc=virion::ti2::part_control;
namespace controls=virion::ti2::lfo_control;namespace so=virion::ti2::source_owner;
int main(int argc,char** argv){
 if(argc!=5)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;
 while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 if(!seed.eof())return 2;
 const auto put=[&](EMemArea a,unsigned at,std::int64_t v){memory.set(a,at,unsigned(v)&0xffffffu);};
 const auto get=[&](EMemArea a,unsigned at){return lw::wrap(memory.get(a,at));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return lw::wrap(v.var);};
 lw::Resources resources;std::ifstream waveFile(argv[4]);
 if(!lw::loadResources(waveFile,resources)||!resources.extended)return 2;
 const auto bytes=[](const char* path){std::ifstream f(path,std::ios::binary);return std::vector<std::uint8_t>{std::istreambuf_iterator<char>(f),{}};};
 auto raw=bytes(argv[2]);const auto controlResources=controls::Resources::parse(raw.data(),raw.size());raw=bytes(argv[3]);
 const auto metadata=virion::ti2_control_receivers::Metadata::parse(raw.data(),raw.size());
 controls::Owner control;if(!controlResources||!metadata||!control.initialize(*controlResources))return 2;
 std::mt19937 rng(480051);std::uint64_t compared=0;
 lw::State continued;lc::DescriptorState continuedDescriptor;
 for(unsigned test=0;test<131072;++test){
  const bool shared=test&1;const unsigned sx=shared?0x7401e:0x50,sy=shared?0x74187:0x50;
  lw::State s{lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng())};
  lw::Descriptor d{lw::wrap(rng()),std::array<unsigned,7>{{0x4f51a,0x334,0x4f525,0x4f4eb,0x4f549,0x4f55c,0x4f579}}[test%7],lw::wrap(rng()),std::int32_t(rng()&0x7fffff),unsigned((test/3)%8)<<16,0};
  if(test%13==0)d.contour=std::array<std::int32_t,9>{{0,1,0x3fffff,0x400000,0x400001,0x7dffff,0x7e0000,0x7ffffe,0x7fffff}}[(test/13)%9];
  d.clock=test%17==0?0:std::int32_t(1+rng()%256);
  if(d.waveform==0x4f579)d.flags|=test%64;
  lw::SourceContext input{lw::wrap(rng())};put(MemArea_X,0x4c000,input.noise4C000);
  lc::DescriptorState ds{test%4?std::int32_t(rng()%259)-1:0,lw::wrap(rng())};
  if(test%64){s=continued;ds=continuedDescriptor;}
  lc::ServiceInput c{lw::wrap(rng()),test%3?0xc00u:0x74100u,input};
  lc::CountdownInput clock{test%7?0x50000:0x40000,std::int32_t(test%3==0),std::int32_t(test%5==0),std::int32_t(test%7==0),std::int32_t(rng()%24)};
  if(test%23==0)clock={lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng())};
  unsigned shift=test%8;
  if(test%257==0){
   s.rateBasis=s.phaseHistory=s.phase=(test/257)%2?0x7fffff:-0x800000;
   d.rate=0x7fffff;d.clock=0;shift=7;
   if((test/257)%4<2)d.flags|=0x20000u;else d.flags&=~0x20000u;
  }
  put(MemArea_X,sx,s.rateBasis);put(MemArea_Y,sy,s.unusedY0);put(MemArea_X,sx+1,s.phase);put(MemArea_Y,sy+1,s.phaseHistory);put(MemArea_X,sx+2,s.waveHistory);put(MemArea_Y,sy+2,s.randomHistory);
  put(MemArea_X,0x74019,d.rate);put(MemArea_X,0x7401a,d.waveform);put(MemArea_X,0x7401c,ds.countdown);put(MemArea_X,0x7401d,ds.coefficient);
  put(MemArea_Y,0x74182,d.contour);put(MemArea_Y,0x74183,d.flags);put(MemArea_Y,0x74184,d.offset);put(MemArea_Y,0x74185,d.clock);
  put(MemArea_X,0x1f74,c.tempo1F74);put(MemArea_X,0x1f3b,clock.dispatch1F3B);put(MemArea_X,0xb54,clock.pulseB54);put(MemArea_X,0x46eaf,clock.primary46EAF);put(MemArea_X,0xb57,clock.secondaryB57);put(MemArea_Y,0x48573,clock.subdivision48573);put(MemArea_Y,0x4856b,shift);
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));
  for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,sx);wr(Reg_R1,shared?0x74019:0x74038);wr(Reg_R6,c.executingR6);wr(Reg_N1,0);
  put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,shared?0x2fc:0x35c);dsp.setPC(0x20000);
  unsigned instructions=0;while(dsp.getPC().var!=0x20002&&instructions++<1024)dsp.execInterpreter();
  const auto output=shared?lc::serviceSharedDescriptor(s,ds,d,clock,c,shift,resources):lc::service(s,d,ds,c,shift,resources);
  if(!output||dsp.getPC().var!=0x20002){std::cerr<<"reject/timeout "<<test<<'\n';return 1;}
  const std::array<std::int32_t,9> expected{{s.rateBasis,s.unusedY0,s.phase,s.phaseHistory,s.waveHistory,s.randomHistory,output->bipolar,output->unipolar,ds.countdown}};
  const std::array<std::int32_t,9> actual{{get(MemArea_X,sx),get(MemArea_Y,sy),get(MemArea_X,sx+1),get(MemArea_Y,sy+1),get(MemArea_X,sx+2),get(MemArea_Y,sy+2),reg(Reg_A1),reg(Reg_B1),get(MemArea_X,0x7401c)}};
  continued=s;continuedDescriptor=ds;
  for(unsigned i=0;i<expected.size();++i){++compared;if(expected[i]!=actual[i]){std::cerr<<"mismatch "<<test<<" shared="<<shared<<" word="<<i<<" expected="<<expected[i]<<" actual="<<actual[i]<<" clock="<<d.clock<<" flags="<<d.flags<<" phase="<<s.phase<<" countdown="<<ds.countdown<<'\n';return 1;}}
 }
 for(unsigned test=0;test<32768;++test){
  lw::State s{lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng())};
  lw::State peer{lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng()),lw::wrap(rng())};
  lw::Descriptor d{std::int32_t(rng()&0x7fffff),std::array<unsigned,7>{{0x4f51a,0x334,0x4f525,0x4f4eb,0x4f549,0x4f55c,0x4f579}}[test%7],0,std::int32_t(rng()&0x7fffff),unsigned((test/3)%8)<<16,test%2?std::int32_t(1+rng()%256):0};
  if(test%7==0)d.flags|=0x800000u;
  if(test%11==0)d.flags=rng()&0xffffffu;
  if(d.waveform==0x4f579)d.flags=(d.flags&0xff0000u)|(test%64);
  lw::SourceContext input{lw::wrap(rng())};put(MemArea_X,0x4c000,input.noise4C000);
  lw::Initialization c;c.trigger=test%17==0?-1:std::int32_t(test%2);c.voiceControl=std::int32_t(test%3)-1;
  c.noteSource=std::int32_t(rng()&0x7fffff);c.keyfollowSource=std::int32_t(rng()&0x7fffff);c.keyfollowDepth=std::int32_t(rng()&0x3fffff);c.partMode=std::array<std::int32_t,12>{{0,1,2,3,0xffff,0x10000,0x10001,0x1ffff,0x20000,0x20001,0x7fffff,-1}}[test%12];c.jitter=lw::wrap(rng());
  c.priorPhase=lw::wrap(rng());c.initialPhase=lw::wrap(rng());c.initialPhaseHistory=lw::wrap(rng());c.initialWaveHistory=lw::wrap(rng());c.initialRandomHistory=lw::wrap(rng());
  lc::SharedCopy shared{&peer,lw::wrap(rng())};
  const auto setState=[&](unsigned at,const lw::State& v){put(MemArea_X,at,v.rateBasis);put(MemArea_Y,at,v.unusedY0);put(MemArea_X,at+1,v.phase);put(MemArea_Y,at+1,v.phaseHistory);put(MemArea_X,at+2,v.waveHistory);put(MemArea_Y,at+2,v.randomHistory);};
  setState(0x50,s);setState(0x109,peer);
  put(MemArea_X,0x74019,d.rate);put(MemArea_X,0x7401a,d.waveform);put(MemArea_Y,0x74182,d.contour);put(MemArea_Y,0x74183,d.flags);put(MemArea_Y,0x74184,0);put(MemArea_Y,0x74185,d.clock);put(MemArea_Y,0x74186,c.keyfollowDepth);
  put(MemArea_X,0x7401f,c.initialPhase);put(MemArea_Y,0x74188,c.initialPhaseHistory);put(MemArea_X,0x74020,c.initialWaveHistory);put(MemArea_Y,0x74189,c.initialRandomHistory);put(MemArea_Y,0x74179,shared.phaseOffset);
  put(MemArea_X,0x74150,c.partMode);put(MemArea_X,0x74030,c.keyfollowSource);put(MemArea_X,0x49238,c.trigger);put(MemArea_X,0x4923a,c.jitter);put(MemArea_X,3,c.noteSource);put(MemArea_Y,0x77,c.voiceControl);put(MemArea_X,0x77,0x100);put(MemArea_Y,0x75,c.priorPhase);
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x47);wr(Reg_R1,0x74038);wr(Reg_R4,0x741a1);wr(Reg_N0,9);
  put(MemArea_P,0x20001,0x360);dsp.setPC(0x20000);unsigned instructions=0;while(dsp.getPC().var!=0x20002&&instructions++<1024)dsp.execInterpreter();
  if(!lc::initialize(s,d,c,resources,shared,&input)||dsp.getPC().var!=0x20002){std::cerr<<"init reject/timeout "<<test<<'\n';return 1;}
  for(unsigned p=0;p<2;++p){const unsigned at=p?0x109:0x50;const auto& v=p?peer:s;
   const std::array<std::int32_t,6> expected{{v.rateBasis,v.unusedY0,v.phase,v.phaseHistory,v.waveHistory,v.randomHistory}};
   const std::array<std::int32_t,6> actual{{get(MemArea_X,at),get(MemArea_Y,at),get(MemArea_X,at+1),get(MemArea_Y,at+1),get(MemArea_X,at+2),get(MemArea_Y,at+2)}};
   for(unsigned i=0;i<6;++i){++compared;if(expected[i]!=actual[i]){std::cerr<<"init mismatch "<<test<<" peer="<<p<<" word="<<i<<" expected="<<expected[i]<<" actual="<<actual[i]<<" flags="<<d.flags<<" clock="<<d.clock<<" control="<<c.voiceControl<<" prior="<<c.priorPhase<<" initial="<<c.initialPhase<<" mode="<<c.partMode<<'\n';return 1;}}
  }
 }
 pc::PartSnapshot part;part.originalR1=0x74040;lo::SharedGlobals globals;
 for(unsigned test=0;test<8192;++test){
  if(test%64==0){
   for(unsigned i=0;i<pc::PartSnapshot::count;++i){part.x[i]=lw::wrap(rng());part.y[i]=lw::wrap(rng());}
   part.x[0x40+0x115]=test%3?0:1;
   for(unsigned lane=0;lane<3;++lane){const unsigned index=unsigned(lo::base(lane)+0x40);
    part.x[index+1]=std::int32_t(std::array<unsigned,7>{{0x4f51a,0x334,0x4f525,0x4f4eb,0x4f549,0x4f55c,0x4f579}}[(test/64+lane)%7]);
    part.y[index]=std::int32_t(rng()&0x7fffff);part.y[index+1]=std::int32_t((rng()%8)<<16);
    if(part.x[index+1]==0x4f579)part.y[index+1]|=std::int32_t((test/64+lane)%64);part.y[index+3]=test%5?std::int32_t(1+rng()%24):0;
   }
  }
  globals.originalX0=part.originalR1;globals.activePartY48468=test%7?std::int32_t(part.originalR1):0xc00;
  globals.transportX53EBA=test%3?0:1;globals.selectorX4F1C3=test%2?0x20000:0x10000;
  globals.countdown={0x50000,std::int32_t(test%2),std::int32_t(test%37==0),std::int32_t(test%19==0),std::int32_t(test%24)};
  lw::SourceContext noise{lw::wrap(rng())};put(MemArea_X,0x4c000,noise.noise4C000);
  globals.service={test%2?0x3e8000:0x4406f7,test%11?0xc00u:0x74040u,noise};
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,part.originalR1-0x40+i,part.x[i]);put(MemArea_Y,part.originalR1+0x169-0x40+i,part.y[i]);}
  put(MemArea_X,0,globals.originalX0);put(MemArea_Y,0x48468,globals.activePartY48468);put(MemArea_X,0x53eba,globals.transportX53EBA);put(MemArea_X,0x4f1c3,globals.selectorX4F1C3);
  put(MemArea_X,0x1f3b,globals.countdown.dispatch1F3B);put(MemArea_X,0xb54,globals.countdown.pulseB54);put(MemArea_X,0x46eaf,globals.countdown.primary46EAF);put(MemArea_X,0xb57,globals.countdown.secondaryB57);put(MemArea_Y,0x48573,globals.countdown.subdivision48573);put(MemArea_X,0x1f74,globals.service.tempo1F74);put(MemArea_Y,0x4856b,test%8);
  for(unsigned i=0;i<3;++i)put(MemArea_X,0x55fe0+i,globals.cache55FE0[i]);put(MemArea_X,0xb0e,globals.cacheXB0E);put(MemArea_Y,0xb0e,globals.cacheYB0E);put(MemArea_X,0xb0f,globals.cacheXB0F);
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,part.originalR1);wr(Reg_R6,globals.service.executingR6);
  put(MemArea_P,0x20001,0x4f701);dsp.setPC(0x20000);unsigned instructions=0;while(dsp.getPC().var!=0x20002&&instructions++<4096)dsp.execInterpreter();
  if(lo::serviceShared(part,globals,test%8,resources)==lo::SharedStatus::unavailable||dsp.getPC().var!=0x20002){std::cerr<<"shared service reject/timeout "<<test<<'\n';return 1;}
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)for(unsigned a=0;a<2;++a){++compared;if(get(a?MemArea_Y:MemArea_X,part.originalR1+(a?0x169:0)-0x40+i)!=(a?part.y[i]:part.x[i])){std::cerr<<"shared service mismatch "<<test<<" area="<<a<<" offset="<<int(i)-0x40<<'\n';return 1;}}
  const std::array<std::int32_t,6> expected{{globals.cache55FE0[0],globals.cache55FE0[1],globals.cache55FE0[2],globals.cacheXB0E,globals.cacheYB0E,globals.cacheXB0F}};
  const std::array<std::int32_t,6> actual{{get(MemArea_X,0x55fe0),get(MemArea_X,0x55fe1),get(MemArea_X,0x55fe2),get(MemArea_X,0xb0e),get(MemArea_Y,0xb0e),get(MemArea_X,0xb0f)}};
  for(unsigned i=0;i<6;++i){++compared;if(expected[i]!=actual[i]){std::cerr<<"shared cache mismatch "<<test<<" index="<<i<<" expected="<<expected[i]<<" actual="<<actual[i]<<'\n';return 1;}}
 }
 std::array<virion::ti2::amp_envelope::Descriptor,8> envelopeShared{};
 for(unsigned i=0;i<8;++i)envelopeShared[i]={get(MemArea_X,0xb12+i),get(MemArea_Y,0xb12+i)};
 const auto writePart=[&](const pc::PartSnapshot& p){for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,p.originalR1-0x40+i,p.x[i]);put(MemArea_Y,p.originalR1+0x169-0x40+i,p.y[i]);}};
 const auto writeSource=[&](const so::State& s,unsigned base){
  for(unsigned i=0;i<4;++i){const auto at=base+3*i;const auto& e=s.envelopes[i];put(MemArea_X,at,e.envelope.level48>>24);put(MemArea_Y,at,e.envelope.level48);put(MemArea_X,at+1,e.envelope.stage);put(MemArea_Y,at+1,e.marker);put(MemArea_X,at+2,e.timer48>>24);put(MemArea_Y,at+2,e.timer48);}
  for(unsigned i=0;i<3;++i){const auto at=base+12+3*i;const auto& l=s.lfos[i];put(MemArea_X,at,l.rateBasis);put(MemArea_Y,at,l.unusedY0);put(MemArea_X,at+1,l.phase);put(MemArea_Y,at+1,l.phaseHistory);put(MemArea_X,at+2,l.waveHistory);put(MemArea_Y,at+2,l.randomHistory);}
 };
 for(unsigned scenario=0;scenario<256;++scenario){
  pc::PartSnapshot p;p.originalR1=0x74040;
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){p.x[i]=get(MemArea_X,0xc00+i);p.y[i]=get(MemArea_Y,0xc00+i);}
  p.y[0x40+0x32]=0;p.x[0x40+0xb2]=0;p.x[0x40+0xca]=0;p.x[0x40+0xcb]=0;p.x[0x40+0x118]=std::array<std::int32_t,6>{{0,0x10000,0x10001,0x20000,0x20001,0x30000}}[scenario%6];
  for(unsigned lane=0;lane<3;++lane){const unsigned at=unsigned(lo::base(lane)+0x40);p.x[at+1]=0x334;p.y[at]=0x400000;p.y[at+1]=0;p.y[at+3]=0;}
  writePart(p);so::State physical,peer;writeSource(physical,0x50);writeSource(peer,0x82);
  controls::Globals cg;cg.rate484B5=scenario&1?0x4406f7:0x3e8000;cg.physicalCount=2;cg.key4923A=0x10000;cg.tempoHi53EB7=std::int32_t((scenario+1)*1731);cg.tempoLo53EB8=lw::wrap(rng());
  put(MemArea_X,0x484b5,cg.rate484B5);put(MemArea_X,0x49236,2);put(MemArea_X,0x4923a,cg.key4923A);put(MemArea_X,0x53eb7,cg.tempoHi53EB7);put(MemArea_X,0x53eb8,cg.tempoLo53EB8);
  put(MemArea_X,0x7c,p.originalR1);put(MemArea_X,0xae,p.originalR1);
  pc::Voices voices;voices.state[0]=&physical;voices.state[1]=&peer;voices.part[0]=voices.part[1]=p.originalR1;
  lo::SharedGlobals g;g.originalX0=p.originalR1;g.activePartY48468=std::int32_t(p.originalR1);g.service={scenario&1?0x24000:0x21000,0xc00};g.selectorX4F1C3=scenario%2?0x20000:0;
  const auto execute=[&](unsigned entry,std::int32_t q,unsigned n0=0){
   wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_R0,0x50);wr(Reg_R1,p.originalR1);wr(Reg_R4,p.originalR1+0x169);wr(Reg_R6,g.service.executingR6);wr(Reg_N0,n0);wr(Reg_Y0,unsigned(q));dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(q))*0x1000000u));
   put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);unsigned count=0;while(dsp.getPC().var!=0x20002&&count++<8192)dsp.execInterpreter();return dsp.getPC().var==0x20002;
  };
  const auto apply=[&](unsigned ordinal,std::int32_t q){const auto* r=controls::receiver(ordinal);return r&&execute(r->callback,q)&&control.receive(ordinal,q,*metadata,p,cg,voices)==controls::Status::applied;};
  for(unsigned lane=0;lane<3;++lane){
   const unsigned wave=(scenario+17*lane)%68;
   if(!apply(std::array<unsigned,3>{{67,79,135}}[lane],std::int32_t((scenario+31*lane)%128)*65536)||!apply(std::array<unsigned,3>{{68,80,136}}[lane],std::int32_t(wave)*65536)||!apply(std::array<unsigned,3>{{146,147,149}}[lane],std::int32_t(1+(scenario+lane)%21)*65536)){std::cerr<<"initial receiver "<<scenario<<'\n';return 1;}
  }
  if(!apply(69,scenario%2?0x10000:0)||!apply(81,scenario%3?0:0x10000)||!apply(70,scenario%2?0:0x10000)||!apply(82,scenario%3?0:0x10000)||!apply(137,scenario%2?0x10000:0)||!apply(141,0x710001)||!apply(507,std::int32_t(scenario%128)*65536))return 1;
  lw::SourceContext noise{lw::wrap(rng())};put(MemArea_X,0x4c000,noise.noise4C000);
  auto source=pc::sourcePart(p,envelopeShared);auto input=lo::initializationInputs(p,{1,std::int32_t(scenario%3)-1,0x3c0000,cg.key4923A,std::int32_t(scenario*731)});auto shared=lo::sharedInitialization(p,&peer);
  if(!source||!input||!shared||!so::initializeLfos(physical,*source,*input,resources,&*shared,&noise)||!so::initializeEnvelopes(physical,*source,1))return 2;
  put(MemArea_X,0x49238,1);put(MemArea_X,3,0x3c0000);put(MemArea_Y,0x80,std::int32_t(scenario%3)-1);put(MemArea_X,0x80,0x82);put(MemArea_Y,0x7e,std::int32_t(scenario*731));
  if(!execute(0x359,0,12)||!execute(0x360,0,15)||!execute(0x376,0,18)){std::cerr<<"continued init timeout "<<scenario<<'\n';return 1;}
  for(unsigned owner=0;owner<2;++owner)for(unsigned lane=0;lane<3;++lane){const auto& s=(owner?peer:physical).lfos[lane];const unsigned at=(owner?0x82:0x50)+12+3*lane;
   const std::array<std::int32_t,6> expected{{s.rateBasis,s.unusedY0,s.phase,s.phaseHistory,s.waveHistory,s.randomHistory}};
   const std::array<std::int32_t,6> actual{{get(MemArea_X,at),get(MemArea_Y,at),get(MemArea_X,at+1),get(MemArea_Y,at+1),get(MemArea_X,at+2),get(MemArea_Y,at+2)}};
   for(unsigned i=0;i<6;++i){++compared;if(expected[i]!=actual[i]){std::cerr<<"continued init mismatch "<<scenario<<" owner="<<owner<<" lane="<<lane<<" word="<<i<<" expected="<<expected[i]<<" actual="<<actual[i]<<'\n';return 1;}}
  }
  // Envelopes are an independently qualified seed, LFO histories above were
  // produced by actual continued original receivers and original initializers.
  writeSource(physical,0x50);writeSource(peer,0x82);
  put(MemArea_X,0,p.originalR1);put(MemArea_Y,0,p.originalR1+0x169);put(MemArea_X,2,0x50);put(MemArea_Y,2,0x45c80);put(MemArea_Y,0x4856b,2);
  for(unsigned tick=0;tick<32;++tick){
   noise.noise4C000=lw::wrap(rng());put(MemArea_X,0x4c000,noise.noise4C000);g.service.source=noise;
   if(tick==7||tick==19){if(!apply(146,std::int32_t(1+(scenario+tick)%21)*65536)||!apply(79,0x320013)||!apply(68,std::int32_t((scenario+tick)%68)*65536))return 1;source=pc::sourcePart(p,envelopeShared);}
   g.countdown={0x50000,std::int32_t(tick%2),std::int32_t(tick==11),std::int32_t(tick==23),std::int32_t(tick%24)};
   put(MemArea_Y,0x48468,g.activePartY48468);put(MemArea_X,0x53eba,g.transportX53EBA);put(MemArea_X,0x4f1c3,g.selectorX4F1C3);put(MemArea_X,0x1f74,g.service.tempo1F74);put(MemArea_X,0x1f3b,g.countdown.dispatch1F3B);put(MemArea_X,0xb54,g.countdown.pulseB54);put(MemArea_X,0x46eaf,g.countdown.primary46EAF);put(MemArea_X,0xb57,g.countdown.secondaryB57);put(MemArea_Y,0x48573,g.countdown.subdivision48573);
   if(lo::serviceShared(p,g,2,resources)!=lo::SharedStatus::applied||!execute(0x4f701,0))return 1;
   source=pc::sourcePart(p,envelopeShared);const auto clock=lo::clockInputs(p,g.service);
   if(!source||!clock)return 2;
   const auto output=so::service(physical,*source,2,resources,&*clock);
   if(!output||!execute(0x5648d,0)){std::cerr<<"continued source reject/timeout "<<scenario<<' '<<tick<<'\n';return 1;}
   for(unsigned i=0;i<7;++i){++compared;if(get(MemArea_Y,7+i)!=output->words[i]){std::cerr<<"continued source mismatch "<<scenario<<' '<<tick<<" word="<<i<<" expected="<<output->words[i]<<" actual="<<get(MemArea_Y,7+i)<<'\n';return 1;}}
   for(unsigned owner=0;owner<2;++owner)for(unsigned lane=0;lane<3;++lane){const auto& s=(owner?peer:physical).lfos[lane];const unsigned at=(owner?0x82:0x50)+12+3*lane;
    const std::array<std::int32_t,6> expected{{s.rateBasis,s.unusedY0,s.phase,s.phaseHistory,s.waveHistory,s.randomHistory}};
    const std::array<std::int32_t,6> actual{{get(MemArea_X,at),get(MemArea_Y,at),get(MemArea_X,at+1),get(MemArea_Y,at+1),get(MemArea_X,at+2),get(MemArea_Y,at+2)}};
    for(unsigned i=0;i<6;++i){++compared;if(expected[i]!=actual[i]){std::cerr<<"continued state mismatch "<<scenario<<' '<<tick<<" owner="<<owner<<" lane="<<lane<<" word="<<i<<'\n';return 1;}}
   }
   for(unsigned i=0;i<pc::PartSnapshot::count;++i)for(unsigned a=0;a<2;++a){++compared;if(get(a?MemArea_Y:MemArea_X,p.originalR1+(a?0x169:0)-0x40+i)!=(a?p.y[i]:p.x[i])){std::cerr<<"continued part mismatch "<<scenario<<' '<<tick<<" area="<<a<<" offset="<<int(i)-0x40<<'\n';return 1;}}
  }
 }
 std::cout<<"PASS 131072 continued original all-wave clock/shared descriptor audio visits + 32768 original clocked/unshared/positive-shared initializer visits + 8192 persistent shared P4F701 owner visits + 8192 continued receiver/init/shared/physical source visits "<<compared<<" words maxerror0\n";
}

#include "virion/ti2_lfo_control_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace lc=virion::ti2::lfo_control;namespace pc=virion::ti2::part_control;
static std::vector<std::uint8_t> bytes(const char* p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){
 if(argc!=4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!seed.eof())return 2;
 auto raw=bytes(argv[2]);auto resources=lc::Resources::parse(raw.data(),raw.size());raw=bytes(argv[3]);auto metadata=virion::ti2_control_receivers::Metadata::parse(raw.data(),raw.size());if(!resources||!metadata)return 2;
 const auto put=[&](EMemArea a,unsigned at,std::int64_t v){memory.set(a,at,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea a,unsigned at){return lc::Word(dsp_lab::sign_extend(memory.get(a,at),24));};
 const auto wr=[&](EReg r,unsigned v){return dsp.writeReg(r,TReg24(v));};
 const auto run=[&](unsigned entry,lc::Word q){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,0x74040);wr(Reg_R4,0x741a9);dsp.writeReg(Reg_A,TReg56(std::uint64_t(q)<<24));wr(Reg_Y0,unsigned(q));put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);unsigned steps=0;while(dsp.getPC().var!=0x20002&&steps++<10000)dsp.execInterpreter();return dsp.getPC().var==0x20002;};
 lc::Owner owner;if(!owner.initialize(*resources))return 2;std::mt19937 rng(460046);unsigned compared=0;
 pc::PartSnapshot retained;lc::Globals retainedGlobals;
 for(unsigned test=0;test<65536;++test){
  pc::PartSnapshot part;part.originalR1=0x74040;lc::Globals g;g.physicalCount=1+test%55;g.rate484B5=test&1?0x4406f7:0x3e8000;g.key4923A=0x20000;g.tempoHi53EB7=lc::Word(rng()&0x7fffff);g.tempoLo53EB8=lc::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));
  for(unsigned lane=0;lane<3;++lane){const unsigned at=0x40-0x27+8*lane;part.x[at]=100;part.x[at+1]=0x334;part.x[at+2]=lc::Word(rng()%128)*65536;part.y[at]=0x400000;part.y[at+1]=lc::Word((rng()%8)<<16);part.y[at+2]=lc::Word(rng()&0x7fffff);part.y[at+4]=lc::Word(rng()%0x200000);}
  part.x[0x40-8]=0x400000;if(test>=5888&&test%64){part=retained;g.notification481AA=retainedGlobals.notification481AA;}const auto& receiver=lc::receivers[test%23];const lc::Word q=test<5888?lc::Word((test/23)%128)*65536:lc::Word(rng()&0x7fffff);
  pc::Voices voices;std::array<virion::ti2::source_owner::State,55> states{};
  for(unsigned i=0;i<55;++i){voices.state[i]=&states[i];voices.part[i]=i%3?part.originalR1:0x75040;put(MemArea_X,0x50+0x32*i+0x2c,voices.part[i]);for(unsigned l=0;l<3;++l){states[i].lfos[l].rateBasis=0x30000;states[i].lfos[l].phaseHistory=0x20000;put(MemArea_X,0x5c+0x32*i+3*l,0x30000);put(MemArea_Y,0x5d+0x32*i+3*l,0x20000);}}
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,part.originalR1-0x40+i,part.x[i]);put(MemArea_Y,part.originalR1+0x169-0x40+i,part.y[i]);}
  put(MemArea_X,0x484b5,g.rate484B5);put(MemArea_X,0x481aa,g.notification481AA);put(MemArea_X,0x49236,g.physicalCount);put(MemArea_X,0x4923a,g.key4923A);put(MemArea_X,0x53eb7,g.tempoHi53EB7);put(MemArea_X,0x53eb8,g.tempoLo53EB8);
  const auto status=owner.receive(receiver.ordinal,q,*metadata,part,g,voices);if(status!=lc::Status::applied){std::cerr<<"reject test="<<test<<" ordinal="<<receiver.ordinal<<" q="<<q<<" status="<<int(status)<<'\n';return 1;}
  retained=part;retainedGlobals=g;
  if(!run(receiver.callback,q)){std::cerr<<"timeout "<<receiver.ordinal<<'\n';return 1;}
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)for(unsigned a=0;a<2;++a){const auto actual=get(a?MemArea_Y:MemArea_X,part.originalR1+(a?0x169:0)-0x40+i);const auto expected=a?part.y[i]:part.x[i];++compared;if(actual!=expected){std::cerr<<"mismatch test="<<test<<" ordinal="<<receiver.ordinal<<" q="<<q<<" area="<<a<<" offset="<<int(i)-0x40<<" actual="<<actual<<" expected="<<expected<<'\n';return 1;}}
  if(get(MemArea_X,0x481aa)!=g.notification481AA){std::cerr<<"notification test="<<test<<" ordinal="<<receiver.ordinal<<" actual="<<get(MemArea_X,0x481aa)<<" expected="<<g.notification481AA<<'\n';return 1;}++compared;
  for(unsigned i=0;i<55;++i)for(unsigned l=0;l<3;++l){if(get(MemArea_X,0x5c+0x32*i+3*l)!=states[i].lfos[l].rateBasis||get(MemArea_Y,0x5d+0x32*i+3*l)!=states[i].lfos[l].phaseHistory){std::cerr<<"physical "<<test<<'\n';return 1;}compared+=2;}
 }
 unsigned chains=0;
 virion::ti2::lfo_words::Resources waveResources;
 for(unsigned i=0;i<129;++i)waveResources.sine[i]=get(MemArea_Y,0x40082+i);
 for(unsigned i=0;i<110;++i)waveResources.exponential[i]=get(MemArea_Y,0x4696d+i);
 std::array<virion::ti2::amp_envelope::Descriptor,8> shared{};
 for(unsigned i=0;i<8;++i)shared[i]={get(MemArea_X,0xb12+i),get(MemArea_Y,0xb12+i)};
 for(unsigned scenario=0;scenario<256;++scenario){
  pc::PartSnapshot part;part.originalR1=0x74040;
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){part.x[i]=get(MemArea_X,0xc00+i);part.y[i]=get(MemArea_Y,0xc00+i);}
  part.y[0x40+0x32]=0;part.x[0x40+0xb2]=0;part.x[0x40+0xca]=0;part.x[0x40+0xcb]=0;
  for(unsigned lane=0;lane<3;++lane){const unsigned at=0x40-0x27+8*lane;part.x[at+1]=0x334;part.y[at]=0x400000;part.y[at+1]=0;part.y[at+3]=0;}
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,part.originalR1-0x40+i,part.x[i]);put(MemArea_Y,part.originalR1+0x169-0x40+i,part.y[i]);}
  lc::Globals g;g.rate484B5=scenario&1?0x4406f7:0x3e8000;put(MemArea_X,0x484b5,g.rate484B5);put(MemArea_X,0x49236,55);put(MemArea_X,0x4923a,0);
  virion::ti2::source_owner::State state;pc::Voices voices;std::array<virion::ti2::source_owner::State,55> unused{};
  for(unsigned i=0;i<55;++i){voices.part[i]=part.originalR1;voices.state[i]=i?&unused[i]:&state;put(MemArea_X,0x50+0x32*i+0x2c,part.originalR1);}
  const auto apply=[&](unsigned ordinal,lc::Word q){const auto* r=lc::receiver(ordinal);return r&&run(r->callback,q)&&owner.receive(ordinal,q,*metadata,part,g,voices)==lc::Status::applied;};
  unsigned waveIndex=0;for(unsigned i=0;i<6;++i)if(unsigned(resources->waves[i])==std::array<unsigned,3>{{0x334,0x4f51a,0x4f525}}[scenario%3])waveIndex=i;
  for(unsigned lane=0;lane<3;++lane){if(!apply(std::array<unsigned,3>{{67,79,135}}[lane],lc::Word((scenario+lane*31)%128)*65536)||!apply(std::array<unsigned,3>{{68,80,136}}[lane],lc::Word(waveIndex)*65536))return 1;}
  if(!apply(71,lc::Word(scenario%128)*65536)||!apply(83,lc::Word((scenario*7)%128)*65536)||!apply(141,0x700001))return 1;
  auto source=pc::sourcePart(part,shared);if(!source||!virion::ti2::source_owner::initializeEnvelopes(state,*source,0x10000))return 2;
  for(unsigned lane=0;lane<3;++lane){state.lfos[lane].rateBasis=0x400000;state.lfos[lane].phase=lc::Word(scenario*8191+lane*56123);}
  state.lfos[2].unusedY0=-0x1000;
  for(unsigned b=0;b<4;++b){const auto& e=state.envelopes[b];const unsigned at=0x50+3*b;put(MemArea_X,at,e.envelope.level48>>24);put(MemArea_Y,at,e.envelope.level48);put(MemArea_X,at+1,e.envelope.stage);put(MemArea_Y,at+1,e.marker);put(MemArea_X,at+2,e.timer48>>24);put(MemArea_Y,at+2,e.timer48);}
  for(unsigned b=0;b<3;++b){const auto& l=state.lfos[b];const unsigned at=0x5c+3*b;put(MemArea_X,at,l.rateBasis);put(MemArea_Y,at,l.unusedY0);put(MemArea_X,at+1,l.phase);put(MemArea_Y,at+1,l.phaseHistory);put(MemArea_X,at+2,l.waveHistory);put(MemArea_Y,at+2,l.randomHistory);}
  put(MemArea_X,0,part.originalR1);put(MemArea_Y,0,part.originalR1+0x169);put(MemArea_X,2,0x50);put(MemArea_Y,2,0x45c80);put(MemArea_Y,0x4856b,2);
  for(unsigned tick=0;tick<16;++tick){
   if(tick==5){if(!apply(67,0x320001)||!apply(79,0x710031))return 1;source=pc::sourcePart(part,shared);}
   const auto result=virion::ti2::source_owner::service(state,*source,2,waveResources);if(!result||!run(0x5648d,0)){std::cerr<<"chain execute "<<scenario<<' '<<tick<<'\n';return 1;}
   for(unsigned i=0;i<7;++i){++compared;if(get(MemArea_Y,7+i)!=result->words[i]){std::cerr<<"continued source "<<scenario<<' '<<tick<<' '<<i<<'\n';return 1;}}++chains;
  }
 }
 std::cout<<"PASS "<<chains<<" continued original receiver/source visits; PASS 65536 original LFO receiver/descriptor/physical-reset visits "<<compared<<" words maxerror0\n";
}

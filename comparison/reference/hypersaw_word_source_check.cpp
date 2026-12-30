#include "virion/ti2_hypersaw_word_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace h=virion::ti2::hypersaw_word;
int main(int argc,char**argv){try{
 if(argc!=2&&argc!=3)return 2;std::vector<int> actualRates;if(argc==3){std::ifstream f(argv[2]);int v;while(f>>v)actualRates.push_back(v);if(!f.eof()||actualRates.empty())return 2;}DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,h::Word w){memory.set(area,at,unsigned(w)&0xffffffu);};const auto get=[&](EMemArea area,unsigned at){return h::raw(memory.get(area,at));};const auto wr=[&](EReg r,unsigned w){dsp.writeReg(r,TReg24(w));};
 h::Resources resources;const auto load=[&](auto& row,unsigned at){for(unsigned i=0;i<row.size();++i)row[i]=get(MemArea_Y,at+i);};
 load(resources.exponential,0x5ba8a);load(resources.distribution,0x59377);load(resources.density,0x59372);load(resources.spread,0x5bc41);load(resources.subMix,0x5bbfd);load(resources.pairedGain,0x5bb36);load(resources.pitchWarp,0x59280);load(resources.impulse,0x583d4-127);resources.spreadScaleX5CCAA=get(MemArea_X,0x5ccaa);
 if(!resources.valid())return 2;
 unsigned argumentBase=0x70000;
 const auto run=[&](unsigned entry,const auto& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);unsigned i=0;for(auto v:args)put(MemArea_X,argumentBase+i++,v);put(MemArea_X,argumentBase+i,0x71000);wr(Reg_R3,argumentBase);dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x71000&&unsigned(dsp.getPC().var)!=0x71001&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x71000&&unsigned(dsp.getPC().var)!=0x71001)throw std::runtime_error("timeout");return unsigned(dsp.getPC().var);};
 std::uint64_t checked=0,conditionalEvaluations=0,conditionalSkips=0,graphSawVisits=0;const auto check=[&](const char* field,h::I actual,h::I expected,unsigned n,unsigned i){++checked;if(actual!=expected){std::cerr<<"FAIL "<<field<<" n="<<n<<" i="<<i<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(field);}};
 std::mt19937 rng(810081);const auto word=[&](){return h::raw(rng());};

 for(unsigned n=0;n<1024;++n){
  std::array<unsigned,23> distribution;for(auto& at:distribution)at=rng()&0xffffffu;
  std::array<unsigned,2> density{{rng()&0xffffffu,rng()&0xffffffu}},prepare{{rng()&0xffffffu,rng()&0xffffffu}};
  std::array<std::array<unsigned,5>,9> events;for(auto& row:events)for(auto& at:row)at=rng()&0xffffffu;
  std::array<unsigned,4> integrate;for(auto& at:integrate)at=rng()&0xffffffu;
  const auto construction=h::constructPorts(distribution,density,prepare,events,integrate);if(!construction)return 2;
  const auto construct=[&](unsigned entry,const auto& arguments,const auto& expected){
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   for(unsigned i=0;i<arguments.size();++i)put(MemArea_X,0x74400+i,arguments[i]);wr(Reg_R4,0x74400);wr(Reg_R3,0x79000);
   put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1024)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
   for(unsigned i=0;i<expected.size();++i)check("constructor",get(MemArea_X,0x79000+i),h::raw(expected[i]),n,i);
  };
  construct(0x59394,distribution,construction->distribution);construct(0x59417,density,construction->density);construct(0x57f11,prepare,construction->prepare);construct(0x57f61,integrate,construction->integrate);for(unsigned i=0;i<9;++i)construct(0x57ffb,events[i],construction->events[i]);
 }
 for(unsigned n=0;n<65536;++n){const auto pitch=word(),target=word(),previous=word();const unsigned shift=n%8;
  put(MemArea_X,0x74000,pitch);put(MemArea_X,0x74001,target);run(0x59405,std::array<int,3>{{0x74000,0x74001,0x74002}});auto v=h::limitDensity(pitch,target);if(!v)return 2;check("limit",get(MemArea_X,0x74002),*v,n,0);
  put(MemArea_Y,0x20,shift);run(0x59425,std::array<int,3>{{0x74001,0x74002,previous}});v=h::slewDensity(target,previous,shift);if(!v)return 2;check("slew",get(MemArea_X,0x74002),*v,n,0);check("slew-state",get(MemArea_X,0x70002),*v,n,0);
  const auto control=h::Word(rng()&0x7fffffu);put(MemArea_X,0x74000,control);const unsigned table=n%3==0?0x59372:n%3==1?0x5bc41:0x5bbfd;run(0x5ba4c,std::array<unsigned,3>{{0x74000,table,0x74002}});
  v=n%3==0?h::curve(resources.density,control):n%3==1?h::curve(resources.spread,control):h::curve(resources.subMix,control);if(!v)return 2;check("curve",get(MemArea_X,0x74002),*v,n,0);
  const auto density=h::Word(rng()&0x7fffffu),spread=word(),amplitude=word(),increment=word();put(MemArea_X,0x74000,density);put(MemArea_X,0x74001,spread);put(MemArea_X,0x74002,pitch);put(MemArea_X,0x74003,amplitude);put(MemArea_X,0x74004,increment);
  std::array<unsigned,23> args{{0x74000,0x74001,0x74002,0x74003,0x74004}};for(unsigned i=0;i<9;++i){args[5+2*i]=0x74100+2*i;args[6+2*i]=0x74101+2*i;put(MemArea_X,0x74100+2*i,0);put(MemArea_X,0x74101+2*i,0);}run(0x593ab,args);
  auto distribution=h::distribute(resources,density,spread,pitch,amplitude,increment);if(!distribution)return 2;
  for(unsigned i=0;i<9;++i){check("pitch",get(MemArea_X,0x74100+2*i),distribution->pitches[i],n,i);check("gain",get(MemArea_X,0x74101+2*i),distribution->gains[i],n,i);}check("dc",get(MemArea_X,0x74004),distribution->dc,n,0);
 }


 for(unsigned n=0;n<65536;++n){
  const auto pitch=word(),rate=actualRates.empty()?word():actualRates[n%actualRates.size()],control=word();put(MemArea_X,0x74000,pitch);put(MemArea_Y,0x43,rate);
  run(0x59234,std::array<int,2>{{0x74000,0x74001}});auto v=virion::ti2::advanced_control::pitchFromExponential(resources.exponential,pitch,rate,0x7fffff);if(!v)return 2;check("frequency",get(MemArea_X,0x74001),*v,n,0);
  run(0x59260,std::array<int,2>{{0x74000,0x74001}});v=virion::ti2::advanced_control::pitchFromExponential(resources.exponential,pitch,rate,0x7fffff,true);if(!v)return 2;check("period",get(MemArea_X,0x74001),*v,n,0);
  put(MemArea_X,0x74001,control);run(0x592a0,std::array<int,5>{{0x74001,0x74000,0x74002,0,0x300000}});v=h::warpPitch(resources,pitch,control);if(!v)return 2;check("warp",get(MemArea_X,0x74002),*v,n,0);
  const auto mix=h::Word(rng()&0x7fffffu);put(MemArea_X,0x74001,mix);run(0x5bb68,std::array<int,4>{{0x74001,0x74000,0x74002,0x74003}});auto gains=h::pairedAmplitude(resources,mix,pitch);if(!gains)return 2;check("paired-main",get(MemArea_X,0x74002),(*gains)[0],n,0);check("paired-sub",get(MemArea_X,0x74003),(*gains)[1],n,0);
 }
 for(unsigned n=0;n<4096;++n){
  h::Geometry geometry;geometry.frames=64u<<(n%4);geometry.impulsePairs=6+n%2;geometry.offset=n%3?0:16;geometry.headY1B=n%2?0:1280;
  if(geometry.frames+geometry.offset>512)geometry.offset=0;
  geometry.impulseQuarterY1E=n%2?0x200000:0x3fffff;
  h::EventState state;virion::ti2::fx_global::Context context{0x10000,word(),word()};h::EventShared shared;h::Buffer audio;for(auto& v:audio)v=word();
  for(unsigned turn=0;turn<4;++turn){
   const h::Word period=256+int(rng()%(n%2?4000:2000000)),sync=turn%2?period:256+int(rng()%(n%2?4000:2000000)),amp=word(),sub=word();
   put(MemArea_X,0x54146,context.stamp54146);put(MemArea_Y,0x4a,context.randomY4A);put(MemArea_Y,0x4b,context.randomY4B);
   for(unsigned i=0;i<audio.size();++i)put(MemArea_X,0x75000+i,audio[i]);
   put(MemArea_Y,0x22,geometry.frames);put(MemArea_Y,0x23,geometry.frames*128);put(MemArea_Y,0x27,geometry.offset);put(MemArea_Y,0x1a,geometry.impulsePairs);put(MemArea_Y,0x1b,geometry.headY1B);put(MemArea_Y,0x1e,geometry.impulseQuarterY1E);put(MemArea_Y,0x34,shared.y34);put(MemArea_Y,0x35,shared.y35);
   put(MemArea_X,0x74000,period);put(MemArea_X,0x74001,sync);put(MemArea_X,0x74002,amp);put(MemArea_X,0x74003,sub);
   run(0x58015,std::array<int,11>{{state.stamp,0x75000,0x74000,0x74001,0x74002,0x74003,state.signedSub,state.nextSub,state.time,state.syncTime,state.previousPeriod}});
   if(!h::event(resources,state,context,shared,audio,geometry,period,sync,amp,sub))throw std::runtime_error("event admission");
   for(unsigned i=0;i<audio.size();++i)check("event-audio",get(MemArea_X,0x75000+i),audio[i],n,i);
   const std::array<int,6> saved{{state.stamp,state.signedSub,state.nextSub,state.time,state.syncTime,state.previousPeriod}};const unsigned offsets[]={0,6,7,8,9,10};for(unsigned i=0;i<6;++i)check("event-state",get(MemArea_X,0x70000+offsets[i]),saved[i],n,i);
   check("event-randomA",get(MemArea_Y,0x4a),context.randomY4A,n,turn);check("event-randomB",get(MemArea_Y,0x4b),context.randomY4B,n,turn);check("event-y34",get(MemArea_Y,0x34),shared.y34,n,turn);check("event-y35",get(MemArea_Y,0x35),shared.y35,n,turn);
  }
 }


 for(unsigned n=0;n<8192;++n){
  h::Geometry geometry;geometry.frames=64u<<(n%4);geometry.impulsePairs=6+n%2;geometry.offset=n%4?0:16;if(geometry.frames+geometry.offset>512)geometry.offset=0;
  h::PrepareState prepare;prepare.initialized=n%2?0x100000:0;prepare.history=word();for(auto& v:prepare.pending)v=word();
  h::IntegrateState integrate{word()};h::Buffer audio;for(auto& v:audio)v=word();
  const auto dc=word(),increment=word(),tailGain=word();
  for(unsigned i=0;i<audio.size();++i)put(MemArea_X,0x75000+i,audio[i]);
  put(MemArea_X,0x74000,dc);put(MemArea_X,0x74001,increment);
  put(MemArea_Y,0x22,geometry.frames);put(MemArea_Y,0x1a,geometry.impulsePairs);put(MemArea_Y,0x27,geometry.offset);
  std::array<int,36> args{{prepare.initialized,0x74000,0x75000,prepare.history}};for(unsigned i=0;i<32;++i)args[4+i]=prepare.pending[i];run(0x57f24,args);
  if(!h::prepare(prepare,audio,geometry,dc))throw std::runtime_error("prepare admission");
  for(unsigned i=0;i<audio.size();++i)check("prepare-audio",get(MemArea_X,0x75000+i),audio[i],n,i);
  check("prepare-marker",get(MemArea_X,0x70000),prepare.initialized,n,0);check("prepare-shared-pointer",get(MemArea_Y,0x57f0f),0x70003,n,0);
  argumentBase=0x70100;run(0x57f73,std::array<int,5>{{0x74001,0x75000,0x75000,tailGain,integrate.previous}});argumentBase=0x70000;
  if(!h::integrate(prepare,integrate,audio,geometry,increment,tailGain))throw std::runtime_error("integrate admission");
  for(unsigned i=0;i<audio.size();++i)check("integrate-audio",get(MemArea_X,0x75000+i),audio[i],n,i);
  check("integrate-history",get(MemArea_X,0x70003),prepare.history,n,0);check("integrate-previous",get(MemArea_X,0x70104),integrate.previous,n,0);
  for(unsigned i=0;i<32;++i)check("integrate-pending",get(MemArea_X,0x70004+i),prepare.pending[i],n,i);
 }

 for(unsigned n=0;n<256;++n){
  h::State state;if(n%16==0)state.density=0xfffff;h::Buffer input,destination;for(auto& v:input)v=word();for(auto& v:destination)v=word();
  virion::ti2::fx_global::Context globals{0x10000,word(),word()};h::EventShared shared;
  h::Context context;context.geometry.frames=64u<<(n%4);context.geometry.offset=n%3&&context.geometry.frames<512?16:0;context.geometry.impulsePairs=6+n%2;context.geometry.headY1B=n%2?0:1280;context.geometry.impulseQuarterY1E=n%2?0x200000:0x3fffff;context.unityX1F04=get(MemArea_X,0x1f04);
  for(unsigned turn=0;turn<8;++turn){
   h::Controls controls{int(0x180000+rng()%0x280000),n%8?h::Word(rng()&0x7fffffu):(turn%2?0:0x7fffff),h::Word(rng()&0x7fffffu),turn%3?h::Word(rng()&0x7fffffu):0};
   context.rateY43=actualRates.empty()?(turn%2?0:0x20000):actualRates[(n*8+turn)%actualRates.size()];context.subMixX566C0=h::Word(rng()&0x7fffffu);
   const auto old=state;for(unsigned i=0;i<9;++i){const auto& e=old.events[i];const std::array<int,6> values{{e.stamp,e.signedSub,e.nextSub,e.time,e.syncTime,e.previousPeriod}};const unsigned offsets[]={0,6,7,8,9,10};for(unsigned j=0;j<6;++j)put(MemArea_X,0x78000+32*i+offsets[j],values[j]);}const bool inPlace=n%2;const unsigned destinationBase=inPlace?0x75000:0x75800;
   for(unsigned i=0;i<input.size();++i){put(MemArea_X,0x75000+i,input[i]);if(!inPlace)put(MemArea_X,0x75800+i,destination[i]);}
   put(MemArea_X,0x54146,globals.stamp54146);put(MemArea_Y,0x4a,globals.randomY4A);put(MemArea_Y,0x4b,globals.randomY4B);
   put(MemArea_Y,0x22,context.geometry.frames);put(MemArea_Y,0x23,context.geometry.frames*128);put(MemArea_Y,0x27,context.geometry.offset);put(MemArea_Y,0x1a,context.geometry.impulsePairs);put(MemArea_Y,0x1b,context.geometry.headY1B);put(MemArea_Y,0x1e,context.geometry.impulseQuarterY1E);put(MemArea_Y,0x20,context.densityShiftY20);put(MemArea_Y,0x43,context.rateY43);put(MemArea_Y,0x34,shared.y34);put(MemArea_Y,0x35,shared.y35);
   put(MemArea_X,0x74000,controls.pitch);put(MemArea_X,0x74001,controls.density);put(MemArea_X,0x74002,controls.spread);put(MemArea_X,0x74003,controls.crossSync);put(MemArea_X,0x74004,context.subMixX566C0);
   run(0x5ba4c,std::array<unsigned,3>{{0x74004,0x5bbfd,0x74005}});
   run(0x592a0,std::array<int,5>{{0x74003,0x74000,0x74006,0,0x300000}});
   run(0x59234,std::array<int,2>{{0x74006,0x74007}});
   run(0x5bb68,std::array<int,4>{{0x74005,0x74007,0x74008,0x1f16}});
   run(0x5ba4c,std::array<unsigned,3>{{0x74002,0x5bc41,0x7400a}});
   run(0x59405,std::array<int,3>{{0x74006,0x74001,0x7400b}});
   run(0x5ba4c,std::array<unsigned,3>{{0x7400b,0x59372,0x7400c}});
   run(0x59425,std::array<int,3>{{0x7400c,0x7400d,old.density}});
   std::array<unsigned,23> distArgs{{0x7400d,0x7400a,0x74000,0x1f04,0x74008}};for(unsigned i=0;i<9;++i){distArgs[5+2*i]=0x74100+2*i;distArgs[6+2*i]=0x74101+2*i;}run(0x593ab,distArgs);
   std::array<int,36> prep{{old.prepare.initialized,0x74008,0x75000,old.prepare.history}};for(unsigned i=0;i<32;++i)prep[4+i]=old.prepare.pending[i];argumentBase=0x76000;run(0x57f24,prep);argumentBase=0x70000;
   auto originalConditions=old.previousGains;
   for(unsigned i=0;i<9;++i){
    if(i){++conditionalEvaluations;const auto outcome=run(0x54e0b,std::array<int,5>{{int(0x74101+2*i),old.previousGains[i-1],2,0x71000,0x71001}});originalConditions[i-1]=get(MemArea_X,0x70001);if(outcome==0x71001){++conditionalSkips;break;}}
    ++graphSawVisits;
    run(0x592a0,std::array<int,5>{{0x74003,int(0x74100+2*i),0x74200,0,0x300000}});
    run(0x59260,std::array<int,2>{{int(0x74100+2*i),0x74201}});run(0x59260,std::array<int,2>{{0x74200,0x74202}});
    run(0x5bb68,std::array<int,4>{{0x74005,int(0x74101+2*i),0x74203,0x74204}});
    const auto& e=old.events[i];argumentBase=0x78000+32*i;
    run(0x58015,std::array<int,11>{{e.stamp,0x75000,0x74202,0x74201,0x74203,0x74204,e.signedSub,e.nextSub,e.time,e.syncTime,e.previousPeriod}});argumentBase=0x70000;
   }
   argumentBase=0x77000;run(0x57f73,std::array<int,5>{{0x74007,0x75000,int(destinationBase),context.tailGain,old.integrate.previous}});argumentBase=0x70000;
   h::Result result;if(!h::process(resources,state,globals,shared,input,inPlace?input:destination,controls,context,result))throw std::runtime_error("graph admission");
   for(unsigned i=0;i<input.size();++i){check("graph-input",get(MemArea_X,0x75000+i),input[i],n,i);if(!inPlace)check("graph-output",get(MemArea_X,0x75800+i),destination[i],n,i);}
   const auto scalar=[&](const char* name,unsigned at,int v){check(name,get(MemArea_X,at),v,n,turn);};
   scalar("graph-syncPitch",0x74006,result.syncPitch);scalar("graph-increment",0x74007,result.increment);scalar("graph-spread",0x7400a,result.spread);scalar("graph-limited",0x7400b,result.limitedDensity);scalar("graph-curved",0x7400c,result.curvedDensity);scalar("graph-density",0x7400d,state.density);scalar("graph-submix",0x74005,result.subMix);scalar("graph-dc",0x74008,result.distribution.dc);scalar("graph-shared-x1f16",0x1f16,result.x1F16);
   for(unsigned i=0;i<9;++i){scalar("graph-pitch",0x74100+2*i,result.distribution.pitches[i]);scalar("graph-gain",0x74101+2*i,result.distribution.gains[i]);const auto& e=state.events[i];const std::array<int,6> saved{{e.stamp,e.signedSub,e.nextSub,e.time,e.syncTime,e.previousPeriod}};const unsigned offsets[]={0,6,7,8,9,10};for(unsigned j=0;j<6;++j)scalar("graph-event",0x78000+32*i+offsets[j],saved[j]);}
   for(unsigned i=0;i<8;++i)check("graph-conditional-history",originalConditions[i],state.previousGains[i],n,i);
   scalar("graph-prep-marker",0x76000,state.prepare.initialized);scalar("graph-prep-history",0x76003,state.prepare.history);for(unsigned i=0;i<32;++i)scalar("graph-tail",0x76004+i,state.prepare.pending[i]);scalar("graph-previous",0x77004,state.integrate.previous);
   check("graph-randomA",get(MemArea_Y,0x4a),globals.randomY4A,n,turn);check("graph-randomB",get(MemArea_Y,0x4b),globals.randomY4B,n,turn);check("graph-y34",get(MemArea_Y,0x34),shared.y34,n,turn);check("graph-y35",get(MemArea_Y,0x35),shared.y35,n,turn);
  }
 }
 std::cout<<"PASS vectors=65536 checked_words="<<checked<<" constructors=13312 coherent_graph_visits=2048 event_visits=16384 prepare_integrate_visits=8192 conditional_evaluations="<<conditionalEvaluations<<" conditional_skips="<<conditionalSkips<<" graph_saw_visits="<<graphSawVisits<<" seed=810081 max_word_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

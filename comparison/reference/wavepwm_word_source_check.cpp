#include "virion/ti2_wavepwm_word_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;namespace p=virion::ti2::wavepwm_word;namespace w=virion::ti2::wavetable_word;
int main(int argc,char** argv){
 if(argc!=3&&argc!=4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,value;while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!seed.eof())return 2;
 virion::ti2::WaveLibrary library;std::ifstream file(argv[2]);if(!virion::ti2::loadWaveLibrary(file,library))return 2;
 const auto put=[&](EMemArea m,unsigned a,p::I v){memory.set(m,a,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea m,unsigned a){return p::Word(dsp_lab::sign_extend(memory.get(m,a),24));};const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 constexpr unsigned args=0x71000,ports=0x71100,firstPhase=0x72000,secondPhase=0x72400,firstAudio=0x73000,secondAudio=0x73400,inputBase=0x74000,outputBase=0x74800;
 const auto run=[&](unsigned entry,unsigned stop=0x1ff00){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop){std::cerr<<"run failed "<<std::hex<<entry<<" at "<<dsp.getPC().var<<'\n';return false;}return true;};
 const auto node=[&](unsigned entry,std::initializer_list<p::I> values){unsigned i=0;for(auto v:values)put(MemArea_X,args+i++,v);put(MemArea_X,args+i,0x1ff00);wr(Reg_R3,args);return run(entry);};
 std::array<p::Word,65> exponential{};for(unsigned i=0;i<65;++i)exponential[i]=get(MemArea_Y,0x5ba8a+i);
 p::ControlResources cr;for(unsigned i=0;i<33;++i)cr.spread[i]=get(MemArea_Y,0x5bc42+i);
 const auto wrs=w::Resources::bind(library,exponential,get(MemArea_Y,0x590a0));if(!wrs)return 2;const auto resources=p::Resources::bind(*wrs,cr);if(!resources)return 2;
 std::vector<p::Word> rates;if(argc==4){std::ifstream f(argv[3]);p::Word v;while(f>>v)rates.push_back(v);if(!f.eof()||rates.empty())return 2;}
 std::mt19937 rng(830083);const auto word=[&](){return p::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0,audioChecks=0,visits=0,bypasses=0;unsigned currentId=0,currentTest=0;
 const auto equal=[&](p::Word expected,EMemArea m,unsigned a,const char* name){const auto actual=get(m,a);++checks;if(expected!=actual){std::cerr<<name<<" id "<<currentId<<" test "<<currentTest<<" address "<<std::hex<<a<<std::dec<<" native "<<expected<<" original "<<actual<<'\n';return false;}return true;};
 p::Graph graph;if(!graph.construct(3))return 2;
 for(unsigned id=0;id<100;++id){if(!library.has(id))continue;currentId=id;const auto& wave=library.waves[id];constexpr unsigned data=0x80000,header=0x70000;
  for(unsigned i=0;i<wave.samples.size();++i)put(MemArea_X,data+i,wave.samples[i]);
  put(MemArea_X,header+1,0);put(MemArea_X,header+2,wave.frames-1);put(MemArea_X,header+3,wave.resample);put(MemArea_X,header+4,wave.stride);
  for(unsigned i=0;i<wave.bands.size();++i){const auto& b=wave.bands[i];put(MemArea_X,header+5+4*i,data+b.center);put(MemArea_X,header+6+4*i,b.scale);put(MemArea_X,header+7+4*i,b.resample);put(MemArea_X,header+8+4*i,b.ceiling);}
  put(MemArea_X,0x5ff2b+2*id,1);put(MemArea_X,0x5ff2c+2*id,header);
  for(unsigned test=0;test<96;++test){currentTest=test;const unsigned exponent=1+test%9,frames=1u<<exponent;
   p::Visit v;v.identity=id;v.frames=frames;v.decodedSampleBase=data;v.actualPhaseTails=std::array<std::array<p::Word,2>,2>{{{{word(),word()}},{{word(),word()}}}};v.gainInPlace=test%2;
   v.pitch=p::Word(rng()%0x900000)-0x300000;v.position=p::Word(rng()&0x7fffff);v.sharpness=p::Word(rng()&0x7fffff);v.width=word();v.detune=test%7?p::Word(rng()&0x7fffff):0;v.phaseControl=test%5?word():0;v.fmAmount=test%7?word():0;v.fmMode=std::array<int,7>{{0,1,2,65536,131072,3,-1}}[test%7];v.rateY43=rates.empty()?0x18b4ec:rates[(id*96+test)%rates.size()];v.unityY17=0x7fffff;v.rateScaleY59219=65536;v.cacheServiceY545FD=test%2;v.detuneScaleX5CCAA=32768;v.driftTokenX54146=0x10000;v.subtractX1F09=test%3?-8388608:word();v.gainX1F0D=test%16>=14?0x7fffff:test%3?0x5a827a:test%6?0x7fffff:word();
   w::Shared shared;shared.phaseY58EE9=word();for(auto& x:shared.y35)x=word();for(auto& x:shared.xEF)x=word();shared.yF=word();virion::ti2::primary_word::Globals globals;globals.sourceSelectorE=word();virion::ti2::primary_control::Scratch scratch;scratch.y34=word();
   put(MemArea_Y,0x58ee9,shared.phaseY58EE9);put(MemArea_Y,0x34,scratch.y34);put(MemArea_Y,0xe,globals.sourceSelectorE);put(MemArea_Y,0xf,shared.yF);for(unsigned i=0;i<7;++i)put(MemArea_Y,0x35+i,shared.y35[i]);for(unsigned i=0;i<2;++i){put(MemArea_X,0x0e + i,shared.xEF[i]);put(MemArea_X,firstPhase+frames+i,(*v.actualPhaseTails)[0][i]);put(MemArea_X,secondPhase+frames+i,(*v.actualPhaseTails)[1][i]);}
   std::array<p::Word,2> random{{word(),word()}};p::Word flags=word();p::Buffer input{},output{};for(auto& x:input)x=word();output.fill(731);
   if(test%8==0){p::State reset;reset.phase={p::Word(test%16==0),word(),test%24?word():-8388608};reset.driftInitialize=test%16?0x10000:0;reset.driftPhase=word();reset.shiftPrevious=test%24?word():-8388608;reset.subtractPrevious=test%24?word():-8388608;reset.gainPrevious=test%24?word():-8388608;if(!graph.restore(reset))return 2;}const auto before=graph.state();if(*v.gainInPlace&&v.gainX1F0D>=0x7ffff0&&before.gainPrevious>=0x7ffff0)++bypasses;
   for(unsigned i=0;i<frames;++i)put(MemArea_X,inputBase+i,input[i]);put(MemArea_Y,0x4a,random[0]);put(MemArea_Y,0x4b,random[1]);put(MemArea_X,header,flags);
   for(auto kv:{std::pair<unsigned,p::Word>{0x20,p::Word(exponent)},{0x22,p::Word(frames)},{0x24,p::Word(frames-1)},{0x25,p::Word(frames/2)},{0x26,p::Word(frames/2-1)},{0x27,0},{0x16,1},{0x17,v.unityY17},{0x43,v.rateY43},{0x59219,v.rateScaleY59219},{0x545fd,v.cacheServiceY545FD}})put(MemArea_Y,kv.first,kv.second);
   put(MemArea_X,0x5ccaa,v.detuneScaleX5CCAA);put(MemArea_X,0x54146,v.driftTokenX54146);put(MemArea_X,0x1f09,v.subtractX1F09);put(MemArea_X,0x1f0d,v.gainX1F0D);
   put(MemArea_X,ports,v.detune);if(!node(0x5ba4c,{ports,0x5bc41,ports+1}))return 2;const auto detune=get(MemArea_X,ports+1);
   put(MemArea_X,ports+2,v.pitch);if(!node(0x5b9c1,{ports+1,0x5ccaa,ports+2,ports+3}))return 2;const auto pitch=get(MemArea_X,ports+3);
   if(!node(0x59234,{ports+3,ports+4}))return 2;const auto inc=get(MemArea_X,ports+4);
   put(MemArea_X,ports+5,v.sharpness);if(!node(0x5ba4c,{ports+5,0x590a0,ports+6}))return 2;const auto sharp=get(MemArea_X,ports+6);
   put(MemArea_X,ports+7,v.phaseControl);put(MemArea_X,ports+8,v.fmAmount);put(MemArea_X,ports+9,v.fmMode);
   if(!node(0x58f5c,{before.phase.initialize,ports+7,ports+8,ports+4,ports+9,inputBase,firstPhase,before.phase.phase,before.phase.previousAmount}))return 2;
   const w::State phaseAfter{get(MemArea_X,args),get(MemArea_X,args+7),get(MemArea_X,args+8)};
   if(!node(0x59058,{ports+1,ports+4,ports+10,before.driftInitialize,before.driftPhase}))return 2;const auto drift=get(MemArea_X,ports+10),marker=get(MemArea_X,args+3),driftPhase=get(MemArea_X,args+4);
   put(MemArea_X,ports+11,v.width);if(!node(0x59094,{ports+11,ports+10,ports+12}))return 2;const auto width=get(MemArea_X,ports+12);
   if(!node(0x59029,{ports+12,firstPhase,secondPhase,before.shiftPrevious}))return 2;const auto shiftPrevious=get(MemArea_X,args+3);
   put(MemArea_X,ports+13,id*65536);put(MemArea_X,ports+14,v.position);if(!node(0x590d3,{ports+13,ports+14,ports+4,ports+6}))return 2;
   if(!node(0x59121,{firstPhase,firstAudio})||!node(0x59121,{secondPhase,secondAudio}))return 2;
   std::array<p::Word,512> first{},second{},difference{};for(unsigned i=0;i<frames;++i){first[i]=get(MemArea_X,firstAudio+i);second[i]=get(MemArea_X,secondAudio+i);}
   if(!node(0x5aff2,{0x1f09,secondAudio,firstAudio,firstAudio,before.subtractPrevious}))return 2;const auto subtractPrevious=get(MemArea_X,args+4);for(unsigned i=0;i<frames;++i)difference[i]=get(MemArea_X,firstAudio+i);
   const unsigned destination=*v.gainInPlace?firstAudio:outputBase;if(!node(0x5af5f,{0x1f0d,firstAudio,destination,before.gainPrevious}))return 2;const auto gainPrevious=get(MemArea_X,args+3);
   p::Result result;const auto status=graph.process(*resources,v,input,random,flags,shared,globals,scratch,output,result);if(status!=p::Status::applied){std::cerr<<"native status "<<unsigned(status)<<'\n';return 1;}
   for(auto pair:{std::pair<p::Word,p::Word>{result.detune,detune},{result.pitch,pitch},{result.increment,inc},{result.sharpness,sharp},{result.drift,drift},{result.width,width},{graph.state().phase.initialize,phaseAfter.initialize},{graph.state().phase.phase,phaseAfter.phase},{graph.state().phase.previousAmount,phaseAfter.previousAmount},{graph.state().driftInitialize,marker},{graph.state().driftPhase,driftPhase},{graph.state().shiftPrevious,shiftPrevious},{graph.state().subtractPrevious,subtractPrevious},{graph.state().gainPrevious,gainPrevious}}){++checks;if(pair.first!=pair.second){std::cerr<<"control/state "<<id<<' '<<test<<" native "<<pair.first<<" original "<<pair.second<<'\n';return 1;}}
   for(unsigned i=0;i<frames;++i){if(!equal(result.phases[i],MemArea_X,firstPhase+i,"phase")||!equal(result.shifted[i],MemArea_X,secondPhase+i,"shift")||!equal(output[i],MemArea_X,destination+i,"output"))return 1;for(auto pair:{std::pair<p::Word,p::Word>{result.first[i],first[i]},{result.second[i],second[i]},{result.difference[i],difference[i]}}){++checks;if(pair.first!=pair.second){std::cerr<<"sample/mix "<<id<<' '<<test<<' '<<i<<' '<<pair.first<<' '<<pair.second<<'\n';return 1;}}audioChecks+=6;}
   if(!equal(shared.phaseY58EE9,MemArea_Y,0x58ee9,"shared phase")||!equal(scratch.y34,MemArea_Y,0x34,"Y34")||!equal(globals.sourceSelectorE,MemArea_Y,0xe,"YE")||!equal(shared.yF,MemArea_Y,0xf,"YF")||!equal(random[0],MemArea_Y,0x4a,"RNG0")||!equal(random[1],MemArea_Y,0x4b,"RNG1")||!equal(flags,MemArea_X,header,"cache"))return 1;
   for(unsigned i=0;i<7;++i)if(!equal(shared.y35[i],MemArea_Y,0x35+i,"Y35"))return 1;for(unsigned i=0;i<2;++i)if(!equal(shared.xEF[i],MemArea_X,0x0e + i,"XEF"))return 1;++visits;
  }
 }

 std::uint64_t constructors=0;
 for(unsigned test=0;test<4096;++test){
  std::array<unsigned,13> bound{};for(auto& x:bound)x=rng()&0xffffffu;
  p::Addresses a;unsigned* fields[]={&a.detune,&a.pitch,&a.increment,&a.sharpness,&a.phase,&a.drift,&a.width,&a.shifted,&a.first,&a.second};for(auto field:fields)*field=rng()&0xffffffu;
  const auto c=p::constructPorts(bound,a);if(!c)return 1;
  const auto copy=[&](unsigned entry,const auto& supplied,const auto& expected){unsigned i=0;for(auto x:supplied)put(MemArea_X,ports+i++,x);put(MemArea_P,0x1fe00,0x0bf080);put(MemArea_P,0x1fe01,entry);put(MemArea_P,0x1fe02,0x0af080);put(MemArea_P,0x1fe03,0x1ff00);wr(Reg_R3,args);wr(Reg_R4,ports);if(!run(0x1fe00))return false;for(unsigned j=0;j<expected.size();++j){++checks;++constructors;if((unsigned(get(MemArea_X,args+j))&0xffffffu)!=expected[j]){std::cerr<<"constructor "<<std::hex<<entry<<std::dec<<' '<<test<<' '<<j<<'\n';return false;}}return true;};
  if(!copy(0x5ba3e,std::array<unsigned,3>{{0x5bc41,bound[7],a.detune}},c->detune)||!copy(0x5b9b1,c->pitch,c->pitch)||!copy(0x59228,c->increment,c->increment)||
     !copy(0x5ba3e,std::array<unsigned,3>{{0x590a0,bound[8],a.sharpness}},c->sharpness)||!copy(0x58f42,std::array<unsigned,6>{{a.increment,bound[9],0x566c3,bound[10],bound[11],a.phase}},c->phase)||
     !copy(0x59047,std::array<unsigned,3>{{a.detune,a.increment,a.drift}},c->drift)||!copy(0x59086,c->width,c->width)||!copy(0x59019,std::array<unsigned,3>{{a.width,a.phase,a.shifted}},c->phaseShift)||
     !copy(0x590c3,c->selection,c->selection)||!copy(0x59115,c->sample[0],c->sample[0])||!copy(0x59115,c->sample[1],c->sample[1])||
     !copy(0x5afe0,std::array<unsigned,4>{{0x1f09,a.second,a.first,a.first}},c->subtract)||!copy(0x5af4f,std::array<unsigned,3>{{0x1f0d,a.first,bound[12]}},c->gain))return 1;
 }
 if(!bypasses)return 1;
 std::cout<<"PASS "<<checks<<" exact WavePWM words including "<<audioChecks<<" audio/intermediate words across "<<visits<<" retained visits and "<<constructors<<" constructor words, "<<bypasses<<" real gain bypasses\n";
}

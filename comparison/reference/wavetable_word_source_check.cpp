#include "virion/ti2_wavetable_word_source.hpp"
#include "virion/ti2_advanced_control_descriptors.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;namespace w=virion::ti2::wavetable_word;
int main(int argc,char** argv){
 if(argc!=3&&argc!=4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,value;while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!seed.eof())return 2;
 virion::ti2::WaveLibrary library;std::ifstream file(argv[2]);if(!virion::ti2::loadWaveLibrary(file,library))return 2;
 const auto put=[&](EMemArea m,unsigned a,w::I v){memory.set(m,a,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea m,unsigned a){return w::Word(dsp_lab::sign_extend(memory.get(m,a),24));};const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 const auto run=[&](unsigned entry,unsigned stop=0x1ff00){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop){std::cerr<<"run failed "<<std::hex<<entry<<" at "<<dsp.getPC().var<<'\n';return false;}return true;};
 std::array<w::Word,65> exponential{};for(unsigned i=0;i<65;++i)exponential[i]=get(MemArea_Y,0x5ba8a+i);
 const auto resources=w::Resources::bind(library,exponential,get(MemArea_Y,0x590a0));if(!resources)return 2;
 std::vector<std::array<w::Word,4>> contexts;
 if(argc==4){std::ifstream in(argv[3]);std::array<w::Word,4> c{};while(in>>c[0]>>c[1]>>c[2]>>c[3])contexts.push_back(c);if(!in.eof()||contexts.empty())return 2;}
 std::mt19937 rng(760076);const auto word=[&](){return w::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 unsigned compared=0,controls=0,states=0,constructors=0;w::Graph graph;graph.construct(2);
 for(unsigned id=0;id<100;++id){if(!library.has(id))continue;const auto& wave=library.waves[id];constexpr unsigned data=0x80000,header=0x70000;
  for(unsigned i=0;i<wave.samples.size();++i)put(MemArea_X,data+i,wave.samples[i]);
  put(MemArea_X,header+1,0);put(MemArea_X,header+2,wave.frames-1);put(MemArea_X,header+3,wave.resample);put(MemArea_X,header+4,wave.stride);
  for(unsigned i=0;i<wave.bands.size();++i){const auto& b=wave.bands[i];put(MemArea_X,header+5+4*i,data+b.center);put(MemArea_X,header+6+4*i,b.scale);put(MemArea_X,header+7+4*i,b.resample);put(MemArea_X,header+8+4*i,b.ceiling);}
  put(MemArea_X,0x5ff2b+2*id,1);put(MemArea_X,0x5ff2c+2*id,header);
  for(unsigned test=0;test<128;++test){
   const unsigned exponent=1+test%9,frames=1u<<exponent;
   w::Visit v;v.identity=id;v.frames=frames;v.decodedSampleBase=data;v.actualPhaseTail=std::array<w::Word,2>{{word(),word()}};v.pitch=w::Word(rng()%0x900000)-0x300000;v.position=w::Word(rng()&0x7fffff);v.sharpness=w::Word(rng()&0x7fffff);v.phaseControl=test%5?word():0;v.fmAmount=test%7?word():0;v.fmMode=std::array<int,7>{{0,1,2,65536,131072,3,-1}}[test%7];v.rateY43=0x18b4ec;v.unityY17=0x7fffff;v.rateScaleY59219=65536;v.cacheServiceY545FD=test%2;if(!contexts.empty()){const auto& c=contexts[(id*128+test)%contexts.size()];v.rateY43=c[0];v.rateScaleY59219=c[1];v.unityY17=c[2];v.cacheServiceY545FD=c[3];}
   w::Shared shared;shared.phaseY58EE9=word();for(auto& x:shared.y35)x=word();for(auto& x:shared.xEF)x=word();shared.yF=word();virion::ti2::primary_word::Globals sourceGlobals;sourceGlobals.sourceSelectorE=word();virion::ti2::primary_control::Scratch sourceScratch;sourceScratch.y34=word();
   put(MemArea_Y,0x58ee9,shared.phaseY58EE9);put(MemArea_Y,0x34,sourceScratch.y34);put(MemArea_Y,0xe,sourceGlobals.sourceSelectorE);put(MemArea_Y,0xf,shared.yF);for(unsigned i=0;i<7;++i)put(MemArea_Y,0x35+i,shared.y35[i]);for(unsigned i=0;i<2;++i){put(MemArea_X,0x0e + i,shared.xEF[i]);put(MemArea_X,0x72000+frames+i,(*v.actualPhaseTail)[i]);}
   std::array<w::Word,2> random{{word(),word()}};w::Word flags=word();std::array<w::Word,512> input{},output{};for(auto& x:input)x=word();
   if(test%4==0)graph.restore({w::Word(test%8==0),word(),test%12?word():-8388608});const auto before=graph.state();
   for(unsigned i=0;i<frames;++i)put(MemArea_X,0x74000+i,input[i]);put(MemArea_Y,0x4a,random[0]);put(MemArea_Y,0x4b,random[1]);put(MemArea_X,header,flags);
   put(MemArea_Y,0x20,exponent);put(MemArea_Y,0x22,frames);put(MemArea_Y,0x24,frames-1);put(MemArea_Y,0x25,frames/2);put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,0);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,v.unityY17);put(MemArea_Y,0x43,v.rateY43);put(MemArea_Y,0x59219,v.rateScaleY59219);put(MemArea_Y,0x545fd,v.cacheServiceY545FD);
   constexpr unsigned args=0x71000,ports=0x71100;
   put(MemArea_X,ports,v.pitch);put(MemArea_X,args,ports);put(MemArea_X,args+1,ports+1);put(MemArea_X,args+2,0x1ff00);wr(Reg_R3,args);if(!run(0x59234))return 2;
   const auto inc=w::increment(*resources,v.pitch,v.rateY43,v.unityY17);if(!inc||*inc!=get(MemArea_X,ports+1)){std::cerr<<"increment "<<id<<' '<<test<<' '<<(inc?*inc:0)<<' '<<get(MemArea_X,ports+1)<<'\n';return 1;}++controls;
   put(MemArea_X,ports+2,v.sharpness);put(MemArea_X,args,ports+2);put(MemArea_X,args+1,0x590a0);put(MemArea_X,args+2,ports+3);put(MemArea_X,args+3,0x1ff00);wr(Reg_R3,args);if(!run(0x5ba4c))return 2;
   const auto sharp=w::sharpness(*resources,v.sharpness);if(!sharp||*sharp!=get(MemArea_X,ports+3)){std::cerr<<"sharpness "<<id<<' '<<test<<'\n';return 1;}++controls;
   put(MemArea_X,ports+4,v.phaseControl);put(MemArea_X,ports+5,v.fmAmount);put(MemArea_X,ports+6,v.fmMode);
   const std::array<w::Word,10> phaseArgs{{before.initialize,w::Word(ports+4),w::Word(ports+5),w::Word(ports+1),w::Word(ports+6),0x74000,0x72000,before.phase,before.previousAmount,0x1ff00}};for(unsigned i=0;i<10;++i)put(MemArea_X,args+i,phaseArgs[i]);wr(Reg_R3,args);if(!run(0x58f5c))return 2;const w::State afterPhase{get(MemArea_X,args),get(MemArea_X,args+7),get(MemArea_X,args+8)};
   put(MemArea_X,ports+7,id*65536);put(MemArea_X,ports+8,v.position);put(MemArea_X,args,ports+7);put(MemArea_X,args+1,ports+8);put(MemArea_X,args+2,ports+1);put(MemArea_X,args+3,ports+3);put(MemArea_X,args+4,0x1ff00);wr(Reg_R3,args);if(!run(0x590d3))return 2;
   const auto selected=w::select(wave,*inc,v.position,*sharp,v.rateScaleY59219,v.unityY17);
   if(!selected||selected->scale!=get(MemArea_Y,0x34)||selected->center+data!=unsigned(get(MemArea_Y,0x35))||selected->blend!=get(MemArea_Y,0x37)||selected->ratio!=get(MemArea_Y,0x38)){std::cerr<<"selector "<<id<<' '<<test<<" ratio "<<(selected?selected->ratio:0)<<' '<<get(MemArea_Y,0x38)<<'\n';return 1;}controls+=4;
   put(MemArea_X,args,0x72000);put(MemArea_X,args+1,0x73000);put(MemArea_X,args+2,0x1ff00);wr(Reg_R3,args);if(!run(0x59121))return 2;
   w::Result result;const auto status=graph.process(*resources,v,input,random,flags,shared,sourceGlobals,sourceScratch,output,result);if(status!=w::Status::applied){std::cerr<<"native status "<<unsigned(status)<<' '<<id<<' '<<test<<'\n';return 1;}
   for(unsigned i=0;i<frames;++i){if(result.phases[i]!=get(MemArea_X,0x72000+i)){std::cerr<<"phase publication\n";return 1;}++compared;if(output[i]!=get(MemArea_X,0x73000+i)){std::cerr<<"audio "<<id<<' '<<test<<' '<<i<<" native "<<output[i]<<" actual "<<get(MemArea_X,0x73000+i)<<'\n';return 1;}++compared;}
   if(graph.state().initialize!=afterPhase.initialize||graph.state().phase!=afterPhase.phase||graph.state().previousAmount!=afterPhase.previousAmount){std::cerr<<"phase state\n";return 1;}states+=3;
   if(shared.phaseY58EE9!=get(MemArea_Y,0x58ee9)){std::cerr<<"phase scratch\n";return 1;}
   if(sourceScratch.y34!=get(MemArea_Y,0x34)||sourceGlobals.sourceSelectorE!=get(MemArea_Y,0xe)||shared.yF!=get(MemArea_Y,0xf)){std::cerr<<"canonical scratch\n";return 1;}
   for(unsigned i=0;i<7;++i)if(shared.y35[i]!=get(MemArea_Y,0x35+i)){std::cerr<<"scratch Y "<<std::hex<<0x35+i<<std::dec<<" id "<<id<<" test "<<test<<" native "<<shared.y35[i]<<" actual "<<get(MemArea_Y,0x35+i)<<'\n';return 1;}
   for(unsigned i=0;i<2;++i)if(shared.xEF[i]!=get(MemArea_X,0x0e + i)){std::cerr<<"scratch EF "<<id<<' '<<test<<" i "<<i<<" native "<<shared.xEF[i]<<" actual "<<get(MemArea_X,0x0e + i)<<'\n';return 1;}states+=13;
   if(random[0]!=get(MemArea_Y,0x4a)||random[1]!=get(MemArea_Y,0x4b)||flags!=get(MemArea_X,header)){std::cerr<<"shared state\n";return 1;}states+=3;
  }
 }
 for(unsigned test=0;test<4096;++test){
  constexpr unsigned ports=0x71200,args=0x71400;
  std::array<unsigned,6> supplied{};for(unsigned i=0;i<6;++i){supplied[i]=rng()&0xffffffu;put(MemArea_X,ports+i,supplied[i]);}
  put(MemArea_P,0x1fe00,0x0bf080);put(MemArea_P,0x1fe01,0x58f42);put(MemArea_P,0x1fe02,0x0af080);put(MemArea_P,0x1fe03,0x1ff00);
  wr(Reg_R3,args);wr(Reg_R4,ports);if(!run(0x1fe00))return 2;
  const std::array<unsigned,9> expected{{0x10000,supplied[4],supplied[1],supplied[0],supplied[2],supplied[3],supplied[5],0,0x800000}};
  for(unsigned i=0;i<9;++i){if(unsigned(get(MemArea_X,args+i))%0x1000000u!=expected[i]){std::cerr<<"constructor "<<test<<' '<<i<<'\n';return 1;}++constructors;}
  const auto copyConstructor=[&](unsigned entry,const auto& values,const auto& expectedValues){for(unsigned i=0;i<values.size();++i)put(MemArea_X,ports+i,values[i]);put(MemArea_P,0x1fe01,entry);wr(Reg_R3,args);wr(Reg_R4,ports);if(!run(0x1fe00))return false;for(unsigned i=0;i<expectedValues.size();++i){if(unsigned(get(MemArea_X,args+i))%0x1000000u!=expectedValues[i])return false;++constructors;}return true;};
  std::array<unsigned,13> templatePorts{};for(auto& at:templatePorts)at=rng()&0xffffffu;const unsigned increment=rng()&0xffffffu,sharp=rng()&0xffffffu,phase=rng()&0xffffffu;const auto construction=w::constructPorts(templatePorts,increment,sharp,phase);if(!construction)return 1;
  if(!copyConstructor(0x59228,std::array<unsigned,2>{{templatePorts[0],increment}},construction->pitch)||
     !copyConstructor(0x5ba3e,std::array<unsigned,3>{{0x590a0,templatePorts[8],sharp}},construction->sharpness)||
     !copyConstructor(0x58f42,std::array<unsigned,6>{{increment,templatePorts[9],0x566c3,templatePorts[10],templatePorts[11],phase}},construction->phase)||
     !copyConstructor(0x590c3,std::array<unsigned,4>{{templatePorts[3],templatePorts[1],increment,sharp}},construction->selection)||
     !copyConstructor(0x59115,std::array<unsigned,2>{{phase,templatePorts[12]}},construction->sample)){std::cerr<<"model2 bound constructor\n";return 1;}
  w::Graph fresh;if(!fresh.construct(2)||fresh.state().initialize!=0x10000||fresh.state().phase!=0||fresh.state().previousAmount!=-8388608)return 1;
 }
 namespace ac=virion::ti2::advanced_control;namespace pc=virion::ti2::part_control;
 unsigned descriptors=0;
 for(unsigned test=0;test<65536;++test){
  pc::PartSnapshot part;part.originalR1=0x70040;for(auto& x:part.x)x=word();for(auto& y:part.y)y=word();
  part.x[0x40+0x127]=w::Word((test%4)*65536);part.y[0x40+0x127]=w::Word(((test/4)%4)*65536);part.x[0x40+9]=test%3?0x685:0x6a0;part.x[0x40+0x20]=test%2?0x50201:word();
  virion::ti2::source_owner::Sources sources;for(auto& x:sources.words)x=word();pc::PhysicalWorkingCopy physical;for(auto& x:physical.x)x=word();for(auto& y:physical.y)y=word();
  virion::ti2::primary_word::Globals globals;for(auto& x:globals.y46A45)x=word();if(test%7==0)globals.y46A45[8]=0;
  virion::ti2::primary_word::Cache cache;for(auto& x:cache.x)x=word();for(auto& y:cache.y)y=word();virion::ti2::primary_control::Scratch scratch;for(auto& x:scratch.x566B2)x=word();
  ac::Inputs in{word(),word(),word(),1};
  for(unsigned i=0;i<part.x.size();++i){put(MemArea_X,part.originalR1-0x40+i,part.x[i]);put(MemArea_Y,part.originalR1+0x169-0x40+i,part.y[i]);}
  for(unsigned i=0;i<50;++i){put(MemArea_X,0x50+i,physical.x[i]);put(MemArea_Y,0x50+i,physical.y[i]);}
  for(unsigned i=0;i<28;++i)put(MemArea_Y,0x46a45+i,globals.y46A45[i]);for(unsigned i=0;i<20;++i)put(MemArea_X,0x566b2+i,scratch.x566B2[i]);
  for(unsigned i=0;i<12;++i){put(MemArea_X,0xb1c+i,cache.x[i]);put(MemArea_Y,0xb1c+i,cache.y[i]);}for(unsigned i=0;i<7;++i)put(MemArea_Y,7+i,sources.words[i]);
  put(MemArea_X,0x1f81,in.controllerX1F81);put(MemArea_X,0x484b7,in.rateX484B7);put(MemArea_X,0x1e70,in.rateX1E70);put(MemArea_Y,0x16,1);
  wr(Reg_R0,0x50);wr(Reg_R1,part.originalR1);wr(Reg_R4,part.originalR1+0x169);if(!run(0x566c6,0x56782))return 2;
  const auto result=ac::prepare(part,sources,physical,globals,cache,scratch,in);if(!result)return 2;
  for(unsigned i=0;i<20;++i){if(scratch.x566B2[i]!=get(MemArea_X,0x566b2+i)){std::cerr<<"descriptor "<<test<<" at "<<std::hex<<0x566b2+i<<std::dec<<" native "<<scratch.x566B2[i]<<" actual "<<get(MemArea_X,0x566b2+i)<<'\n';return 1;}++descriptors;}
  for(unsigned i=0;i<28;++i){if(globals.y46A45[i]!=get(MemArea_Y,0x46a45+i)){std::cerr<<"global descriptor\n";return 1;}++descriptors;}
  for(unsigned i=0;i<12;++i){if(cache.x[i]!=get(MemArea_X,0xb1c+i)||cache.y[i]!=get(MemArea_Y,0xb1c+i)){std::cerr<<"cache descriptor\n";return 1;}descriptors+=2;}
  if(scratch.y34!=get(MemArea_Y,0x34)||physical.y[0x23]!=get(MemArea_Y,0x73)){std::cerr<<"physical descriptor\n";return 1;}descriptors+=2;
 }
 std::cout<<"PASS "<<compared<<" exact full Wavetable source audio words, "<<controls<<" producer/selector words, "<<states<<" shared states, "<<constructors<<" constructors, "<<descriptors<<" descriptor words\n";
}

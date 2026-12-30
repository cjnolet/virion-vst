#include "virion/ti2_formant_word_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;namespace g=virion::ti2::formant_word;namespace w=g::w;
int main(int argc,char** argv){try{
 if(argc<3||argc>4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream seed(argv[1]);unsigned area,at,value;while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!seed.eof())return 2;}
 virion::ti2::WaveLibrary library;{std::ifstream f(argv[2]);if(!virion::ti2::loadWaveLibrary(f,library))return 2;}
 std::vector<int> rates;if(argc==4){std::ifstream f(argv[3]);int x;while(f>>x)rates.push_back(x);if(!f.eof()||rates.empty())return 2;}
 const auto put=[&](EMemArea m,unsigned at,g::I v){memory.set(m,at,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea m,unsigned at){return g::Word(dsp_lab::sign_extend(memory.get(m,at),24));};const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 std::array<g::Word,65> exp;for(unsigned i=0;i<65;++i)exp[i]=get(MemArea_Y,0x5ba8a+i);g::Resources resource;resource.shared.wave=*w::Resources::bind(library,exp,get(MemArea_Y,0x590a0));for(unsigned i=0;i<13;++i)resource.shared.pitchWarp[i]=get(MemArea_Y,0x59280+i);for(unsigned i=0;i<129;++i)resource.shared.window[i]=get(MemArea_Y,0x58e68+i);for(unsigned i=0;i<33;++i)resource.shared.spread[i]=get(MemArea_Y,0x5bc42+i);resource.pitchBase={get(MemArea_X,0x568ea),get(MemArea_X,0x568eb)};if(!resource.valid())return 2;
 constexpr unsigned args=0x71000,port=0x70000,rawPhase=0x72000,halfPhase=0x72400,scaledA=0x72800,scaledB=0x72c00,audioA=0x73000,audioB=0x73400,out=0x73800,inputAt=0x73c00;
 const auto run=[&](unsigned pc,std::initializer_list<g::Word> values){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);unsigned i=0;for(auto v:values)put(MemArea_X,args+i++,v);put(MemArea_X,args+i,0x1ff00);wr(Reg_R3,args);dsp.setPC(pc);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ff00&&steps++<200000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ff00)throw std::runtime_error("original timeout");};
 std::uint64_t checked=0;const auto check=[&](const char* label,g::I a,g::I b,unsigned model,unsigned scenario,unsigned visit,unsigned i=0){++checked;if(a!=b){std::cerr<<"FAIL "<<label<<" model="<<model<<" scenario="<<scenario<<" visit="<<visit<<" i="<<i<<" native="<<a<<" original="<<b<<'\n';throw std::runtime_error(label);}};
 std::mt19937 rng(820082);const auto word=[&](){return g::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 // Verify the exact firmware dispatch and literal model graph identity.
 for(unsigned model:{6u,7u})check("dispatch",memory.get(MemArea_X,0x567ca+model),model==6?0x568a2:0x56973,model,0,0);
 for(unsigned model:{6u,7u})for(unsigned scenario=0;scenario<128;++scenario){
  unsigned id=scenario%100;while(!library.has(id))id=(id+1)%100;const auto& wave=library.waves[id];constexpr unsigned data=0x80000,header=0x79000;
  for(unsigned i=0;i<wave.samples.size();++i)put(MemArea_X,data+i,wave.samples[i]);put(MemArea_X,header+1,0);put(MemArea_X,header+2,wave.frames-1);put(MemArea_X,header+3,wave.resample);put(MemArea_X,header+4,wave.stride);
  for(unsigned i=0;i<wave.bands.size();++i){const auto& b=wave.bands[i];put(MemArea_X,header+5+4*i,data+b.center);put(MemArea_X,header+6+4*i,b.scale);put(MemArea_X,header+7+4*i,b.resample);put(MemArea_X,header+8+4*i,b.ceiling);}put(MemArea_X,0x5ff2b+2*id,1);put(MemArea_X,0x5ff2c+2*id,header);
  g::Graph graph;if(!graph.construct(model))return 2;
  w::Shared shared;for(auto& v:shared.y35)v=word();for(auto& v:shared.xEF)v=word();shared.yF=word();shared.phaseY58EE9=word();virion::ti2::primary_word::Globals globals;globals.sourceSelectorE=word();virion::ti2::primary_control::Scratch scratch;scratch.y34=word();
  std::array<g::Word,2> random{{word(),word()}};g::Word flags=word();
  for(unsigned visit=0;visit<12;++visit){
   const unsigned exponent=1+(scenario+visit)%9,frames=1u<<exponent;g::Visit v;v.identity=id;v.frames=frames;v.actualFillArgument=0x1f03;v.decodedSampleBase=data;v.actualPhaseTails=std::array<std::array<g::Word,2>,2>{{{{word(),word()}},{{word(),word()}}}};
   v.formantBaseX1E70=visit%3?word():get(MemArea_X,0x1e70);v.pitch=g::Word(rng()%0x800000)-0x200000;v.position=rng()&0x7fffff;v.sharpness=rng()&0x7fffff;v.center=rng()&0x7fffff;v.separation=rng()&0x7fffff;v.detune=visit%3?rng()&0x7fffff:0;v.phaseControl=visit%4?word():0;v.fmAmount=visit%4?word():0;v.fmMode=std::array<int,4>{{0,0x10000,0x20000,3}}[visit%4];v.rateY43=rates.empty()?0x18b4ec:rates[(scenario*12+visit)%rates.size()];v.unityY17=v.unityX1F04=0x7fffff;v.rateScaleY59219=0x10000;v.cacheServiceY545FD=visit%2;v.separationScaleX1E77=0x300000;v.detuneScaleX5CCAA=32768;v.driftTokenX54146=0x10000;
   g::Buffer input{},output{};for(auto& x:input)x=word();const auto old=graph.state();auto expected=old;
   put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,v.unityY17);put(MemArea_Y,0x20,exponent);put(MemArea_Y,0x22,frames);put(MemArea_Y,0x24,frames-1);put(MemArea_Y,0x25,frames/2);put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,0);put(MemArea_Y,0x43,v.rateY43);put(MemArea_Y,0x59219,v.rateScaleY59219);put(MemArea_Y,0x545fd,v.cacheServiceY545FD);put(MemArea_X,0x1e70,*v.formantBaseX1E70);put(MemArea_X,0x54146,v.driftTokenX54146);put(MemArea_X,0x5ccaa,v.detuneScaleX5CCAA);put(MemArea_X,header,flags);put(MemArea_Y,0x4a,random[0]);put(MemArea_Y,0x4b,random[1]);put(MemArea_Y,0x58ee9,shared.phaseY58EE9);put(MemArea_Y,0x34,scratch.y34);put(MemArea_Y,0xe,globals.sourceSelectorE);put(MemArea_Y,0xf,shared.yF);for(unsigned i=0;i<7;++i)put(MemArea_Y,0x35+i,shared.y35[i]);for(unsigned i=0;i<2;++i)put(MemArea_X,0x0e + i,shared.xEF[i]);for(unsigned i=0;i<frames;++i)put(MemArea_X,inputAt+i,input[i]);
   for(unsigned i=0;i<2;++i){put(MemArea_X,scaledA+frames+i,(*v.actualPhaseTails)[0][i]);put(MemArea_X,scaledB+frames+i,(*v.actualPhaseTails)[1][i]);}
   put(MemArea_X,port,v.pitch);put(MemArea_X,port+1,v.position);put(MemArea_X,port+2,v.sharpness);put(MemArea_X,port+3,v.center);put(MemArea_X,port+4,v.separation);put(MemArea_X,port+5,v.detune);put(MemArea_X,port+6,v.phaseControl);put(MemArea_X,port+7,v.fmAmount);put(MemArea_X,port+8,v.fmMode);put(MemArea_X,port+9,id*65536);put(MemArea_X,port+10,v.separationScaleX1E77);
   run(0x59234,{port,port+20});if(model==7)run(0x5b90e,{port+20,-1,port+20});run(0x5ba4c,{port+2,0x590a0,port+21});
   const unsigned formantCenter=model==7?port+32:port+23;
   run(0x5b975,{port,g::Word(model==6?0x568ea:0x568eb),g::Word(formantCenter)});
   run(0x5b944,{0x1e70,g::Word(formantCenter),g::Word(formantCenter)});
   run(0x5b944,{port+3,g::Word(formantCenter),g::Word(formantCenter)});
   if(model==7){run(0x5b98e,{port+4,port+10,port+22});run(0x5b944,{port+22,g::Word(formantCenter),port+23});run(0x5b975,{port+22,g::Word(formantCenter),port+24});}
   for(unsigned voice=0;voice<(model==7?2u:1u);++voice)run(0x592d2,{g::Word(port+23+voice),port+20,g::Word(port+25+2*voice),7,g::Word(port+26+2*voice)});
   run(0x58f5c,{old.phase.initialize,port+6,port+7,port+20,port+8,inputAt,rawPhase,old.phase.phase,old.phase.previousAmount});expected.phase={get(MemArea_X,args),get(MemArea_X,args+7),get(MemArea_X,args+8)};
   if(model==7)run(0x58ff0,{port+20,0x1f04,rawPhase,halfPhase});
   if(model==7)run(0x5ba4c,{port+5,0x5bc41,port+30});
   for(unsigned voice=0;voice<(model==7?2u:1u);++voice){const unsigned phaseAt=voice?halfPhase:rawPhase,scaled=voice?scaledB:scaledA;
    run(0x5afc4,{g::Word(port+25+2*voice),g::Word(phaseAt),g::Word(scaled),old.scalePrevious[voice],7});expected.scalePrevious[voice]=get(MemArea_X,args+3);
    if(model==7){if(voice)run(0x5b92c,{port+30,port+30,0});run(0x59058,{port+30,g::Word(port+26+2*voice),port+31,old.driftInitialize[voice],old.driftPhase[voice]});expected.driftInitialize[voice]=get(MemArea_X,args+3);expected.driftPhase[voice]=get(MemArea_X,args+4);run(0x59029,{port+31,g::Word(scaled),g::Word(scaled),old.shiftPrevious[voice]});expected.shiftPrevious[voice]=get(MemArea_X,args+3);}
   }
   for(unsigned voice=0;voice<(model==7?2u:1u);++voice){run(0x590d3,{port+9,port+1,g::Word(port+26+2*voice),port+21});run(0x59121,{g::Word(voice?scaledB:scaledA),g::Word(voice?audioB:audioA)});}
   if(model==6)run(0x5af00,{0x1f03,audioB});run(0x591ec,{rawPhase,audioA,audioB,out});
   g::Result result;const auto status=graph.process(resource,v,input,random,flags,shared,globals,scratch,output,result);check("status",unsigned(status),unsigned(g::Status::applied),model,scenario,visit);
   check("increment",result.increment,get(MemArea_X,port+20),model,scenario,visit);check("sharpness",result.sharpness,get(MemArea_X,port+21),model,scenario,visit);
   for(unsigned voice=0;voice<(model==7?2u:1u);++voice){check("center",result.center[voice],get(MemArea_X,port+23+voice),model,scenario,visit,voice);check("ratio",result.ratio[voice],get(MemArea_X,port+25+2*voice),model,scenario,visit,voice);check("grain increment",result.grainIncrement[voice],get(MemArea_X,port+26+2*voice),model,scenario,visit,voice);for(unsigned i=0;i<frames;++i)check("scaled",result.scaled[voice][i],get(MemArea_X,(voice?scaledB:scaledA)+i),model,scenario,visit,i);}
   for(unsigned i=0;i<frames;++i){check("phase",result.phases[i],get(MemArea_X,rawPhase+i),model,scenario,visit,i);check("sample A",result.sampled[0][i],get(MemArea_X,audioA+i),model,scenario,visit,i);check("sample B",result.sampled[1][i],get(MemArea_X,audioB+i),model,scenario,visit,i);check("audio",output[i],get(MemArea_X,out+i),model,scenario,visit,i);if(model==7)check("half",result.half[i],get(MemArea_X,halfPhase+i),model,scenario,visit,i);}
   const auto& state=graph.state();check("phase init",state.phase.initialize,expected.phase.initialize,model,scenario,visit);check("phase history",state.phase.phase,expected.phase.phase,model,scenario,visit);check("amount history",state.phase.previousAmount,expected.phase.previousAmount,model,scenario,visit);
   for(unsigned i=0;i<2;++i){check("scale history",state.scalePrevious[i],expected.scalePrevious[i],model,scenario,visit,i);check("drift init",state.driftInitialize[i],expected.driftInitialize[i],model,scenario,visit,i);check("drift phase",state.driftPhase[i],expected.driftPhase[i],model,scenario,visit,i);check("shift history",state.shiftPrevious[i],expected.shiftPrevious[i],model,scenario,visit,i);check("random",random[i],get(MemArea_Y,0x4a+i),model,scenario,visit,i);check("XEF",shared.xEF[i],get(MemArea_X,0x0e + i),model,scenario,visit,i);}
   check("flags",flags,get(MemArea_X,header),model,scenario,visit);check("Y34",scratch.y34,get(MemArea_Y,0x34),model,scenario,visit);check("YE",globals.sourceSelectorE,get(MemArea_Y,0xe),model,scenario,visit);check("YF",shared.yF,get(MemArea_Y,0xf),model,scenario,visit);check("phase scratch",shared.phaseY58EE9,get(MemArea_Y,0x58ee9),model,scenario,visit);for(unsigned i=0;i<7;++i)check("Y35",shared.y35[i],get(MemArea_Y,0x35+i),model,scenario,visit,i);
  }
 }

 for(unsigned trial=0;trial<1024;++trial){
  std::array<unsigned,13> ports{};for(auto& at:ports)at=rng()&0xffffffu;g::Addresses a;for(auto* at:{&a.increment,&a.sharpness,&a.spread,&a.drift,&a.phase,&a.half,&a.formantCenter})*at=rng()&0xffffffu;for(auto* row:{&a.center,&a.ratio,&a.grainIncrement,&a.scaled,&a.audio})for(auto& at:*row)at=rng()&0xffffffu;
  const auto constructor=[&](unsigned entry,const auto& supplied,const auto& expected){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned k=0;k<8;++k)wr(EReg(Reg_M0+k),0xffffff);for(unsigned k=0;k<supplied.size();++k)put(MemArea_X,0x74400+k,supplied[k]);wr(Reg_R4,0x74400);wr(Reg_R3,0x74800);put(MemArea_P,0x1fe00,0x0bf080);put(MemArea_P,0x1fe01,entry);put(MemArea_P,0x1fe02,0x0af080);put(MemArea_P,0x1fe03,0x1ff00);dsp.setPC(0x1fe00);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ff00&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ff00)throw std::runtime_error("constructor timeout");for(unsigned k=0;k<expected.size();++k)check("constructor",unsigned(get(MemArea_X,0x74800+k))&0xffffffu,expected[k],0,trial,entry,k);};
  for(unsigned model:{6u,7u}){const auto c=g::constructPorts(model,ports,a,0x1f03);if(!c)return 2;
   constructor(0x5b967,c->formantSubtract,c->formantSubtract);constructor(0x5b936,c->formantBase,c->formantBase);constructor(0x5b936,c->formantCenter,c->formantCenter);
   constructor(0x59228,std::array<unsigned,2>{{ports[0],a.increment}},c->pitch);
   constructor(0x5ba3e,std::array<unsigned,3>{{0x590a0,ports[8],a.sharpness}},c->sharpness);
   constructor(0x58f42,std::array<unsigned,6>{{a.increment,ports[9],0x566c3,ports[10],ports[11],a.phase}},c->phase);
   constructor(0x591dc,std::array<unsigned,4>{{a.phase,a.audio[0],a.audio[1],ports[12]}},c->window);
   if(model==6)constructor(0x5aef4,std::array<unsigned,2>{{0x1f03,a.audio[1]}},c->fill);
   else{constructor(0x5b900,std::array<unsigned,3>{{a.increment,a.increment,0xffffff}},c->shift);constructor(0x5b980,std::array<unsigned,3>{{ports[5],0x1e77,a.spread}},c->separation);constructor(0x5b936,std::array<unsigned,3>{{a.spread,a.formantCenter,a.center[0]}},c->sum);constructor(0x5b967,std::array<unsigned,3>{{a.spread,a.formantCenter,a.center[1]}},c->difference);constructor(0x58fe0,std::array<unsigned,4>{{a.increment,0x1f04,a.phase,a.half}},c->half);constructor(0x5ba3e,std::array<unsigned,3>{{0x5bc41,ports[7],a.spread}},c->spread);constructor(0x5b91e,std::array<unsigned,3>{{a.spread,a.spread,0}},c->negateSpread);}
   for(unsigned voice=0;voice<(model==7?2u:1u);++voice){constructor(0x592c0,std::array<unsigned,5>{{a.center[voice],a.increment,a.ratio[voice],a.grainIncrement[voice],7}},c->ratio[voice]);constructor(0x5afb2,std::array<unsigned,4>{{a.ratio[voice],voice?a.half:a.phase,a.scaled[voice],7}},c->scale[voice]);constructor(0x590c3,std::array<unsigned,4>{{ports[3],ports[1],a.grainIncrement[voice],a.sharpness}},c->selection[voice]);constructor(0x59115,std::array<unsigned,2>{{a.scaled[voice],a.audio[voice]}},c->sample[voice]);if(model==7){constructor(0x59047,std::array<unsigned,3>{{a.spread,a.grainIncrement[voice],a.drift}},c->drift[voice]);constructor(0x59019,std::array<unsigned,3>{{a.drift,a.scaled[voice],a.scaled[voice]}},c->phaseShift[voice]);}}
  }
 }
 std::cout<<"PASS "<<checked<<" exact Formant6/7 control, literal-node output, retained histories, canonical scratch and random words\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

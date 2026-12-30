#include "virion/ti2_filterbank_ring.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <random>
#include <vector>
#include <string>
using namespace dsp56k;
namespace r=virion::ti2_filterbank::ring;
struct Node{unsigned descriptor;std::vector<unsigned> args;};
int main(int argc,char**argv){try {
 if(argc!=4&&argc!=5)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 std::ifstream f(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
 const auto resource=r::Resources::parse(bytes.data(),bytes.size());if(!resource)return 2;
 std::ifstream plan(argv[3]);std::vector<Node> nodes;std::string line;
 while(std::getline(plan,line)){std::istringstream s(line);Node n{};s>>std::hex>>n.descriptor;unsigned a;while(s>>std::hex>>a)n.args.push_back(a);nodes.push_back(n);}
 if(nodes.size()!=19)throw std::runtime_error("node count");
 const auto put=[&](EMemArea a,unsigned at,int v){memory.set(a,at,unsigned(v)&0xffffffu);};
 const auto get=[&](EMemArea a,unsigned at){return r::wrapWord(memory.get(a,at));};
 const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};
 const auto reg=[&](EReg reg){TReg24 v;dsp.readReg(reg,v);return unsigned(v.var);};
 const auto run=[&](unsigned entry,const std::vector<unsigned>& args){
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));
  put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x71000&&steps++<100000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("helper timeout");
 };
 struct Live {int rate; r::Context context;};std::vector<Live> live;
 if(argc==5){std::ifstream f(argv[4]);Live value;while(f>>value.rate>>value.context.stamp54146>>value.context.randomY4A>>value.context.randomY4B)live.push_back(value);if(!f.eof()||live.empty())return 2;}
 std::mt19937 rng(580058);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};
 unsigned controlWords=0,audioWords=0,stateWords=0,phaseWords=0,constructorWords=0;
 const auto check=[&](const char* field,int actual,int expected,unsigned test,unsigned index){
  if(actual==expected)return;std::cerr<<"FAIL "<<field<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(field);
 };
 for(unsigned test=0;test<4096;++test) {
  const unsigned d=std::array<unsigned,3>{{0x58ef6,0x59023,0x5af90}}[test%3],count=d==0x58ef6?2:d==0x59023?3:4,extra=d==0x58ef6?2:1;
  std::array<unsigned,4> args{};for(unsigned i=0;i<count;++i){args[i]=rng()&0xffffff;put(MemArea_X,0x70100+i,int(args[i]));}
  for(unsigned i=0;i<count+extra;++i)put(MemArea_X,0x70200+i,0x123456);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R3,0x70200);wr(Reg_R4,0x70100);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,int(memory.get(MemArea_P,d+1)));dsp.setPC(0x1ef0);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
  std::array<unsigned,5> expected{};
  if(d==0x58ef6)expected={0,args[0],args[1],0xa00000,0};
  else if(d==0x59023)expected={args[0],args[1],args[2],0x800000,0};
  else expected={args[0],args[1],args[2],0x800000,args[3]};
  for(unsigned i=0;i<count+extra;++i){check("constructor",get(MemArea_X,0x70200+i),r::wrapWord(expected[i]),test,i);++constructorWords;}
  check("constructor R3",int(reg(Reg_R3)),int(0x70200+count+extra),test,0);check("constructor R4",int(reg(Reg_R4)),int(0x70100+count),test,0);constructorWords+=2;
 }
 r::Graph graph;r::Context context{};
 unsigned oldStamp=0,oldPhase=0xa00000,oldOffset=0x800000,previousMix=0;
 std::array<unsigned,2> dry{{0x800000,0x800000}},wet{{0x800000,0x800000}};
 for(unsigned test=0;test<32768;++test) {
  const unsigned local=test%8192,layoutId=test/8192;
  const r::Layout layout{{bool(layoutId&1),bool(layoutId&2)}};
  if(!local){if(!graph.construct())throw std::runtime_error("construct");oldStamp=0;oldPhase=0xa00000;oldOffset=0x800000;previousMix=0;dry.fill(0x800000);wet.fill(0x800000);context={word(),word(),word()};}
  virion::ti2_filterbank::StoredControls raw{65536,int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),word(),word(),word()};
  if(local<128){raw.mix=int(local*65536);raw.frequency=int(local*65536);raw.resonance=int((127-local)*65536);}
  if(local<4||(local>=8&&local<12))raw.mix=0;if(local>=4&&local<8)raw.mix=0x7fffff;
  if(local%13==0)raw.frequency=0x400000;
  if(local%17==0)context.stamp54146=word();
  const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];auto rate=resource->rateWords[(test/64)%2];
  if(!live.empty()&&local%257==0){const auto& seed=live[(test/257)%live.size()];context=seed.context;rate=seed.rate;}
  put(MemArea_Y,0x43,rate);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,resource->limit);put(MemArea_X,0x54146,context.stamp54146);put(MemArea_Y,0x4a,context.randomY4A);put(MemArea_Y,0x4b,context.randomY4B);
  put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x24,int(frames-1));put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x27,0);put(MemArea_Y,0x20,6);
  unsigned rawIndex=0;for(auto v:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+rawIndex++,v);
  const auto controls=r::controls(*resource,raw,rate);if(!controls)throw std::runtime_error("controls");
  if(!graph.begin(*resource,raw,rate,frames,6,context,layout))throw std::runtime_error("begin");
  std::array<std::array<int,128>,2> expected{};
  for(unsigned i=0;i<frames;++i){
   std::array<int,2> input{{local%19?word():0,local%19?word():0}},existing{{word(),word()}};
   for(unsigned ch=0;ch<2;++ch){put(MemArea_X,(ch?0x72200:0x72000)+i,input[ch]);put(MemArea_X,(ch?0x73200:0x73000)+i,existing[ch]);}
   const auto value=graph.step(*resource,input,existing);if(!value)throw std::runtime_error("step");for(unsigned ch=0;ch<2;++ch)expected[ch][i]=(*value)[ch];
  }
  run(memory.get(MemArea_P,0x54e05),{0x56699,previousMix,2,0x71000});
  const bool skipped=reg(Reg_R3)==0x70005;
  check("guard",int(skipped),int(graph.skipped()),test,0);previousMix=unsigned(raw.mix);check("guard history",get(MemArea_X,0x70001),graph.previousMix(),test,0);++stateWords;
  if(!skipped) {
   unsigned dryIndex=0,wetIndex=0;
   for(const auto& n:nodes){if(n.descriptor==0x54e05)continue;auto args=n.args;
    for(auto& a:args){if(layout.outputInPlace[0]&&a==0x73000)a=0x72000;if(layout.outputInPlace[1]&&a==0x73200)a=0x72200;}
    if(n.descriptor==0x58ef6)args={oldStamp,args[0],args[1],oldPhase};
    if(n.descriptor==0x59023)args.push_back(oldOffset);
    if(n.descriptor==0x5af90)args={args[0],args[1],args[2],dry[dryIndex],args[3]};
    if(n.descriptor==0x5afec)args.push_back(wet[wetIndex]);
    run(memory.get(MemArea_P,n.descriptor),args);
    if(n.descriptor==0x5ba27){check("mix shape",get(MemArea_X,args[2]),controls->mixShape,test,0);++controlWords;}
    if(n.descriptor==0x5ba0c){check("mix gain",get(MemArea_X,args[3]),controls->mixGain,test,0);++controlWords;}
    if(n.descriptor==0x5bb62){check("dry gain",get(MemArea_X,args[2]),controls->dry,test,0);check("wet gain",get(MemArea_X,args[3]),controls->wet,test,0);controlWords+=2;}
    if(n.descriptor==0x5922e){check("rate factor",get(MemArea_X,args[1]),controls->rateFactor,test,0);++controlWords;}
    if(n.descriptor==0x5ba6a){check("frequency",get(MemArea_X,args[2]),controls->frequency,test,0);++controlWords;}
    if(n.descriptor==0x5b988){check("phase rate",get(MemArea_X,args[2]),controls->phaseRate,test,0);++controlWords;}
    if(n.descriptor==0x5b96f){check("phase offset",get(MemArea_X,args[2]),controls->phaseOffset,test,0);++controlWords;}
    if(n.descriptor==0x58ef6){oldStamp=unsigned(get(MemArea_X,0x70000))&0xffffff;oldPhase=unsigned(get(MemArea_X,0x70003))&0xffffff;check("stamp",r::wrapWord(oldStamp),graph.stamp(),test,0);check("phase",r::wrapWord(oldPhase),graph.phase(),test,0);stateWords+=2;}
    if(n.descriptor==0x59023){oldOffset=unsigned(get(MemArea_X,0x70003))&0xffffff;check("offset",r::wrapWord(oldOffset),graph.offset(),test,0);++stateWords;}
    if(n.descriptor==0x58ef6||n.descriptor==0x59023){const auto lane=n.descriptor==0x58ef6?0u:1u;for(unsigned i=0;i<frames;++i){check("phase vector",get(MemArea_X,(lane?0x72600:0x72400)+i),graph.phaseWords()[lane][i],test,lane*128+i);++phaseWords;}}
    if(n.descriptor==0x5af90){dry[dryIndex]=unsigned(get(MemArea_X,0x70003))&0xffffff;check("dry history",r::wrapWord(dry[dryIndex]),graph.dryHistory()[dryIndex].previousTarget,test,dryIndex);++dryIndex;++stateWords;}
    if(n.descriptor==0x5afec){wet[wetIndex]=unsigned(get(MemArea_X,0x70004))&0xffffff;check("wet history",r::wrapWord(wet[wetIndex]),graph.wetHistory()[wetIndex].previousTarget,test,wetIndex);++wetIndex;++stateWords;}
   }
  }
  check("sharedA",get(MemArea_Y,0x4a),context.randomY4A,test,0);check("sharedB",get(MemArea_Y,0x4b),context.randomY4B,test,0);stateWords+=2;
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){const unsigned base=layout.outputInPlace[ch]?(ch?0x72200:0x72000):(ch?0x73200:0x73000);check("audio",get(MemArea_X,base+i),expected[ch][i],test,i);++audioWords;}
 }
 unsigned rawPrimitiveWords=0,highFractionContexts=0;
 for(unsigned test=0;test<65536;++test) {
  namespace fx=virion::ti2::fx_oscillator;
  const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];
  const auto rate=test%7?word():0;
  fx::Phase state{word(),word()};fx::Context shared{test%3?state.stamp:word(),word(),word()};
  fx::Vector phase{},offset{};
  put(MemArea_X,0x54146,shared.stamp54146);put(MemArea_Y,0x4a,shared.randomY4A);put(MemArea_Y,0x4b,shared.randomY4B);put(MemArea_X,0x74000,rate);
  put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x24,int(frames-1));put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x27,0);
  const auto originalState=state;
  if(!fx::phaseVector(state,rate,resource->zeroDecay,frames,shared,phase))throw std::runtime_error("raw phase rejection");
  run(memory.get(MemArea_P,0x58ef6),{unsigned(originalState.stamp)&0xffffffu,0x74000,0x72400,unsigned(originalState.phase)&0xffffffu});
  check("raw phase stamp",get(MemArea_X,0x70000),state.stamp,test,0);check("raw phase history",get(MemArea_X,0x70003),state.phase,test,0);
  check("raw sharedA",get(MemArea_Y,0x4a),shared.randomY4A,test,0);check("raw sharedB",get(MemArea_Y,0x4b),shared.randomY4B,test,0);rawPrimitiveWords+=4;
  for(unsigned i=0;i<frames;++i){check("raw phase",get(MemArea_X,0x72400+i),phase[i],test,i);++rawPrimitiveWords;}
  auto previous=test%17?word():-8388608;const auto target=word(),before=previous;const unsigned shift=test%9;
  put(MemArea_X,0x74001,target);put(MemArea_Y,0x20,int(shift));
  if(!fx::offsetVector(target,previous,phase,frames,shift,offset))throw std::runtime_error("raw offset rejection");
  run(memory.get(MemArea_P,0x59023),{0x74001,0x72400,0x72600,unsigned(before)&0xffffffu});
  check("raw offset history",get(MemArea_X,0x70003),previous,test,0);++rawPrimitiveWords;
  for(unsigned i=0;i<frames;++i){check("raw offset",get(MemArea_X,0x72600+i),offset[i],test,i);++rawPrimitiveWords;}
  run(memory.get(MemArea_P,0x591c8),{});run(memory.get(MemArea_P,0x5911b),{0x72600,0x72800});
  for(unsigned i=0;i<frames;++i){const auto value=fx::fixedWave(resource->wave,offset[i]);if(!value)throw std::runtime_error("raw wave rejection");check("raw wave",get(MemArea_X,0x72800+i),*value,test,i);++rawPrimitiveWords;}
 }
 for(unsigned axis=0;axis<3;++axis)for(unsigned rate=0;rate<2;++rate)for(int value=0x7f0001;value<=0x7fffff;++value) {
  virion::ti2_filterbank::StoredControls raw{65536,0x400000,0x400000,0x400000,0,0,0};
  const std::array<int*,3> axes{{&raw.mix,&raw.frequency,&raw.resonance}};*axes[axis]=value;
  const auto c=r::controls(*resource,raw,resource->rateWords[rate]);if(!c)throw std::runtime_error("highfraction rejection");
  put(MemArea_Y,0x43,resource->rateWords[rate]);put(MemArea_Y,0x17,resource->limit);put(MemArea_Y,0x16,1);
  put(MemArea_X,0x56699,raw.mix);put(MemArea_X,0x5669a,raw.frequency);put(MemArea_X,0x5669b,raw.resonance);
  for(const auto& n:nodes) {
   const auto d=n.descriptor;
   if(d!=0x5ba27&&d!=0x5ba0c&&d!=0x5bb62&&d!=0x5922e&&d!=0x5ba6a&&d!=0x5b988&&d!=0x5b96f)continue;
   const auto& args=n.args;run(memory.get(MemArea_P,d),args);
   if(d==0x5ba27){check("high mix shape",get(MemArea_X,args[2]),c->mixShape,unsigned(value),axis);++controlWords;}
   if(d==0x5ba0c){check("high mix gain",get(MemArea_X,args[3]),c->mixGain,unsigned(value),axis);++controlWords;}
   if(d==0x5bb62){check("high dry",get(MemArea_X,args[2]),c->dry,unsigned(value),axis);check("high wet",get(MemArea_X,args[3]),c->wet,unsigned(value),axis);controlWords+=2;}
   if(d==0x5922e){check("high rate",get(MemArea_X,args[1]),c->rateFactor,unsigned(value),axis);++controlWords;}
   if(d==0x5ba6a){check("high frequency",get(MemArea_X,args[2]),c->frequency,unsigned(value),axis);++controlWords;}
   if(d==0x5b988){check("high phase rate",get(MemArea_X,args[2]),c->phaseRate,unsigned(value),axis);++controlWords;}
   if(d==0x5b96f){check("high offset",get(MemArea_X,args[2]),c->phaseOffset,unsigned(value),axis);++controlWords;}
  }
  ++highFractionContexts;
 }
 std::cout<<"PASS constructors="<<constructorWords<<" visits=32768 control_words="<<controlWords<<" phase_words="<<phaseWords<<" audio_words="<<audioWords<<" state_words="<<stateWords<<" raw_primitive_words="<<rawPrimitiveWords<<" high_fraction_contexts="<<highFractionContexts<<" max_word_error=0 seed=580058\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

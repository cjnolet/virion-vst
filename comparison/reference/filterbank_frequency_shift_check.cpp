#include "virion/ti2_filterbank_frequency_shift.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <random>
#include <vector>
#include <string>
using namespace dsp56k;
namespace r=virion::ti2_filterbank::frequency_shift;
namespace ring=virion::ti2_filterbank::ring;
struct Node {unsigned descriptor;std::vector<unsigned> args;};
int main(int argc,char**argv){try {
 if(argc!=4&&argc!=5)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 std::ifstream f(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});const auto resource=r::Resources::parse(bytes.data(),bytes.size());if(!resource)return 2;
 std::ifstream plan(argv[3]);std::vector<Node> nodes;std::string line;while(std::getline(plan,line)){std::istringstream s(line);Node n{};s>>std::hex>>n.descriptor;unsigned a;while(s>>std::hex>>a)n.args.push_back(a);nodes.push_back(n);}
 const auto put=[&](EMemArea a,unsigned at,int v){memory.set(a,at,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea a,unsigned at){return ring::wrapWord(memory.get(a,at));};
 const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};const auto reg=[&](EReg reg){TReg24 v;dsp.readReg(reg,v);return unsigned(v.var);};
 const auto run=[&](unsigned entry,const std::vector<unsigned>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x71000&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("helper timeout");};
 std::mt19937 rng(600060);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};
 struct Live{int rate;r::Context context;};std::vector<Live> live;if(argc==5){std::ifstream file(argv[4]);Live v;while(file>>v.rate>>v.context.stamp54146>>v.context.randomY4A>>v.context.randomY4B)live.push_back(v);if(!file.eof()||live.empty())return 2;}
 unsigned controlWords=0,audioWords=0,stateWords=0,phaseWords=0;
 const auto check=[&](const char*field,int actual,int expected,unsigned test,unsigned index){if(actual==expected)return;std::cerr<<"FAIL "<<field<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(field);};
 unsigned constructorWords=0;
 std::mt19937 ctorRng(600061);
 for(unsigned test=0;test<4096;++test) {
  const unsigned descriptor=std::array<unsigned,5>{{0x5951f,0x58ef6,0x59023,0x5af59,0x5afec}}[test%5];
  const unsigned count=descriptor==0x5951f||descriptor==0x58ef6?2:descriptor==0x5afec?4:3;
  const unsigned state=count+(descriptor==0x5951f||descriptor==0x58ef6?2:1);
  std::array<unsigned,4> args{};for(unsigned i=0;i<count;++i){args[i]=ctorRng()&0xffffff;put(MemArea_X,0x70100+i,int(args[i]));}
  for(unsigned i=0;i<state;++i)put(MemArea_X,0x70200+i,0x123456);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R3,0x70200);wr(Reg_R4,0x70100);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,int(memory.get(MemArea_P,descriptor+1)));dsp.setPC(0x1ef0);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
  std::array<unsigned,5> expected{};
  if(descriptor==0x58ef6)expected={0,args[0],args[1],0xa00000,0};
  else {for(unsigned i=0;i<count;++i)expected[i]=args[i];if(descriptor!=0x5951f)expected[count]=0x800000;}
  for(unsigned i=0;i<state;++i){check("constructor",get(MemArea_X,0x70200+i),ring::wrapWord(expected[i]),test,i);++constructorWords;}
  check("constructor R3",int(reg(Reg_R3)),int(0x70200+state),test,0);check("constructor R4",int(reg(Reg_R4)),int(0x70100+count),test,0);constructorWords+=2;
 }
 r::Graph graph;r::Context context{};unsigned previousMix=0,oldStamp=0,oldPhase=0xa00000;
 std::array<unsigned,3> oldOffset{{0x800000,0x800000,0x800000}};std::array<unsigned,2> dry{{0x800000,0x800000}},wet=dry;
 std::array<std::array<unsigned,2>,20> history{};
 for(unsigned test=0;test<34048;++test){
  const unsigned local=test%8192,layoutId=test/8192;const r::Layout layout{{bool(layoutId&1),bool(layoutId&2)}};
  if(!local){if(!graph.construct())throw std::runtime_error("construct");context={word(),word(),word()};previousMix=oldStamp=0;oldPhase=0xa00000;oldOffset.fill(0x800000);dry.fill(0x800000);wet=dry;history={};}
  virion::ti2_filterbank::StoredControls raw{2*65536,int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),word()};
  if(local<128){raw.mix=int(local*65536);raw.frequency=int(local*65536);raw.resonance=int((127-local)*65536);raw.shapeLeft=int(local*65536);raw.shapeRight=raw.resonance;}
  if(local<4||(local>=8&&local<12))raw.mix=0;if(local>=4&&local<8)raw.mix=0x7fffff;if(local%13==0)raw.frequency=0x400000;if(local%17==0)context.stamp54146=word();
  const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];auto rate=resource->oscillator.rateWords[(test/64)%2];
  if(!live.empty()&&test<32768&&local%257==0){const auto& seed=live[(test/257)%live.size()];context=seed.context;rate=seed.rate;}
  if(test>=32768) {
   const auto authored=test-32768;raw={2*65536,0x300000,0x600000,0x430000,0x200000,0x500000,0};
   std::array<int*,5> axis{{&raw.mix,&raw.frequency,&raw.resonance,&raw.shapeLeft,&raw.shapeRight}};
   *axis[(authored/128)%5]=int((authored%128)*65536);rate=resource->oscillator.rateWords[authored/640];
  }
  put(MemArea_Y,0x43,rate);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,resource->oscillator.limit);put(MemArea_X,0x54146,context.stamp54146);put(MemArea_Y,0x4a,context.randomY4A);put(MemArea_Y,0x4b,context.randomY4B);
  put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x24,int(frames-1));put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x27,0);put(MemArea_Y,0x20,6);
  unsigned rawIndex=0;for(auto v:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+rawIndex++,v);
  const auto controls=r::controls(*resource,raw,rate);if(!controls||!graph.begin(*resource,raw,rate,frames,6,context,layout))throw std::runtime_error("begin");
  std::array<std::array<int,128>,2> expected{};
  for(unsigned i=0;i<frames;++i){const std::array<int,2> input{{local%19?word():0,local%19?word():0}},existing{{word(),word()}};
   for(unsigned ch=0;ch<2;++ch){put(MemArea_X,(ch?0x72200:0x72000)+i,input[ch]);put(MemArea_X,(ch?0x73200:0x73000)+i,existing[ch]);}
   const auto value=graph.step(*resource,input,existing);if(!value)throw std::runtime_error("step");for(unsigned ch=0;ch<2;++ch)expected[ch][i]=(*value)[ch];}
  run(memory.get(MemArea_P,0x54e05),{0x56699,previousMix,2,0x71000});const bool skipped=reg(Reg_R3)==0x70005;check("guard",int(skipped),int(graph.skipped()),test,0);previousMix=unsigned(raw.mix);++stateWords;
  if(!skipped){unsigned offsets=0,waves=0,coefficient=0,allpasses=0,dryIndex=0,wetIndex=0;
   for(const auto& node:nodes){if(node.descriptor==0x54e05)continue;auto args=node.args;
    for(auto& a:args){if(layout.outputInPlace[0]&&a==0x73000)a=0x72000;if(layout.outputInPlace[1]&&a==0x73200)a=0x72200;}
    if(node.descriptor==0x58ef6)args={oldStamp,args[0],args[1],oldPhase};
    if(node.descriptor==0x59023)args.push_back(oldOffset[offsets]);
    if(node.descriptor==0x5951f){args.push_back(history[allpasses][0]);args.push_back(history[allpasses][1]);}
    if(node.descriptor==0x5af59)args.push_back(dry[dryIndex]);
    if(node.descriptor==0x5afec)args.push_back(wet[wetIndex]);
    run(memory.get(MemArea_P,node.descriptor),args);
    if(node.descriptor==0x5bb62){check("dry gain",get(MemArea_X,args[2]),controls->dry,test,0);check("wet gain",get(MemArea_X,args[3]),controls->wet,test,0);controlWords+=2;}
    if(node.descriptor==0x5922e){check("rate factor",get(MemArea_X,args[1]),controls->rateFactor,test,0);++controlWords;}
    if(node.descriptor==0x5ba6a){check("frequency",get(MemArea_X,args[2]),controls->frequency,test,0);++controlWords;}
    if(node.descriptor==0x5b988){check("phase rate",get(MemArea_X,args[2]),controls->phaseRate,test,0);++controlWords;}
    if(node.descriptor==0x58ef6){oldStamp=unsigned(get(MemArea_X,0x70000))&0xffffff;oldPhase=unsigned(get(MemArea_X,0x70003))&0xffffff;check("stamp",ring::wrapWord(oldStamp),graph.stamp(),test,0);check("phase",ring::wrapWord(oldPhase),graph.phase(),test,0);stateWords+=2;
     for(unsigned i=0;i<frames;++i){check("phase vector",get(MemArea_X,args[2]+i),graph.phaseWords()[0][i],test,i);++phaseWords;}}
    if(node.descriptor==0x59023){oldOffset[offsets]=unsigned(get(MemArea_X,0x70003))&0xffffff;check("offset",ring::wrapWord(oldOffset[offsets]),graph.offsets()[offsets],test,offsets);++stateWords;
     for(unsigned i=0;i<frames;++i){check("offset vector",get(MemArea_X,args[2]+i),graph.phaseWords()[offsets+1][i],test,i);++phaseWords;}++offsets;}
    if(node.descriptor==0x5911b)++waves;
    if(node.descriptor==0x594a2){const auto& c=controls->allpass[coefficient++];check("b0",get(MemArea_Y,0x38),c.b0,test,coefficient);check("b1",get(MemArea_Y,0x39),c.b1,test,coefficient);check("feedback",get(MemArea_Y,0x3a),c.feedback,test,coefficient);controlWords+=3;}
    if(node.descriptor==0x5951f){const auto& h=graph.history()[allpasses/10][allpasses%2][(allpasses%10)/2];history[allpasses][0]=unsigned(get(MemArea_X,0x70002))&0xffffff;history[allpasses][1]=unsigned(get(MemArea_X,0x70003))&0xffffff;check("input history",ring::wrapWord(history[allpasses][0]),h.previousInput,test,allpasses);check("output history",ring::wrapWord(history[allpasses][1]),h.previousOutput,test,allpasses);stateWords+=2;++allpasses;}
    if(node.descriptor==0x5af59){dry[dryIndex]=unsigned(get(MemArea_X,0x70003))&0xffffff;check("dry history",ring::wrapWord(dry[dryIndex]),graph.dryHistory()[dryIndex].previousTarget,test,dryIndex);++dryIndex;++stateWords;}
    if(node.descriptor==0x5afec){wet[wetIndex]=unsigned(get(MemArea_X,0x70004))&0xffffff;check("wet history",ring::wrapWord(wet[wetIndex]),graph.wetHistory()[wetIndex].previousTarget,test,wetIndex);++wetIndex;++stateWords;}
   }
   if(offsets!=3||waves!=4||coefficient!=10||allpasses!=20||dryIndex!=2||wetIndex!=2)throw std::runtime_error("node topology");
  }
  check("sharedA",get(MemArea_Y,0x4a),context.randomY4A,test,0);check("sharedB",get(MemArea_Y,0x4b),context.randomY4B,test,0);stateWords+=2;
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){const auto base=layout.outputInPlace[ch]?(ch?0x72200u:0x72000u):(ch?0x73200u:0x73000u);check("audio",get(MemArea_X,base+i),expected[ch][i],test,ch*128+i);++audioWords;}
 }
 unsigned fractionalWords=0;
 const auto findNode=[&](unsigned descriptor,unsigned ordinal=0)->const Node&{for(const auto& n:nodes)if(n.descriptor==descriptor){if(!ordinal--)return n;}throw std::runtime_error("missing node");};
 for(unsigned rateIndex=0;rateIndex<2;++rateIndex) {
  const auto rate=resource->oscillator.rateWords[rateIndex];put(MemArea_Y,0x43,rate);put(MemArea_Y,0x17,resource->oscillator.limit);
  const auto& factor=findNode(0x5922e);run(memory.get(MemArea_P,factor.descriptor),factor.args);
  for(unsigned axis=0;axis<5;++axis)for(unsigned fraction=0;fraction<65663;++fraction) {
   virion::ti2_filterbank::StoredControls raw{2*65536,0x300000,0x600000,0x430000,0x200000,0x500000,0};
   std::array<int*,5> target{{&raw.mix,&raw.frequency,&raw.resonance,&raw.shapeLeft,&raw.shapeRight}};*target[axis]=fraction<128?int(fraction*65536):int(0x7f0001+fraction-128);
   unsigned i=0;for(auto value:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+i++,value);
   const auto c=r::controls(*resource,raw,rate);if(!c)throw std::runtime_error("highfraction controls");
   if(axis==0){const auto& n=findNode(0x5bb62);run(memory.get(MemArea_P,n.descriptor),n.args);check("highfraction dry",get(MemArea_X,n.args[2]),c->dry,fraction,rateIndex);check("highfraction wet",get(MemArea_X,n.args[3]),c->wet,fraction,rateIndex);fractionalWords+=2;}
   else if(axis==1){const auto& n=findNode(0x5ba6a);run(memory.get(MemArea_P,n.descriptor),n.args);check("highfraction frequency",get(MemArea_X,n.args[2]),c->frequency,fraction,rateIndex);const auto& m=findNode(0x5b988);run(memory.get(MemArea_P,m.descriptor),m.args);check("highfraction rate",get(MemArea_X,m.args[2]),c->phaseRate,fraction,rateIndex);fractionalWords+=2;}
   else {const auto& n=findNode(0x5b96f,axis-2);run(memory.get(MemArea_P,n.descriptor),n.args);const auto expected=axis==2?c->stereoOffset:axis==3?c->leftOffset:c->rightOffset;check("highfraction offset",get(MemArea_X,n.args[2]),expected,fraction,axis);++fractionalWords;}
  }
 }
 std::cout<<"PASS constructors=4096 visits=34048 authored_full_vectors=1280 highfraction_contexts=655350 authored_prefix_contexts=1280 controls="<<controlWords<<" audio="<<audioWords<<" states="<<stateWords<<" phase="<<phaseWords<<" constructor_words="<<constructorWords<<" prefix_words="<<fractionalWords<<" total="<<controlWords+audioWords+stateWords+phaseWords+constructorWords+fractionalWords<<" max_word_error=0 seed=600060\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

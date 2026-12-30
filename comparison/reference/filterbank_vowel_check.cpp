#include "virion/ti2_filterbank_vowel.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>
#include <string>
using namespace dsp56k;
namespace v=virion::ti2_filterbank::vowel;
struct Node {unsigned descriptor;std::vector<unsigned> args;};
int main(int argc,char** argv) {
 try {
  if(argc!=4)return 2;
  DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
  Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
  std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);
  if(!f.eof())return 2;
  const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffff);};
  const auto get=[&](EMemArea a,unsigned p){const auto x=memory.get(a,p);return x&0x800000?int(x)-0x1000000:int(x);};
  const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x));};
  const auto run=[&](unsigned entry,const std::vector<unsigned>& args){
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));
   put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;
   while(unsigned(dsp.getPC().var)!=0x71000&&steps++<100000)dsp.execInterpreter();
   if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("helper timeout");
  };
  std::ifstream r(argv[2],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(r)),{});
  const auto resources=v::Resources::parse(bytes.data(),bytes.size());if(!resources)throw std::runtime_error("resource parse");
  std::ifstream p(argv[3]);std::vector<Node> nodes;std::string line;
  while(std::getline(p,line)){std::istringstream row(line);Node n{};row>>std::hex>>n.descriptor;while(row>>std::hex>>w)n.args.push_back(w);nodes.push_back(n);}
  if(nodes.size()!=22)throw std::runtime_error("unexpected original graph size");
  std::mt19937 rng(550055);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
  v::Graph graph;if(!graph.construct())return 2;
  std::vector<std::vector<unsigned>> histories(nodes.size());
  for(unsigned i=0;i<nodes.size();++i){auto d=nodes[i].descriptor;if(d==0x5969b)histories[i].resize(4);if(d==0x59769)histories[i].resize(6);if(d==0x5af59||d==0x5afec)histories[i]={0x800000};}
  unsigned constructorWords=0;
  for(unsigned test=0;test<4096;++test) {
   const unsigned descriptor=std::array<unsigned,4>{{0x5969b,0x59769,0x5af59,0x5afec}}[test%4];
   const unsigned count=descriptor==0x5af59?3:descriptor==0x5afec?4:2;
   const unsigned extra=descriptor==0x5969b?4:descriptor==0x59769?6:1;
   std::array<unsigned,4> arguments{};for(unsigned i=0;i<count;++i){arguments[i]=rng()&0xffffff;put(MemArea_X,0x70100+i,int(arguments[i]));}
   for(unsigned i=0;i<count+extra;++i)put(MemArea_X,0x70200+i,0x123456);
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_R3,0x70200);wr(Reg_R4,0x70100);
   memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,memory.get(MemArea_P,descriptor+1));dsp.setPC(0x1ef0);
   unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();
   if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
   for(unsigned i=0;i<count+extra;++i) {
    const auto expected=i<count?arguments[i]:(descriptor==0x5af59||descriptor==0x5afec?0x800000u:0u);
    if(memory.get(MemArea_X,0x70200+i)!=expected)throw std::runtime_error("constructor words");++constructorWords;
   }
   TReg24 r3,r4;dsp.readReg(Reg_R3,r3);dsp.readReg(Reg_R4,r4);
   if(unsigned(r3.var)!=0x70200+count+extra||unsigned(r4.var)!=0x70100+count)throw std::runtime_error("constructor arity");
  }
  unsigned contexts=0,coefficientWords=0,audioWords=0,stateWords=0,controlWords=0,highFractionContexts=0;
  const auto check=[&](const char* name,int actual,int expected,unsigned test,unsigned index){
   if(actual==expected)return;std::cerr<<"FAIL "<<name<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(name);
  };
  for(unsigned test=0;test<32768;++test) {
   const auto local=test%8192,layoutIndex=test/8192;
   const v::Layout layout{{bool(layoutIndex&1),bool(layoutIndex&2)}};
   if(local==0) {
    if(!graph.construct())throw std::runtime_error("reconstruct failed");
    for(unsigned j=0;j<nodes.size();++j)for(auto& h:histories[j])h=nodes[j].descriptor==0x5af59||nodes[j].descriptor==0x5afec?0x800000:0;
   }
   virion::ti2_filterbank::StoredControls raw{3*65536,int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),word(),word(),int(rng()&0x7fffff)};
   if(local<128){raw.mix=int(local*65536);if(local==127)raw.mix=0x7fffff;raw.frequency=int(local*65536);raw.resonance=int((127-local)*65536);raw.slope=int((local*17%128)*65536);}
   if(local<4||(local>=8&&local<12))raw.mix=0;
   if(local>=4&&local<8)raw.mix=0x7fffff;
   if(local==128)raw.frequency=0x7fffff;if(local==129)raw.resonance=0x7fffff;if(local==130)raw.slope=0x7fffff;
   const auto rate=resources->denominator.rateWords[(test/64)%2];put(MemArea_Y,0x43,rate);put(MemArea_Y,0x16,1);
   const auto c=v::controls(*resources,raw,rate);if(!c)throw std::runtime_error("controls rejected");
   unsigned rawIndex=0;for(auto value:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+rawIndex++,value);
   const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];
   put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x27,0);put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x24,int(frames-1));put(MemArea_Y,0x20,6);
   // Explicit out-of-place dry join; retained original alias cases are separate.
   if(!graph.begin(*c,frames,6,layout))throw std::runtime_error("begin rejected");
   std::array<std::array<int,128>,2> expected{};
   for(unsigned i=0;i<frames;++i) {
    const auto left=test%19?word():0,right=test%19?word():0;
    put(MemArea_X,0x72000+i,left);put(MemArea_X,0x72200+i,right);
    const auto output=graph.step({left,right});if(!output)throw std::runtime_error("step rejected");
    expected[0][i]=(*output)[0];expected[1][i]=(*output)[1];
   }
   unsigned coefficientRow=0,first=0,second=0,dry=0,wet=0;
   for(unsigned j=0;j<nodes.size();++j) {
    const auto& n=nodes[j];auto args=n.args;
    for(auto& arg:args) {
     if(layout.dryInPlace[0]&&arg==0x72600)arg=0x72000;
     if(layout.dryInPlace[1]&&arg==0x72800)arg=0x72200;
    }
    for(auto h:histories[j])args.push_back(h);
    if(n.descriptor==0x595b7) {
     const std::array<int,3> expected{{c->frequency[coefficientRow],c->resonance,c->shape}};
     for(unsigned k=0;k<3;++k){check("upstream",get(MemArea_X,args[k]),expected[k],test,k);++controlWords;}
    }
    run(memory.get(MemArea_P,n.descriptor),args);
    if(n.descriptor==0x5bb62) {
     check("dry control",get(MemArea_X,args[2]),c->dry,test,0);check("wet control",get(MemArea_X,args[3]),c->wet,test,0);controlWords+=2;
    }
    if(n.descriptor==0x595b7) {
     const auto& row=c->coefficients[coefficientRow++];unsigned k=0;
     for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("coefficient",get(MemArea_Y,0x38+k),x,test,k);++k;++coefficientWords;}
    }
    if(n.descriptor==0x5969b||n.descriptor==0x59769||n.descriptor==0x5af59||n.descriptor==0x5afec) {
     for(unsigned k=0;k<histories[j].size();++k)histories[j][k]=unsigned(get(MemArea_X,0x70000+unsigned(n.args.size())+k))&0xffffff;
     const auto equal=[&](int actual,int wanted){check("state",actual,wanted,test,j);++stateWords;};
     const auto signedWord=[](unsigned x){return x&0x800000?int(x)-0x1000000:int(x);};
     const auto h=histories[j];
     if(n.descriptor==0x5969b){const auto& s=graph.firstHistory()[first++];unsigned k=0;for(auto x:{s.input2,s.input1,s.output2,s.output1})equal(signedWord(h[k++]),x);}
     if(n.descriptor==0x59769){const auto& s=graph.secondHistory()[second++];unsigned k=0;for(auto x:{s.history.input2,s.b2,s.history.input1,s.b1,s.history.output2,s.history.output1})equal(signedWord(h[k++]),x);}
     if(n.descriptor==0x5af59)equal(signedWord(h[0]),graph.dryHistory()[dry++].previousTarget);
     if(n.descriptor==0x5afec)equal(signedWord(h[0]),graph.wetHistory()[wet++].previousTarget);
    }
   }
   for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){check("audio",get(MemArea_X,(ch?(layout.dryInPlace[1]?0x72200:0x72800):(layout.dryInPlace[0]?0x72000:0x72600))+i),expected[ch][i],test,i);++audioWords;}
   ++contexts;
  }
  // Every high fractional coordinate independently on each consumed axis,
  // under both original rate contexts. Audio/history tests above remain unfitted.
  for(unsigned axis=0;axis<4;++axis)for(unsigned rate=0;rate<2;++rate)for(int value=0x7f0001;value<=0x7fffff;++value) {
   virion::ti2_filterbank::StoredControls raw{3*65536,0x400000,0x400000,0x400000,0,0,0x400000};
   const std::array<int*,4> axes{{&raw.mix,&raw.frequency,&raw.resonance,&raw.slope}};*axes[axis]=value;
   const auto rateWord=resources->denominator.rateWords[rate];const auto c=v::controls(*resources,raw,rateWord);if(!c)throw std::runtime_error("high fractional control rejected");
   put(MemArea_Y,0x43,rateWord);put(MemArea_Y,0x16,1);unsigned ri=0;
   for(auto x:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+ri++,x);
   unsigned rowIndex=0;
   for(const auto& n:nodes) {
    if(n.descriptor==0x5969b||n.descriptor==0x59769||n.descriptor==0x5af59||n.descriptor==0x5afec)continue;
    if(n.descriptor==0x595b7) {
     const std::array<int,3> expected{{c->frequency[rowIndex],c->resonance,c->shape}};
     for(unsigned k=0;k<3;++k){check("high upstream",get(MemArea_X,n.args[k]),expected[k],unsigned(value),axis);++controlWords;}
    }
    run(memory.get(MemArea_P,n.descriptor),n.args);
    if(n.descriptor==0x595b7){const auto& row=c->coefficients[rowIndex++];unsigned k=0;for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("high coefficient",get(MemArea_Y,0x38+k++),x,unsigned(value),axis);++coefficientWords;}}
    if(n.descriptor==0x5bb62){check("high dry",get(MemArea_X,n.args[2]),c->dry,unsigned(value),axis);check("high wet",get(MemArea_X,n.args[3]),c->wet,unsigned(value),axis);controlWords+=2;}
   }
   ++highFractionContexts;
  }
  std::cout<<"PASS constructor_words="<<constructorWords<<" contexts="<<contexts<<" high_fraction_contexts="<<highFractionContexts<<" control_words="<<controlWords<<" coefficient_words="<<coefficientWords<<" audio_words="<<audioWords<<" state_words="<<stateWords<<" max_word_error=0 seed=550055\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

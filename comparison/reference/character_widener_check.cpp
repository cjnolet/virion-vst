#include "virion/ti2_character_widener.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>
#include <string>
using namespace dsp56k;
namespace v=virion::ti2::character_widener;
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
  if(nodes.size()!=16)throw std::runtime_error("unexpected original graph size");
  std::mt19937 rng(640064);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
  const auto check=[&](const char* name,int actual,int expected,unsigned test,unsigned index){if(actual==expected)return;std::cerr<<"FAIL "<<name<<" test="<<test<<" index="<<index<<" original="<<actual<<" native="<<expected<<'\n';throw std::runtime_error(name);};
  unsigned constructors=0,coefficientWords=0,controlWords=0,audioWords=0,stateWords=0,contexts=0,highFraction=0;
  for(unsigned test=0;test<4096;++test) {
   const unsigned descriptor=std::array<unsigned,3>{{0x5969b,0x59769,0x5afec}}[test%3];
   const unsigned count=descriptor==0x5afec?4:2,extra=descriptor==0x5969b?4:descriptor==0x59769?6:1;
   std::array<unsigned,4> arguments{};for(unsigned i=0;i<count;++i){arguments[i]=rng()&0xffffff;put(MemArea_X,0x70100+i,int(arguments[i]));}
   for(unsigned i=0;i<count+extra;++i)put(MemArea_X,0x70200+i,0x123456);
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_R3,0x70200);wr(Reg_R4,0x70100);memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,memory.get(MemArea_P,descriptor+1));dsp.setPC(0x1ef0);
   unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
   for(unsigned i=0;i<count+extra;++i){check("constructor",int(memory.get(MemArea_X,0x70200+i)),int(i<count?arguments[i]:descriptor==0x5afec?0x800000:0),test,i);++constructors;}
   TReg24 r3,r4;dsp.readReg(Reg_R3,r3);dsp.readReg(Reg_R4,r4);if(unsigned(r3.var)!=0x70200+count+extra||unsigned(r4.var)!=0x70100+count)throw std::runtime_error("constructor arity");
  }
  v::Graph graph;std::vector<std::vector<unsigned>> histories(nodes.size());
  for(unsigned i=0;i<nodes.size();++i){auto d=nodes[i].descriptor;if(d==0x5969b)histories[i].resize(4);if(d==0x59769)histories[i].resize(6);if(d==0x5afec)histories[i]={0x800000};}
  for(unsigned test=0;test<32768;++test) {
   const unsigned local=test%8192,layout=test/8192;
   if(local==0){if(!graph.construct())throw std::runtime_error("construct");for(unsigned i=0;i<nodes.size();++i)for(auto& h:histories[i])h=nodes[i].descriptor==0x5afec?0x800000:0;}
   v::RawControls raw{int(rng()&0x7fffff),int(rng()&0x7fffff)};
   if(local<128){raw.amount=int(local*65536);raw.tune=int((127-local)*65536);}
   if(local<4||(local>=8&&local<12))raw.amount=0;if(local>=4&&local<8)raw.amount=0x7fffff;
   if(local%127==0)raw.tune=0x7fffff;
   const auto rate=resources->denominator.rateWords[(test/64)%2];put(MemArea_Y,0x43,rate);put(MemArea_Y,0x16,1);put(MemArea_X,0x566a7,raw.amount);put(MemArea_X,0x566a8,raw.tune);
   const auto c=v::controls(*resources,raw,rate);if(!c)throw std::runtime_error("controls");
   const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];
   for(auto item:std::array<std::pair<unsigned,int>,6>{{{0x26,int(frames/2-1)},{0x27,0},{0x22,int(frames)},{0x24,int(frames-1)},{0x20,6},{0x16,1}}})put(MemArea_Y,item.first,item.second);
   if(!graph.begin(*c,frames,6))throw std::runtime_error("begin");
   std::array<std::array<int,128>,2> expected{};
   for(unsigned i=0;i<frames;++i){auto left=test%19?word():0;auto right=test%19?word():0;if(test%23==0)right=left;if(test%29==0)right=left==-8388608?8388607:-left;
    put(MemArea_X,0x72000+i,left);put(MemArea_X,0x72200+i,right);auto out=graph.step({left,right});if(!out)throw std::runtime_error("step");expected[0][i]=(*out)[0];expected[1][i]=(*out)[1];}
   unsigned rowIndex=0,secondIndex=0,gainIndex=0;
   for(unsigned j=0;j<nodes.size();++j){const auto& n=nodes[j];auto args=n.args;
    for(auto& arg:args){if((layout&1)&&arg==0x72600)arg=0x72000;if((layout&2)&&arg==0x72800)arg=0x72200;}
    for(auto h:histories[j])args.push_back(h);
    if(n.descriptor==0x595b7){for(unsigned k=0;k<3;++k){const std::array<int,3> upstream{{c->frequency[rowIndex],resources->resonance,rowIndex%2?c->negativeAmount:raw.amount}};check("upstream",get(MemArea_X,args[k]),upstream[k],test,rowIndex*3+k);++controlWords;}}
    run(memory.get(MemArea_P,n.descriptor),args);
    if(n.descriptor==0x595b7){const auto& row=c->coefficients[rowIndex++];unsigned k=0;for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("coefficients",get(MemArea_Y,0x38+k),x,test,k);++k;++coefficientWords;}}
    if(histories[j].empty())continue;
    for(unsigned k=0;k<histories[j].size();++k)histories[j][k]=unsigned(get(MemArea_X,0x70000+unsigned(n.args.size())+k))&0xffffff;
    const auto equal=[&](int actual,int expected){check("state",actual,expected,test,j);++stateWords;};const auto sw=[](unsigned x){return x&0x800000?int(x)-0x1000000:int(x);};const auto& h=histories[j];
    if(n.descriptor==0x5969b){const auto& s=graph.firstHistory();unsigned k=0;for(auto x:{s.input2,s.input1,s.output2,s.output1})equal(sw(h[k++]),x);}
    if(n.descriptor==0x59769){const auto& s=graph.secondHistory()[secondIndex++];unsigned k=0;for(auto x:{s.history.input2,s.b2,s.history.input1,s.b1,s.history.output2,s.history.output1})equal(sw(h[k++]),x);}
    if(n.descriptor==0x5afec)equal(sw(h[0]),graph.gainHistory()[gainIndex++].previousTarget);
   }
   for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){const unsigned at=ch?((layout&2)?0x72200:0x72800):((layout&1)?0x72000:0x72600);check("audio",get(MemArea_X,at+i),expected[ch][i],test,i);++audioWords;}
   ++contexts;
  }
  for(unsigned axis=0;axis<2;++axis)for(unsigned rateIndex=0;rateIndex<2;++rateIndex)for(int value=0x7f0001;value<=0x7fffff;++value){
   v::RawControls raw{0x400000,0x400000};(axis?raw.tune:raw.amount)=value;const auto rate=resources->denominator.rateWords[rateIndex];put(MemArea_Y,0x43,rate);put(MemArea_X,0x566a7,raw.amount);put(MemArea_X,0x566a8,raw.tune);
   const auto c=v::controls(*resources,raw,rate);if(!c)throw std::runtime_error("high controls");unsigned rowIndex=0;
   for(const auto& n:nodes){if(n.descriptor==0x5969b||n.descriptor==0x59769||n.descriptor==0x5afec||n.descriptor==0x5af35)continue;
    run(memory.get(MemArea_P,n.descriptor),n.args);
    if(n.descriptor==0x595b7){const auto& row=c->coefficients[rowIndex++];unsigned k=0;for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("high coefficients",get(MemArea_Y,0x38+k),x,unsigned(value),axis);++k;++coefficientWords;}}
   }++highFraction;
  }
  unsigned integerContexts=0;
  for(unsigned rateIndex=0;rateIndex<2;++rateIndex)for(int amount=0;amount<128;++amount)for(int tune=0;tune<128;++tune){
   const v::RawControls raw{amount*65536,tune*65536};const auto rate=resources->denominator.rateWords[rateIndex];put(MemArea_Y,0x43,rate);put(MemArea_X,0x566a7,raw.amount);put(MemArea_X,0x566a8,raw.tune);
   const auto c=v::controls(*resources,raw,rate);if(!c)throw std::runtime_error("integer controls");unsigned rowIndex=0;
   for(const auto& n:nodes){if(n.descriptor==0x5969b||n.descriptor==0x59769||n.descriptor==0x5afec||n.descriptor==0x5af35)continue;run(memory.get(MemArea_P,n.descriptor),n.args);
    if(n.descriptor==0x595b7){const auto& row=c->coefficients[rowIndex++];unsigned k=0;for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("integer coefficients",get(MemArea_Y,0x38+k),x,unsigned(amount),unsigned(tune));++k;++coefficientWords;}}
   }++integerContexts;
  }
  std::cout<<"PASS constructor_words="<<constructors<<" contexts="<<contexts<<" integer_contexts="<<integerContexts<<" high_fraction_contexts="<<highFraction<<" control_words="<<controlWords<<" coefficient_words="<<coefficientWords<<" audio_words="<<audioWords<<" state_words="<<stateWords<<" max_word_error=0 seed=640064\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

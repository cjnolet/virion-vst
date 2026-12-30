#include "virion/ti2_character_cabinet.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::character::cabinet;
struct Node {unsigned descriptor;std::vector<unsigned> args;};
int main(int argc,char** argv) {
 try {
  if(argc!=4)return 2;
  DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
  std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;
  const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffff);};
  const auto get=[&](EMemArea a,unsigned p){const auto x=memory.get(a,p);return x&0x800000?int(x)-0x1000000:int(x);};
  const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x));};
  const auto run=[&](unsigned entry,const std::vector<unsigned>& args){
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;
   while(unsigned(dsp.getPC().var)!=0x71000&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("timeout");
  };
  std::ifstream r(argv[2],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(r)),{});const auto resources=c::Resources::parse(bytes.data(),bytes.size());if(!resources)throw std::runtime_error("resource parse");
  std::ifstream p(argv[3]);std::vector<Node> nodes;std::string line;while(std::getline(p,line)){std::istringstream row(line);Node n{};row>>std::hex>>n.descriptor;while(row>>std::hex>>w)n.args.push_back(w);nodes.push_back(n);}if(nodes.size()!=11)return 2;
  std::mt19937 rng(650065);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
  const auto check=[&](const char* name,int actual,int expected,unsigned test,unsigned i){if(actual==expected)return;std::cerr<<"FAIL "<<name<<" test="<<test<<" i="<<i<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(name);};
  c::Graph graph;if(!graph.construct())return 2;
  std::vector<std::vector<unsigned>> histories(nodes.size());for(unsigned i=0;i<nodes.size();++i){auto d=nodes[i].descriptor;if(d==0x5969b)histories[i].resize(4);if(d==0x59769)histories[i].resize(6);if(d==0x5af90)histories[i]={0x800000};}
  unsigned constructorWords=0;
  for(unsigned test=0;test<3072;++test) {
   const unsigned descriptor=std::array<unsigned,3>{{0x5969b,0x59769,0x5af90}}[test%3];const unsigned count=descriptor==0x5af90?4:2,extra=descriptor==0x5969b?4:descriptor==0x59769?6:1;
   std::array<unsigned,4> arguments{};for(unsigned i=0;i<count;++i){arguments[i]=rng()&0xffffff;put(MemArea_X,0x70100+i,int(arguments[i]));}for(unsigned i=0;i<count+extra;++i)put(MemArea_X,0x70200+i,0x123456);
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R3,0x70200);wr(Reg_R4,0x70100);
   memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,memory.get(MemArea_P,descriptor+1));dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
   for(unsigned i=0;i<count+extra;++i){const auto expected=descriptor==0x5af90?(i<3?arguments[i]:i==3?0x800000u:arguments[3]):i<count?arguments[i]:0u;if(memory.get(MemArea_X,0x70200+i)!=expected)throw std::runtime_error("constructor words");++constructorWords;}
   TReg24 r3,r4;dsp.readReg(Reg_R3,r3);dsp.readReg(Reg_R4,r4);if(unsigned(r3.var)!=0x70200+count+extra||unsigned(r4.var)!=0x70100+count)throw std::runtime_error("constructor arity");
  }
  unsigned contexts=0,controlWords=0,coefficientWords=0,audioWords=0,stateWords=0;
  for(unsigned test=0;test<32768;++test) {
   const unsigned layout=test/8192;const auto local=test%8192;
   if(!local){if(!graph.construct())return 2;for(unsigned j=0;j<nodes.size();++j)for(auto& h:histories[j])h=nodes[j].descriptor==0x5af90?0x800000:0;}
   int amount=int(rng()&0x7fffff),tune=int(rng()&0x7fffff);if(local<128){amount=int(local*65536);tune=int((127-local)*65536);}if(local%19==0)amount=0;if(local%23==0)amount=0x7fffff;if(local==128)tune=0x7fffff;
   const auto rate=resources->denominator.rateWords[(test/64)%2];put(MemArea_Y,0x43,rate);put(MemArea_Y,0x16,1);put(MemArea_X,0x566a7,amount);put(MemArea_X,0x566a8,tune);
   const auto controls=c::controls(*resources,amount,tune,rate);if(!controls)throw std::runtime_error("controls");
   const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x27,int(test%7));put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x24,int(frames-1));put(MemArea_Y,0x20,6);
   if(!graph.begin(*controls,frames,6))throw std::runtime_error("begin");
   std::array<std::array<int,128>,2> expected{};for(unsigned i=0;i<frames;++i){const auto left=test%19?word():0,right=test%19?word():0;put(MemArea_X,0x72000+test%7+i,left);put(MemArea_X,0x72200+test%7+i,right);const auto out=graph.step({left,right});if(!out)return 1;expected[0][i]=(*out)[0];expected[1][i]=(*out)[1];}
   unsigned coefficients=0,first=0,second=0,gain=0,interpolation=0;
   for(unsigned j=0;j<nodes.size();++j){const auto& n=nodes[j];auto args=n.args;
    for(auto& a:args){if((layout&1)&&a==0x73000)a=0x72000;if((layout&2)&&a==0x73200)a=0x72200;}
    if(n.descriptor==0x5af90)args.insert(args.begin()+3,histories[j][0]);else for(auto h:histories[j])args.push_back(h);run(memory.get(MemArea_P,n.descriptor),args);
    if(n.descriptor==0x5ba0c){check("interpolation",get(MemArea_X,args[3]),interpolation++?controls->tune:controls->amount,test,j);++controlWords;}
    if(n.descriptor==0x5bbc6){for(unsigned k=0;k<2;++k){check("split",get(MemArea_X,args[k+2]),controls->shape[k],test,k);++controlWords;}}
    if(n.descriptor==0x595b7){const auto& row=controls->coefficients[coefficients++];unsigned k=0;for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("coefficient",get(MemArea_Y,0x38+k),x,test,k);++k;++coefficientWords;}}
    if(!histories[j].empty()){
     const auto equal=[&](int want,unsigned k){check("state",get(MemArea_X,0x70000+(n.descriptor==0x5af90?3:unsigned(n.args.size()))+k),want,test,j);++stateWords;};
     if(n.descriptor==0x5969b){const auto& s=graph.firstHistory()[first++];unsigned k=0;for(auto x:{s.input2,s.input1,s.output2,s.output1})equal(x,k++);}
     if(n.descriptor==0x59769){const auto& s=graph.secondHistory()[second++];unsigned k=0;for(auto x:{s.history.input2,s.b2,s.history.input1,s.b1,s.history.output2,s.history.output1})equal(x,k++);}
     if(n.descriptor==0x5af90)equal(graph.gainHistory()[gain++].previousTarget,0);
     for(unsigned k=0;k<histories[j].size();++k)histories[j][k]=memory.get(MemArea_X,0x70000+(n.descriptor==0x5af90?3:unsigned(n.args.size()))+k);
    }
   }
   for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){const auto destination=(layout&(1u<<ch))?0x72000+ch*512:0x73000+ch*512;check("audio",get(MemArea_X,destination+test%7+i),expected[ch][i],test,i);++audioWords;}++contexts;
  }
  unsigned fractional=0;
  for(unsigned axis=0;axis<2;++axis)for(unsigned rateIndex=0;rateIndex<2;++rateIndex)for(unsigned value=0x7f0001;value<=0x7fffff;++value){
   const int amount=axis?0x3a4381:int(value),tune=axis?int(value):0x5b87d2;const auto controls=c::controls(*resources,amount,tune,resources->denominator.rateWords[rateIndex]);if(!controls)return 1;put(MemArea_X,0x566a7,amount);put(MemArea_X,0x566a8,tune);put(MemArea_Y,0x43,resources->denominator.rateWords[rateIndex]);unsigned interpolation=0,coefficient=0;
   for(auto& n:nodes){if(n.descriptor==0x5969b||n.descriptor==0x59769||n.descriptor==0x5af90)continue;run(memory.get(MemArea_P,n.descriptor),n.args);
    if(n.descriptor==0x5ba0c){check("fraction interpolation",get(MemArea_X,n.args[3]),interpolation++?controls->tune:controls->amount,value,axis);++controlWords;}
    if(n.descriptor==0x5bbc6)for(unsigned k=0;k<2;++k){check("fraction split",get(MemArea_X,n.args[k+2]),controls->shape[k],value,k);++controlWords;}
    if(n.descriptor==0x595b7){const auto& row=controls->coefficients[coefficient++];unsigned k=0;for(auto x:{row.b0,row.b1,row.b2,row.f1,row.f2}){check("fraction coefficients",get(MemArea_Y,0x38+k),x,value,k);++k;++coefficientWords;}}
   }++fractional;
  }
  std::cout<<"PASS contexts="<<contexts<<" highFractionContexts="<<fractional<<" controlWords="<<controlWords<<" coefficientWords="<<coefficientWords<<" audioWords="<<audioWords<<" stateWords="<<stateWords<<" constructorWords="<<constructorWords<<" maxError=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}

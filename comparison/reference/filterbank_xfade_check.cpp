// Private original-word coefficient graph + audio checker; no firmware included.
#include "virion/ti2_filterbank_xfade_resources.hpp"
#include "virion/ti2_biquad_denominator_resources.hpp"
#include "virion/ti2_filterbank_xfade_processor.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace dsp56k;
namespace native=virion::ti2_filterbank;
int main(int argc,char** argv) {
 try {
  if(argc!=7)throw std::runtime_error("usage: filterbank-xfade-check memory.words nodes.plan selector contexts control-tables.bin denominator-tables.bin");
  const unsigned selector=unsigned(std::stoul(argv[3]));
  if(!native::xfadeSections(selector))throw std::runtime_error("invalid selector");
  DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
  Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
  std::ifstream seeds(argv[1]);unsigned area=0,address=0,value=0;
  while(seeds>>std::hex>>area>>address>>value) {
   if(area>2||address>=0x100000||value>0xffffff)throw std::runtime_error("bad seed");
   memory.set(EMemArea(area),address,value);
  }
  if(!seeds.eof())throw std::runtime_error("invalid seed");
  if(memory.get(MemArea_P,0x59674)!=0x60db00||memory.get(MemArea_P,0x596a1)!=0x61db00)
   throw std::runtime_error("original processor anchors differ");
  const auto put=[&](EMemArea a,unsigned p,int32_t w){memory.set(a,p,unsigned(w)&0xffffff);};
  const auto get=[&](EMemArea a,unsigned p){const auto w=memory.get(a,p);return w&0x800000?int32_t(w)-0x1000000:int32_t(w);};
  const auto wr=[&](EReg r,unsigned w){dsp.writeReg(r,TReg24(w));};
  const auto run=[&](unsigned entry,const std::vector<unsigned>& args) {
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
   for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);
   for(unsigned j=0;j<args.size();++j)put(MemArea_X,0x70000+j,int32_t(args[j]));
   put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);
   dsp.setPC(entry);unsigned steps=0;
   while(unsigned(dsp.getPC().var)!=0x71000 && steps++<100000)dsp.execInterpreter();
   if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("original helper did not terminate");
  };
  struct Node {unsigned descriptor;std::vector<unsigned> args;};
  std::vector<Node> nodes;std::ifstream plan(argv[2]);std::string line;
  while(std::getline(plan,line)) {
   std::istringstream fields(line);Node node{};
   if(!(fields>>std::hex>>node.descriptor))throw std::runtime_error("bad plan");
   while(fields>>std::hex>>value)node.args.push_back(value);
   unsigned count=0;
   switch(node.descriptor) {
    case 0x5b8a5:count=2;break;
    case 0x5b93e:case 0x5b96f:case 0x5ba46:case 0x5966e:count=3;break;
    case 0x5b812:case 0x5ab49:case 0x5aba4:case 0x5abd4:case 0x595b7:count=4;break;
    case 0x5bb8f:count=5;break;
    default:throw std::runtime_error("unrecognized XFade node");
   }
   if(node.args.size()!=count)throw std::runtime_error("invalid node arity");
   nodes.push_back(node);
  }
  if(nodes.empty()||nodes.back().descriptor!=0x5966e)throw std::runtime_error("missing original numerator");
  std::ifstream resource(argv[5],std::ios::binary);
  const auto loaded=native::loadXFadeControlTables(resource);
  if(!loaded)throw std::runtime_error("invalid private control tables");
  const auto& tables=*loaded;
  std::ifstream denominatorResource(argv[6],std::ios::binary);
  const auto denominatorTables=native::loadBiquadDenominatorTables(denominatorResource);
  if(!denominatorTables)throw std::runtime_error("invalid private denominator tables");
  std::mt19937 rng(20057943);native::XFadeProcessor processor;
  std::array<std::array<native::XFadeHistory,2>,3> histories{};
  unsigned samples=0,transfers=0,contexts=0;std::uint32_t coefficientHash=2166136261u;
  const unsigned cases=unsigned(std::stoul(argv[4]));
  if(cases<128||cases>32768)throw std::runtime_error("invalid context count");
  for(unsigned test=0;test<cases;++test) {
   // Complete raw coordinates, distinct deterministic sweeps on every axis.
   put(MemArea_X,0x56698,int32_t(selector*65536));
   for(unsigned axis=0;axis<6;++axis)put(MemArea_X,0x56699+axis,int32_t(((test*(axis*2+1)+axis*17)%128)*65536));
   if(cases>128) {
    if(test<16384) {
     put(MemArea_X,0x5669c,int32_t(*native::expandedReceiverWord(int32_t((test%128)*65536))));
     put(MemArea_X,0x5669e,int32_t((test/128)*65536));
    }else {
     put(MemArea_X,0x5669c,int32_t(rng()&0x7fffff));
     put(MemArea_X,0x5669e,int32_t(rng()&0x7fffff));
     put(MemArea_X,0x5669a,int32_t(rng()&0x7fffff));
    }
   }
   const native::StoredControls stored{get(MemArea_X,0x56698),get(MemArea_X,0x56699),get(MemArea_X,0x5669a),get(MemArea_X,0x5669b),get(MemArea_X,0x5669c),get(MemArea_X,0x5669d),get(MemArea_X,0x5669e)};
   const auto control=native::xfadeControls(stored,tables);
   if(!control)throw std::runtime_error("native controls failed");
   const auto denominator=native::denominator(control->frequency,control->slope,control->denominatorShape,get(MemArea_Y,0x43),*denominatorTables);
   if(!denominator)throw std::runtime_error("native denominator failed");
   const auto nativeRow=native::xfadeNumerator(control->weights,denominator->f1,denominator->f2);
   if(!nativeRow)throw std::runtime_error("native numerator failed");
   native::CoefficientWrites produced{731,{}};
   const auto composed=native::XFadeProcessor::generate(stored,get(MemArea_Y,0x43),tables,*denominatorTables,&produced);
   if(!composed||composed->b0!=nativeRow->b0||composed->b1!=nativeRow->b1||composed->b2!=nativeRow->b2||composed->f1!=nativeRow->f1||composed->f2!=nativeRow->f2)throw std::runtime_error("composed coefficient generation differs");
   for(const auto& node:nodes) {
    std::optional<native::XFadeCoefficients> expected;
    if(node.descriptor==0x5966e) {
     for(unsigned j=0;j<3;++j)if(control->weights[j]!=get(MemArea_X,node.args[j])) {
      std::cerr<<"weight test="<<test<<" axis="<<j<<" expected="<<control->weights[j]<<" original="<<get(MemArea_X,node.args[j])<<'\n';
      throw std::runtime_error("upstream control weights differ");
     }
     expected=native::xfadeNumerator({get(MemArea_X,node.args[0]),get(MemArea_X,node.args[1]),get(MemArea_X,node.args[2])},get(MemArea_Y,0x3b),get(MemArea_Y,0x3c));
     if(!expected)throw std::runtime_error("generated basis outside native numerator precondition");
    }
    if(node.descriptor==0x595b7 && (control->frequency!=get(MemArea_X,node.args[0])||control->slope!=get(MemArea_X,node.args[1])||control->denominatorShape!=get(MemArea_X,node.args[2])))throw std::runtime_error("upstream denominator inputs differ");
    run(memory.get(MemArea_P,node.descriptor),node.args);
    if(node.descriptor==0x595b7 && (denominator->f1!=get(MemArea_Y,0x3b)||denominator->f2!=get(MemArea_Y,0x3c)))throw std::runtime_error("joined native denominator differs");
    if(expected) {
     const std::array<int32_t,5> row{{expected->b0,expected->b1,expected->b2,expected->f1,expected->f2}};
     for(unsigned j=0;j<5;++j) {
      if(row[j]!=get(MemArea_Y,0x38+j))throw std::runtime_error("numerator transfer differs");
      coefficientHash=(coefficientHash^unsigned(row[j]))*16777619u;++transfers;
     }
    }
   }
   const auto c=*nativeRow;
   if(c.b0!=get(MemArea_Y,0x38)||c.b1!=get(MemArea_Y,0x39)||c.b2!=get(MemArea_Y,0x3a)||c.f1!=get(MemArea_Y,0x3b)||c.f2!=get(MemArea_Y,0x3c))throw std::runtime_error("joined native coefficient row differs");
   if(produced.shapeY34!=get(MemArea_Y,0x34)||produced.row.b0!=c.b0||produced.row.b1!=c.b1||produced.row.b2!=c.b2||produced.row.f1!=c.f1||produced.row.f2!=c.f2)throw std::runtime_error("published coefficient scratch differs");
   ++contexts;
   if(test>=128)continue;
   if(test==0){if(!processor.construct(stored,get(MemArea_Y,0x43),tables,*denominatorTables))throw std::runtime_error("construct failed");}
   else if(!processor.controls(stored))throw std::runtime_error("update failed");
   const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];
   std::array<std::array<int32_t,128>,2> audio{},expected{};
   for(unsigned channel=0;channel<2;++channel)for(unsigned i=0;i<frames;++i) {
    audio[channel][i]=int32_t(rng()&0xffffff)-0x800000;
    if(test%11==0)audio[channel][i]=0;
   }
   for(unsigned i=0;i<frames;++i) {
    const auto out=processor.step({audio[0][i],audio[1][i]});
    if(!out)throw std::runtime_error("native graph stopped");
    expected[0][i]=(*out)[0];expected[1][i]=(*out)[1];
   }
   for(unsigned stage=0;stage<native::xfadeSections(selector);++stage)for(unsigned channel=0;channel<2;++channel) {
    const auto& h=histories[stage][channel];
    for(unsigned i=0;i<frames;++i)put(MemArea_X,0x72000+i,audio[channel][i]);
    put(MemArea_Y,0x26,int32_t(frames/2-1));put(MemArea_Y,0x27,0);
    run(0x596a1,{0x72000,0x72000,unsigned(h.input2)&0xffffff,unsigned(h.input1)&0xffffff,unsigned(h.output2)&0xffffff,unsigned(h.output1)&0xffffff});
    for(unsigned i=0;i<frames;++i)audio[channel][i]=get(MemArea_X,0x72000+i);
    histories[stage][channel]={get(MemArea_X,0x70003),get(MemArea_X,0x70002),get(MemArea_X,0x70005),get(MemArea_X,0x70004)};
    const auto& actual=processor.graph().histories()[stage][channel];const auto& original=histories[stage][channel];
    if(actual.input1!=original.input1||actual.input2!=original.input2||actual.output1!=original.output1||actual.output2!=original.output2)throw std::runtime_error("cascade history differs");
   }
   for(unsigned channel=0;channel<2;++channel)for(unsigned i=0;i<frames;++i) {
    if(audio[channel][i]!=expected[channel][i])throw std::runtime_error("instantiated graph output differs");
    ++samples;
   }
  }
  std::cout<<"PASS selector="<<selector<<" contexts="<<contexts<<" samples="<<samples<<" coefficient_words="<<transfers<<" coefficient_hash="<<coefficientHash<<" max_word_error=0\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}

#include "virion/ti2_distortion_spice_stream.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace s=virion::ti2::distortion_spice_word;
namespace c=virion::ti2::distortion_classic_word;
int main(int argc,char** argv){try{
 if(argc!=4&&argc!=5)return 2;
 const bool modernMain=argc==5&&std::string(argv[4])=="--modern-main";
 if(argc==5&&!modernMain)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,w;while(seed>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!seed.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){const auto x=memory.get(a,p);return x&0x800000?int(x)-0x1000000:int(x);};
 const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x));};
 const int mainUnity=get(MemArea_X,0x1f04),mainCoordinate=get(MemArea_Y,0x17),
     mainLookupOffset=get(MemArea_Y,0x16),mainReload=get(MemArea_X,0x1fa7);
 const auto node=[&](unsigned entry,std::vector<unsigned> args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x71000&&steps++<20000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("node timeout");};
 const auto bytes=[](const char* path){std::ifstream f(path,std::ios::binary);return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)),{});};
 const auto cb=bytes(argv[2]),sb=bytes(argv[3]);const auto control=c::ControlResources::parse(cb.data(),cb.size());const auto resource=s::Resources::parse(sb.data(),sb.size());if(!control||!resource)return 2;
 for(unsigned i=0;i<s::Resources::count;++i)if(resource->known[i])put(MemArea_Y,s::Resources::base+i,resource->words[i]);
 std::mt19937 rng(720072);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
 unsigned currentSelector=0,currentTest=0,controlWords=0,audioWords=0,stateWords=0,lookupWords=0,constructorWords=0;
 const auto check=[&](const char* name,int actual,int expected,unsigned i){if(actual==expected)return;std::cerr<<"FAIL "<<name<<" selector="<<currentSelector<<" test="<<currentTest<<" i="<<i<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(name);};
 const auto coeffCheck=[&](auto coeff){unsigned address=0x38;for(auto value:{coeff.b0,coeff.b1,coeff.feedback}){check("coefficient",get(MemArea_Y,address),value,address);++address;++controlWords;}};
 const auto first=[&](int cutoff,int gain,bool hp){put(MemArea_X,0x75000,cutoff);put(MemArea_X,0x75001,gain);node(0x594a8,{0x75000,0x75001,hp?0x4594cdu:0x4594c8u});};
 const auto treble=[&](int value){put(MemArea_X,0x75000,value);node(0x5b98e,{0x75000,0x1f05,0x75010});node(0x5b9c1,{0x75010,0x5ac78,0x1f15,0x75011});node(0x5b9c1,{0x75010,0x1f05,0x75011,0x75012});node(0x5b944,{0x75010,0x5ac77,0x75010});node(0x5bb19,{0x75011,0x75011});node(0x5bb19,{0x75012,0x75012});node(0x594a8,{0x75010,0x1f16,0});node(0x59509,{0x75011,0x75012});};
 for(unsigned test=0;test<1024;++test){currentTest=test;for(unsigned descriptor:std::array<unsigned,8>{{0x5951f,0x5954e,0x59581,0x5969b,0x5af59,0x5afec,0x5bd2e,0x5bd8e}}){
  unsigned extra=descriptor==0x5969b?4:descriptor==0x5951f||descriptor==0x5954e||descriptor==0x59581?2:descriptor==0x5af59||descriptor==0x5afec?1:0;
  unsigned count=descriptor==0x5af59?3:descriptor==0x5afec?4:2;
  std::array<unsigned,4> args{{unsigned(word())&0xffffff,unsigned(word())&0xffffff,unsigned(word())&0xffffff,unsigned(word())&0xffffff}};
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R4,0x70100);wr(Reg_R3,0x70200);
  for(unsigned i=0;i<count;++i)put(MemArea_X,0x70100+i,int(args[i]));for(unsigned i=0;i<count+extra;++i)put(MemArea_X,0x70200+i,word());
  put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,get(MemArea_P,descriptor+1));dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
  for(unsigned i=0;i<count+extra;++i){unsigned expected=i<count?args[i]:(descriptor==0x5af59||descriptor==0x5afec)?0x800000u:0u;check("constructor",get(MemArea_X,0x70200+i),c::rawWord(expected),i);++constructorWords;}
 }}
 unsigned streamWords=0,streamStates=0;
 for(unsigned selector=20;selector<=25;++selector){currentSelector=selector;s::Inner native;s::Graph graph;s::Stream stream;if(!native.construct(selector)||!graph.construct(selector)||!stream.construct(selector))return 2;
  std::array<int,2> dryHistory{{-8388608,-8388608}},wetHistory=dryHistory;std::array<std::array<int,4>,2> highcutHistory{};int countdown=0;unsigned outerWords=0;
  std::array<std::array<std::array<int,2>,2>,6> histories{};std::array<std::array<int,4>,2> bands{};
  for(unsigned test=0;test<(modernMain?1024u:69632u);++test){currentTest=test;
   s::Sources source;source.drive=test<256?int(test)*32768:test%7?int(rng()&0x7fffff):word();source.tone=test<256?int(test)*32768:test%5?int(rng()&0x7fffff):word();source.lookupOffset=1;source.unity=test%23?0x7fffff:word();source.rate=control->firstOrder.rateWords[(test/2)%2];source.controlOffset=test%13?0xc0000:word();source.controlCoordinate=test%17?0x7fffff:word();if(test>=4096){source.drive=0x3f0000+int((test-4096)&0xffff);source.tone=0x3f0000+int((test-2048)&0xffff);source.unity=0x7fffff;source.controlOffset=0xc0000;source.controlCoordinate=0x7fffff;}
   if(modernMain){
    node(0x5b8ab,{0x56521,0x1fa8});source.controlOffset=get(MemArea_X,0x1fa8);
    check("modern MAIN offset",source.controlOffset,get(MemArea_X,0x56521),test);
    source.drive=int(test%128)*65536;source.tone=int(((test/128)*17+test*29)%128)*65536;
    source.unity=mainUnity;source.controlCoordinate=mainCoordinate;source.lookupOffset=mainLookupOffset;
    source.rate=control->firstOrder.rateWords[1];
   }
   put(MemArea_Y,0x43,source.rate);put(MemArea_Y,0x16,source.lookupOffset);put(MemArea_X,0x1f04,source.unity);
   const auto produced=s::produce(*resource,*control,selector,source);if(!produced)throw std::runtime_error("native producer unavailable");const auto& p=*produced;
   const auto fixed=[&](unsigned a){return *resource->at(a);};
   const auto table=[&](unsigned a,int value){put(MemArea_X,0x75100,value);node(0x5ba4c,{0x75100,a,0x75101});const auto actual=get(MemArea_X,0x75101);const auto expected=s::lookup(*resource,a,value,source.lookupOffset);if(!expected)throw std::runtime_error("lookup unavailable");check("lookup",actual,*expected,a);++lookupWords;return actual;};
   const auto tone2=c::transfer(2*std::int64_t(source.tone)*c::unit);
   // Original nonlinear producer and both retained coefficient words.
   put(MemArea_X,0x75100,source.drive);put(MemArea_X,0x1fa8,source.controlOffset);put(MemArea_Y,0x17,source.controlCoordinate);node(0x5bccf,{0x75100,selector>=23?0x5bca7u:0x55860u});check("nonlinear drive",get(MemArea_Y,0x34),p.nonlinear.drive,0);check("nonlinear gain",get(MemArea_Y,0x35),p.nonlinear.gain,0);controlWords+=2;
   const auto produceFirst=[&](unsigned index,int cutoff,int gain,bool hp=false){first(cutoff,gain,hp);coeffCheck(p.first[index]);};
   const auto produceTreble=[&](unsigned index,int value){treble(value);coeffCheck(p.first[index]);};
   if(selector==20){produceTreble(0,fixed(0x555ff));produceFirst(1,fixed(0x55600),source.unity);produceFirst(2,table(0x55608,tone2),source.unity);produceFirst(3,fixed(0x55601),source.unity,true);}
   else if(selector==21){produceTreble(0,table(0x5565a,source.drive));produceFirst(1,fixed(0x55652),source.unity);produceFirst(2,fixed(0x55653),source.unity,true);}
   else if(selector==22){produceTreble(0,fixed(0x55696));produceFirst(1,fixed(0x55697),table(0x556a3,source.tone));produceFirst(2,fixed(0x55698),table(0x556a9,source.tone),true);produceFirst(3,fixed(0x5569b),fixed(0x5569c));}
   else if(selector==23){produceFirst(0,fixed(0x556f3),source.unity);produceFirst(1,fixed(0x556f4),source.unity,true);produceFirst(2,fixed(0x556f5),table(0x556ff,source.tone));produceFirst(3,fixed(0x556f6),table(0x55705,source.tone),true);produceFirst(4,fixed(0x556f7),fixed(0x556f8));}
   else if(selector==24){produceTreble(0,table(0x5576a,source.drive));produceFirst(1,table(0x55770,tone2),source.unity);put(MemArea_X,0x75101,table(0x55764,source.drive));node(0x595bd,{0x5575b,0x75101,0x1f04,0x459606});unsigned a=0x38;for(auto v:{p.band.b0,p.band.b1,p.band.b2,p.band.f1,p.band.f2}){check("band coefficient",get(MemArea_Y,a),v,a);++a;++controlWords;}}
   else produceFirst(0,fixed(0x557b9),source.unity);
   if(test>=4096)continue;
   s::Audio expected{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<66;++i){const int value=test%23?word():0;put(MemArea_X,0x72000+ch*512+i,value);if(i<64){expected[ch][i]=value;put(MemArea_X,0x72c00+ch*512+i,value);}}
   auto graphExpected=expected;s::Visit visit;visit.source=source;visit.mix=test%13==0?0x7fffff:test%17==0?0:test%31==0?0x7fffef:test%37==0?0x7ffff0:word();visit.highcut=test%7<3?int(rng()&0x7fffff):0;visit.reload=test%29?128:-visit.highcut;
   if(modernMain){const unsigned raw=test*13%128;visit.mix=raw==127?0x7fffff:int(raw*65536);visit.reload=mainReload;}
   const auto hc=c::highcutCoefficients(*control,visit.highcut,source.unity,source.rate);if(!hc||!graph.process(*resource,visit,p,*hc,graphExpected))throw std::runtime_error("native outer graph");
   if(!stream.begin(*resource,visit,p,*hc))throw std::runtime_error("native stream begin");
   for(unsigned i=0;i<64;++i){const auto output=stream.step(*resource,{expected[0][i],expected[1][i]});if(!output)throw std::runtime_error("native stream step");for(unsigned ch=0;ch<2;++ch){check("stream audio",(*output)[ch],graphExpected[ch][i],i);++streamWords;}}
   check("stream countdown",stream.highcutCountdown(),graph.highcutCountdown(),0);++streamStates;
   for(unsigned ch=0;ch<2;++ch){
    check("stream dry history",stream.dryHistory()[ch].previousTarget,graph.dryHistory()[ch].previousTarget,ch);check("stream wet history",stream.wetHistory()[ch].previousTarget,graph.wetHistory()[ch].previousTarget,ch);streamStates+=2;
    for(unsigned stage=0;stage<6;++stage){const auto a=stream.history()[stage][ch],b=graph.inner().history()[stage][ch];check("stream first input",a.previousInput,b.previousInput,stage);check("stream first output",a.previousOutput,b.previousOutput,stage);streamStates+=2;}
    const auto stateCheck=[&](const auto& a,const auto& b){check("stream biquad input1",a.input1,b.input1,ch);check("stream biquad input2",a.input2,b.input2,ch);check("stream biquad output1",a.output1,b.output1,ch);check("stream biquad output2",a.output2,b.output2,ch);streamStates+=4;};
    stateCheck(stream.bandHistory()[ch],graph.inner().bandHistory()[ch]);stateCheck(stream.highcutHistory()[ch],graph.highcutHistory()[ch]);
   }
   if(!native.process(*resource,p,expected))throw std::runtime_error("native inner");
   put(MemArea_Y,0x22,64);put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);put(MemArea_Y,0x24,63);put(MemArea_Y,0x25,32);put(MemArea_Y,0x20,6);
   const bool mix=visit.mix<0x7ffff0;
   if(mix){put(MemArea_X,0x76100,visit.mix);put(MemArea_X,0x76101,source.unity);node(0x5bbcc,{0x76100,0x76101,0x76000,0x76001});for(unsigned ch=0;ch<2;++ch){node(0x5af5f,{0x76000,0x72c00+ch*512,0x73000+ch*512,unsigned(dryHistory[ch])});dryHistory[ch]=get(MemArea_X,0x70003);}}
   const auto filter=[&](unsigned stage,bool scaled=false,bool add=false,unsigned input=0x72000,unsigned output=0x72000){auto coeff=p.first[stage];unsigned a=0x38;for(auto value:{coeff.b0,coeff.b1,coeff.feedback})put(MemArea_Y,a++,value);for(unsigned ch=0;ch<2;++ch){node(scaled?0x59554:add?0x59587:0x59525,{input+ch*512,output+ch*512,unsigned(histories[stage][ch][0]),unsigned(histories[stage][ch][1])});for(unsigned i=0;i<2;++i)histories[stage][ch][i]=get(MemArea_X,0x70002+i);}};
   const auto shape=[&](){put(MemArea_Y,0x34,p.nonlinear.drive);put(MemArea_Y,0x35,p.nonlinear.gain);put(MemArea_Y,0x36,selector>=23?1:64);put(MemArea_Y,0x37,selector>=23?0x5c0d8:0x5581f);for(unsigned ch=0;ch<2;++ch){const unsigned target=test%2?0x72800+ch*512:0x72000+ch*512;node(selector>=23?0x5bd94:0x5bd34,{0x72000+ch*512,target});if(test%2)for(unsigned i=0;i<64;++i)put(MemArea_X,0x72000+ch*512+i,get(MemArea_X,target+i));}};
   const auto save=[&](){for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<66;++i)put(MemArea_X,0x72400+ch*512+i,get(MemArea_X,0x72000+ch*512+i));};
   if(selector==20){filter(0,true);filter(1);shape();filter(2);filter(3);}
   else if(selector==21){filter(0,true);filter(1);filter(2);shape();}
   else if(selector==22){filter(0,true);shape();save();filter(1);filter(2,false,true,0x72400);filter(3,true);}
   else if(selector==23){filter(0);filter(1);shape();save();filter(2);filter(3,false,true,0x72400);filter(4,true);}
   else if(selector==24){filter(0,true);unsigned a=0x38;for(auto value:{p.band.b0,p.band.b1,p.band.b2,p.band.f1,p.band.f2})put(MemArea_Y,a++,value);for(unsigned ch=0;ch<2;++ch){node(0x596a1,{0x72000+ch*512,0x72000+ch*512,unsigned(bands[ch][0]),unsigned(bands[ch][1]),unsigned(bands[ch][2]),unsigned(bands[ch][3])});for(unsigned i=0;i<4;++i)bands[ch][i]=get(MemArea_X,0x70002+i);}shape();filter(1);}
   else {shape();filter(0);}
   for(unsigned ch=0;ch<2;++ch){for(unsigned i=0;i<64;++i){check("audio",get(MemArea_X,0x72000+ch*512+i),expected[ch][i],i);++audioWords;}for(unsigned j=0;j<6;++j){const auto h=native.history()[j][ch];check("input history",histories[j][ch][0],h.previousInput,j);check("output history",histories[j][ch][1],h.previousOutput,j);stateWords+=2;}const auto h=native.bandHistory()[ch];unsigned i=0;for(auto v:{h.input2,h.input1,h.output2,h.output1}){check("band history",bands[ch][i],v,i);++i;}stateWords+=4;}
   put(MemArea_X,0x75000,visit.highcut);node(0x5ba12,{0x75000,0x1e74,0x1e73,0x75010});node(0x595bd,{0x75010,0x1f10,0x1f04,0x4595f1});{unsigned a=0x38;for(auto value:{hc->b0,hc->b1,hc->b2,hc->f1,hc->f2}){check("outer coefficient",get(MemArea_Y,a),value,a);++a;++controlWords;}}
   put(MemArea_X,0x74000,visit.highcut);put(MemArea_X,0x1fa7,visit.reload);wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   const std::array<int,7> gateArgs{{0x74000,countdown,4,0x71000,0,0,0x71001}};for(unsigned i=0;i<gateArgs.size();++i)put(MemArea_X,0x70000+i,gateArgs[i]);wr(Reg_R3,0x70000);dsp.setPC(0x54e29);unsigned steps=0;while(dsp.getPC().var!=0x71000&&dsp.getPC().var!=0x71001&&steps++<100)dsp.execInterpreter();
   countdown=visit.highcut?visit.reload:std::max(0,countdown-64);check("original countdown",get(MemArea_X,0x70001),countdown,0);if(dsp.getPC().var!=(std::int64_t(visit.highcut)+countdown!=0?0x71000u:0x71001u))throw std::runtime_error("original gate route");
   if(std::int64_t(visit.highcut)+countdown!=0){unsigned a=0x38;for(auto value:{hc->b0,hc->b1,hc->b2,hc->f1,hc->f2})put(MemArea_Y,a++,value);for(unsigned ch=0;ch<2;++ch){node(0x596a1,{0x72000+ch*512,0x72000+ch*512,unsigned(highcutHistory[ch][0]),unsigned(highcutHistory[ch][1]),unsigned(highcutHistory[ch][2]),unsigned(highcutHistory[ch][3])});for(unsigned i=0;i<4;++i)highcutHistory[ch][i]=get(MemArea_X,0x70002+i);}}
   if(mix)for(unsigned ch=0;ch<2;++ch){node(0x5aff2,{0x76001,0x72000+ch*512,0x73000+ch*512,0x72000+ch*512,unsigned(wetHistory[ch])});wetHistory[ch]=get(MemArea_X,0x70004);}
   for(unsigned ch=0;ch<2;++ch){for(unsigned i=0;i<64;++i){check("outer audio",get(MemArea_X,0x72000+ch*512+i),graphExpected[ch][i],i);++outerWords;}check("dry history",dryHistory[ch],graph.dryHistory()[ch].previousTarget,ch);check("wet history",wetHistory[ch],graph.wetHistory()[ch].previousTarget,ch);const auto h=graph.highcutHistory()[ch];unsigned i=0;for(auto v:{h.input2,h.input1,h.output2,h.output1}){check("highcut history",highcutHistory[ch][i],v,i);++i;}stateWords+=6;}
   check("countdown",countdown,graph.highcutCountdown(),0);++stateWords;
  }
  std::cout<<"PASS outer selector="<<selector<<" audioWords="<<outerWords<<" maxError=0\n";
 }
 std::cout<<"PASS spice stream audioWords="<<streamWords<<" stateWords="<<streamStates<<" maxError=0\n";
 std::cout<<"PASS selectors20–25 continuousVectors="<<(modernMain?6144:24576)<<" denseFractionalProducerContexts="<<(modernMain?0:393216)<<" modernMain="<<modernMain<<" audioWords="<<audioWords<<" controlWords="<<controlWords<<" lookupWords="<<lookupWords<<" constructorWords="<<constructorWords<<" stateWords="<<stateWords<<" maxError=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

#include "virion/ti2_distortion_common_stream.hpp"
#include "virion/ti2_distortion_legacy_common_stream.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>
using namespace dsp56k;
static_assert(!g_useJIT,"Reference headers and archives must use FORCE_INTERPRETER");
namespace c=virion::ti2::distortion_classic_word;
int main(int argc,char** argv){try{
 if(argc!=4&&argc!=5)return 2;
 const bool playback=argc==5&&std::string(argv[4])=="--ordinary-playback";
 const bool waveStreamOnly=argc==5&&std::string(argv[4])=="--wave-stream";
 const bool legacyStreamOnly=waveStreamOnly||(argc==5&&std::string(argv[4])=="--legacy-common-stream");
 const bool streamOnly=legacyStreamOnly||playback||(argc==5&&std::string(argv[4])=="--common-stream");if(argc==5&&!streamOnly)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,w;while(seed>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!seed.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){const auto x=memory.get(a,p);return x&0x800000?int(x)-0x1000000:int(x);};
 const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x));};
 const auto node=[&](unsigned entry,std::vector<unsigned> args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x71000&&steps++<20000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("node timeout");};
 std::ifstream cr(argv[2],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(cr)),{});const auto controls=c::ControlResources::parse(bytes.data(),bytes.size());if(!controls)return 2;
 std::ifstream rr(argv[3],std::ios::binary);std::vector<unsigned char> rb((std::istreambuf_iterator<char>(rr)),{});const auto parsed=c::CommonResources::parse(rb.data(),rb.size());if(!parsed)return 2;const auto& resources=*parsed;
 for(unsigned i=0;i<258;++i)if(resources.waveKnown[i])put(MemArea_X,0x40042+i,resources.wave[i]);for(unsigned i=0;i<518;++i)if(resources.foldingKnown[i])put(MemArea_X,0x5bf54+i,resources.folding[i]);for(unsigned i=0;i<64;++i)put(MemArea_X,0x46cc1+i,resources.rectifier[i]);
 c::Resources classic;for(unsigned i=0;i<9;++i)classic.drive[i]=get(MemArea_X,0x4541c+i);
 std::mt19937 rng(700070);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
 const auto check=[&](const char* name,int actual,int expected,unsigned test,unsigned i){if(actual==expected)return;std::cerr<<"FAIL "<<name<<" test="<<test<<" i="<<i<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(name);};
 int mainOffset=0;
 if(playback){node(0x5b8ab,{0x56521,0x1fa8});mainOffset=get(MemArea_X,0x1fa8);check("modern MAIN offset copy",mainOffset,get(MemArea_X,0x56521),0,0);}
 unsigned controlWords=0,audioWords=0;
 for(unsigned test=0;test<32768;++test){
  const unsigned selector=test%6+12;
  const int drive=test<1536?int(test/6)*32768:test%11?int(rng()&0x7fffff):word(),offset=test%5?0xc0000:word(),coordinate=test%7?0x7fffff:word();
  const auto coeff=c::commonControls(*controls,resources,selector,drive,offset,coordinate);if(!coeff)throw std::runtime_error("native controls unavailable");
  put(MemArea_X,0x74000,drive);put(MemArea_X,0x1fa8,offset);put(MemArea_Y,0x17,coordinate);
  constexpr std::array<unsigned,6> record{{0x5bca7,0x5bcb3,0x5bcb6,0x5bcb9,0x5bcbc,0x5bcbf}};
  node(0x5bccf,{0x74000,record[selector-12]});check("drive",get(MemArea_Y,0x34),coeff->drive,test,0);check("gain",get(MemArea_Y,0x35),coeff->gain,test,0);controlWords+=2;
  c::CommonControls selected=*coeff;if(test%3==0){selected={word(),word()};put(MemArea_Y,0x34,selected.drive);put(MemArea_Y,0x35,selected.gain);}
  std::array<int,64> expected{};for(unsigned i=0;i<66;++i){const int input=test%23?word():0;put(MemArea_X,0x72000+i,input);if(i<64){const auto value=c::commonTransfer(resources,selector,selected,input);if(!value)throw std::runtime_error("native transfer unavailable");expected[i]=*value;}}
  put(MemArea_Y,0x24,63);put(MemArea_Y,0x25,32);put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);
  const unsigned target=test%2?0x72400:0x72000;node(selector==12?0x5bd94:selector<=14?0x5bd34:0x5be0c,{0x72000,target});

  for(unsigned i=0;i<64;++i){check("audio",get(MemArea_X,target+i),expected[i],test,i);++audioWords;}
 }
 unsigned legacyWords=0,legacyStates=0,legacyControl=0,unavailable=0;
 c::CommonLegacyState nativeHistory;
 for(unsigned test=0;!streamOnly&&test<16384;++test){
  const unsigned selector=test%3+5;const c::RawControls raw{word(),int(rng()&0x7fffff)};const int offset=test%5?0:word();
  const auto coeff=c::commonLegacyControls(classic,resources,selector,raw);if(!coeff)throw std::runtime_error("legacy controls unavailable");
  std::array<std::array<int,64>,2> expected{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<66;++i){const int input=test%17?word():0;put(MemArea_X,0x72000+ch*512+i,input);if(i<64)expected[ch][i]=input;}
  if(test%31==0)for(auto& row:nativeHistory.history)for(auto& v:row)v=word();
  const auto previous=nativeHistory;const bool available=c::processCommonLegacy(classic,resources,selector,raw,offset,nativeHistory,expected);if(!available)++unavailable;
  put(MemArea_X,0,0x1000);put(MemArea_Y,0,0x1000);put(MemArea_X,0x1f00,0x72000);put(MemArea_X,0x1f01,0x72200);put(MemArea_Y,0x4856e,32);put(MemArea_Y,0x4856c,64);put(MemArea_X,0x484b7,offset);
  constexpr std::array<int,3> owners{{0x3453f4,0x7453f8,0x453fc}};put(MemArea_X,0x1033,owners[selector-5]);put(MemArea_X,0x1034,raw.x34);put(MemArea_Y,0x1034,raw.y34);
  for(unsigned ch=0;ch<2;++ch){put(MemArea_X,0x1035+ch,previous.history[ch][0]);put(MemArea_Y,0x1035+ch,previous.history[ch][1]);}
  const std::array<unsigned,4> guardAddress{{0x71fff,0x72040,0x721ff,0x72240}};std::array<int,4> guard;for(unsigned i=0;i<4;++i){guard[i]=word();put(MemArea_X,guardAddress[i],guard[i]);}
  node(0x56c52,{});for(unsigned i=0;i<4;++i)check("legacy guard",get(MemArea_X,guardAddress[i]),guard[i],test,i);TReg24 restored;dsp.readReg(Reg_M6,restored);if(restored.var!=0xffffff)throw std::runtime_error("legacy modulo restore");
  check("legacy scale",get(MemArea_X,0xb31),coeff->scale,test,0);check("legacy gain",get(MemArea_X,0xb33),coeff->gain,test,0);legacyControl+=2;
  if(available){for(unsigned ch=0;ch<2;++ch){for(unsigned i=0;i<64;++i){check("legacy audio",get(MemArea_X,0x72000+ch*512+i),expected[ch][i],test,i);++legacyWords;}check("legacy input history",get(MemArea_X,0x1035+ch),nativeHistory.history[ch][0],test,ch);check("legacy output history",get(MemArea_Y,0x1035+ch),nativeHistory.history[ch][1],test,ch);legacyStates+=2;}}
 }
 unsigned nullWords=0,resetWords=0;
 for(unsigned test=0;!streamOnly&&test<1024;++test){
  std::array<int,128> before{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<64;++i){before[ch*64+i]=word();put(MemArea_X,0x72000+ch*512+i,before[ch*64+i]);}
  put(MemArea_X,0x1033,0);node(0x56c52,{});for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<64;++i){check("legacy null",get(MemArea_X,0x72000+ch*512+i),before[ch*64+i],test,i);++nullWords;}
  for(unsigned ch=0;ch<2;++ch){put(MemArea_X,0x1035+ch,word());put(MemArea_Y,0x1035+ch,word());}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,0x5076d);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("legacy reset timeout");for(unsigned ch=0;ch<2;++ch){check("legacy reset X",get(MemArea_X,0x1035+ch),0,test,ch);check("legacy reset Y",get(MemArea_Y,0x1035+ch),0,test,ch);resetWords+=2;}
 }
 if(!streamOnly)std::cout<<"PASS legacy nullWords="<<nullWords<<" actual resetWords="<<resetWords<<" maxError=0\n";
 unsigned graphWords=0,graphStates=0,producerWords=0;
 for(unsigned selector:std::array<unsigned,9>{{5,6,7,12,13,14,15,16,17}}){
   if(waveStreamOnly?selector!=6:(legacyStreamOnly?!c::LegacyCommonStream::supports(selector):(streamOnly&&selector<12)))continue;
   c::CommonStream stream;if(streamOnly&&!legacyStreamOnly&&!stream.construct(selector))throw std::runtime_error("stream construct");
   c::WaveShaperStream waveStream;if(waveStreamOnly&&!waveStream.construct(selector))throw std::runtime_error("wave stream construct");
   c::LegacyCommonStream legacyStream;if(legacyStreamOnly&&!waveStreamOnly&&!legacyStream.construct(selector))throw std::runtime_error("legacy stream construct");
   c::Graph graph;if(!graph.construct(selector))throw std::runtime_error("graph construct");
   c::CommonLegacyState legacyHistory;int innerHistory=0;
   std::array<std::array<int,2>,2> trebleHistory{};
   std::array<std::array<int,4>,2> highcutHistory{};
   std::array<int,2> dryHistory{{-8388608,-8388608}},wetHistory=dryHistory;
   int trebleCountdown=0,highcutCountdown=0;
   const auto gate=[&](int current,int& previous,int reload,unsigned test){
    put(MemArea_X,0x74000,current);put(MemArea_X,0x1fa7,reload);
    wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
    const std::array<int,7> args{{0x74000,previous,4,0x71000,0,0,0x71001}};for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,args[i]);wr(Reg_R3,0x70000);dsp.setPC(0x54e29);unsigned steps=0;while(dsp.getPC().var!=0x71000&&dsp.getPC().var!=0x71001&&steps++<100)dsp.execInterpreter();
    const int want=current?reload:std::max(0,previous-64);check("gate countdown",get(MemArea_X,0x70001),want,test,0);previous=want;
    const bool active=std::int64_t(current)+want!=0;if(dsp.getPC().var!=(active?0x71000u:0x71001u))throw std::runtime_error("gate route");return active;
   };
   const auto wideGate=[&](int current,int& previous,unsigned test){
    put(MemArea_X,0x74000,current);wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
    const std::array<int,7> args{{0x74000,previous,4,0x71000,0,0,0x71001}};for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,args[i]);wr(Reg_R3,0x70000);dsp.setPC(0x54e0b);unsigned steps=0;while(dsp.getPC().var!=0x71000&&dsp.getPC().var!=0x71001&&steps++<100)dsp.execInterpreter();
    const bool active=std::int64_t(current)+previous!=0;previous=current;check("Wide gate history",get(MemArea_X,0x70001),previous,test,0);if(dsp.getPC().var!=(active?0x71000u:0x71001u))throw std::runtime_error("Wide gate route");return active;
   };
   const auto produce=[&](c::GraphVisit& visit,unsigned test){
     put(MemArea_Y,0x43,visit.rate);put(MemArea_X,0x1f04,visit.unity);
     const auto tc=c::trebleCoefficients(*controls,visit.treble,visit.rate);const auto hc=c::highcutCoefficients(*controls,visit.highcut,visit.unity,visit.rate);if(!tc||!hc)throw std::runtime_error("native coefficient producer");
     visit.trebleCoefficients=*tc;visit.highcutCoefficients=*hc;
     put(MemArea_X,0x75000,visit.treble);node(0x5b98e,{0x75000,0x1f05,0x75010});node(0x5b9c1,{0x75010,0x5ac78,0x1f15,0x75011});node(0x5b9c1,{0x75010,0x1f05,0x75011,0x75012});node(0x5b944,{0x75010,0x5ac77,0x75010});node(0x5bb19,{0x75011,0x75011});node(0x5bb19,{0x75012,0x75012});node(0x594a8,{0x75010,0x1f16,0});node(0x59509,{0x75011,0x75012});
     unsigned at=0x38;for(auto value:{tc->b0,tc->b1,tc->feedback}){check("treble producer",get(MemArea_Y,at),value,test,at);++at;++producerWords;}
     put(MemArea_X,0x75000,visit.highcut);node(0x5ba12,{0x75000,0x1e74,0x1e73,0x75010});node(0x595bd,{0x75010,0x1f10,0x1f04,0x4595f1});
     at=0x38;for(auto value:{hc->b0,hc->b1,hc->b2,hc->f1,hc->f2}){check("highcut producer",get(MemArea_Y,at),value,test,at);++at;++producerWords;}
   };
   for(unsigned test=0;test<8192;++test){
    c::GraphVisit visit;visit.mix=test%13==0?0x7fffff:test%17==0?0:word();visit.treble=test%7<3?int(rng()&0x7fffff):0;visit.highcut=test%11<5?int(rng()&0x7fffff):0;visit.unity=0x7fffff;visit.reload=test%19==0?0:128;visit.legacySelector=selector<=7?selector:0;visit.commonDrive=test%7<3?int(rng()&0x7fffff):0;if(test%37==0)visit.commonDrive=word();visit.controlOffset=playback?mainOffset:0xc0000;visit.controlCoordinate=0x7fffff;visit.rectifierRateOffset=test%19?0:word();if(test%29==0)visit.reload=-visit.treble;if(test%41==0)visit.reload=-visit.commonDrive;if(test%31==0)visit.mix=0x7fffef;if(test%37==0)visit.mix=0x7ffff0;
    visit.legacy={word(),int(rng()&0x7fffff)};if(selector==7)visit.legacyHistory=legacyHistory;visit.trebleCoefficients=virion::ti2::character::FirstOrderCoefficients{word(),word(),word()};visit.highcutCoefficients=virion::ti2::character::BiquadCoefficients{word(),word(),word(),word(),word()};
    visit.rate=controls->firstOrder.rateWords[(test/2)%2];if(test%2)produce(visit,test);
    std::array<std::array<int,64>,2> expected{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<66;++i){const int value=test%23?word():0;put(MemArea_X,0x72000+ch*512+i,value);if(i<64)expected[ch][i]=value;}
    visit.commonCoefficients=c::commonControls(*controls,resources,selector,visit.commonDrive,visit.controlOffset,visit.controlCoordinate);
    const auto input=expected;
    if(!graph.process(classic,visit,expected,&resources))throw std::runtime_error("native graph");
    const auto compareLegacyStream=[&](auto& legacyStream){
     if(!legacyStream.begin(classic,resources,visit))throw std::runtime_error("legacy stream begin");
     for(unsigned i=0;i<64;++i){const auto actual=legacyStream.step({input[0][i],input[1][i]});if(!actual)throw std::runtime_error("legacy stream sample");for(unsigned ch=0;ch<2;++ch)check("legacy stream audio",(*actual)[ch],expected[ch][i],test,i);}
     check("legacy stream treble countdown",legacyStream.trebleCountdown(),graph.trebleCountdown(),test,0);
     check("legacy stream highcut countdown",legacyStream.highcutCountdown(),graph.highcutCountdown(),test,0);
     for(unsigned ch=0;ch<2;++ch){
      for(unsigned field=0;field<2;++field)check("legacy stream PART",legacyStream.legacyHistory().history[ch][field],graph.legacyHistory().history[ch][field],test,ch);
      check("legacy stream dry",legacyStream.dryHistory()[ch].previousTarget,graph.dryHistory()[ch].previousTarget,test,ch);
      check("legacy stream wet",legacyStream.wetHistory()[ch].previousTarget,graph.wetHistory()[ch].previousTarget,test,ch);
      check("legacy stream treble input",legacyStream.trebleHistory()[ch].previousInput,graph.trebleHistory()[ch].previousInput,test,ch);
      check("legacy stream treble output",legacyStream.trebleHistory()[ch].previousOutput,graph.trebleHistory()[ch].previousOutput,test,ch);
      const auto a=legacyStream.highcutHistory()[ch],b=graph.highcutHistory()[ch];
      check("legacy stream highcut input1",a.input1,b.input1,test,ch);check("legacy stream highcut input2",a.input2,b.input2,test,ch);
      check("legacy stream highcut output1",a.output1,b.output1,test,ch);check("legacy stream highcut output2",a.output2,b.output2,test,ch);
     }
    };
    if(waveStreamOnly)compareLegacyStream(waveStream);
    else if(legacyStreamOnly)compareLegacyStream(legacyStream);
    if(streamOnly&&!legacyStreamOnly){
     if(!stream.begin(resources,visit))throw std::runtime_error("stream begin");
     for(unsigned i=0;i<64;++i){const auto actual=stream.step(resources,{input[0][i],input[1][i]});if(!actual)throw std::runtime_error("stream sample");for(unsigned ch=0;ch<2;++ch)check("stream audio",(*actual)[ch],expected[ch][i],test,i);}
     check("stream inner history",stream.innerHistory(),graph.innerHistory(),test,0);
     check("stream treble countdown",stream.trebleCountdown(),graph.trebleCountdown(),test,0);
     check("stream highcut countdown",stream.highcutCountdown(),graph.highcutCountdown(),test,0);
     for(unsigned ch=0;ch<2;++ch){
      check("stream dry history",stream.dryHistory()[ch].previousTarget,graph.dryHistory()[ch].previousTarget,test,ch);
      check("stream wet history",stream.wetHistory()[ch].previousTarget,graph.wetHistory()[ch].previousTarget,test,ch);
      check("stream treble input",stream.trebleHistory()[ch].previousInput,graph.trebleHistory()[ch].previousInput,test,ch);
      check("stream treble output",stream.trebleHistory()[ch].previousOutput,graph.trebleHistory()[ch].previousOutput,test,ch);
      const auto a=stream.highcutHistory()[ch],b=graph.highcutHistory()[ch];
      check("stream highcut input1",a.input1,b.input1,test,ch);check("stream highcut input2",a.input2,b.input2,test,ch);
      check("stream highcut output1",a.output1,b.output1,test,ch);check("stream highcut output2",a.output2,b.output2,test,ch);
     }
    }
    put(MemArea_Y,0x22,64);put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);put(MemArea_Y,0x24,63);put(MemArea_Y,0x20,6);
    const bool mix=visit.mix<0x7ffff0;
    if(mix){
     put(MemArea_X,0x74100,visit.mix);put(MemArea_X,0x74101,visit.unity);node(0x5bbcc,{0x74100,0x74101,0x73000,0x73001});
     for(unsigned ch=0;ch<2;++ch){node(0x5af5f,{0x73000,0x72000+ch*512,0x72400+ch*512,unsigned(dryHistory[ch])});dryHistory[ch]=get(MemArea_X,0x70003);}
    }
    if(gate(visit.treble,trebleCountdown,visit.reload,test)){
     const auto coeff=*visit.trebleCoefficients;put(MemArea_Y,0x38,coeff.b0);put(MemArea_Y,0x39,coeff.b1);put(MemArea_Y,0x3a,coeff.feedback);
     for(unsigned ch=0;ch<2;++ch){node(0x59554,{0x72000+ch*512,0x72000+ch*512,unsigned(trebleHistory[ch][0]),unsigned(trebleHistory[ch][1])});for(unsigned i=0;i<2;++i)trebleHistory[ch][i]=get(MemArea_X,0x70002+i);}
    }
    put(MemArea_X,0,0x1000);put(MemArea_Y,0,0x1000);put(MemArea_X,0x1f00,0x72000);put(MemArea_X,0x1f01,0x72200);put(MemArea_Y,0x4856e,32);
    put(MemArea_X,0x1033,visit.legacySelector?std::array<int,3>{{0x3453f4,0x7453f8,0x453fc}}[visit.legacySelector-5]:0);put(MemArea_X,0x1034,visit.legacy.x34);put(MemArea_Y,0x1034,visit.legacy.y34);
    if(selector<=7){
     put(MemArea_Y,0x4856c,64);put(MemArea_X,0x484b7,visit.rectifierRateOffset);
     for(unsigned ch=0;ch<2;++ch){put(MemArea_X,0x1035+ch,legacyHistory.history[ch][0]);put(MemArea_Y,0x1035+ch,legacyHistory.history[ch][1]);}
     node(0x56c52,{});TReg24 restored;dsp.readReg(Reg_M6,restored);if(restored.var!=0xffffff)throw std::runtime_error("legacy modulo restore");
     for(unsigned ch=0;ch<2;++ch){legacyHistory.history[ch][0]=get(MemArea_X,0x1035+ch);legacyHistory.history[ch][1]=get(MemArea_Y,0x1035+ch);for(unsigned i=0;i<2;++i){check("graph legacy history",legacyHistory.history[ch][i],graph.legacyHistory().history[ch][i],test,i);++graphStates;}}
    }else{
     bool active;
     if(selector==12)active=wideGate(visit.commonDrive,innerHistory,test);
     else active=gate(visit.commonDrive,innerHistory,visit.reload,test);
     if(active){put(MemArea_X,0x75000,visit.commonDrive);put(MemArea_X,0x1fa8,visit.controlOffset);put(MemArea_Y,0x17,visit.controlCoordinate);constexpr std::array<unsigned,6> records{{0x5bca7,0x5bcb3,0x5bcb6,0x5bcb9,0x5bcbc,0x5bcbf}};node(0x5bccf,{0x75000,records[selector-12]});for(unsigned ch=0;ch<2;++ch)node(selector==12?0x5bd94:selector<=14?0x5bd34:0x5be0c,{0x72000+ch*512,0x72000+ch*512});}
     check("graph inner history",innerHistory,graph.innerHistory(),test,0);++graphStates;
    }
    if(gate(visit.highcut,highcutCountdown,visit.reload,test)){
     const auto coeff=*visit.highcutCoefficients;unsigned at=0x38;for(auto value:{coeff.b0,coeff.b1,coeff.b2,coeff.f1,coeff.f2})put(MemArea_Y,at++,value);
     for(unsigned ch=0;ch<2;++ch){node(0x596a1,{0x72000+ch*512,0x72000+ch*512,unsigned(highcutHistory[ch][0]),unsigned(highcutHistory[ch][1]),unsigned(highcutHistory[ch][2]),unsigned(highcutHistory[ch][3])});for(unsigned i=0;i<4;++i)highcutHistory[ch][i]=get(MemArea_X,0x70002+i);}
    }
    if(mix)for(unsigned ch=0;ch<2;++ch){node(0x5aff2,{0x73001,0x72000+ch*512,0x72400+ch*512,0x72000+ch*512,unsigned(wetHistory[ch])});wetHistory[ch]=get(MemArea_X,0x70004);}
    for(unsigned ch=0;ch<2;++ch){
     check("graph dry history",dryHistory[ch],graph.dryHistory()[ch].previousTarget,test,ch);check("graph wet history",wetHistory[ch],graph.wetHistory()[ch].previousTarget,test,ch);
     check("graph treble input",trebleHistory[ch][0],graph.trebleHistory()[ch].previousInput,test,ch);check("graph treble output",trebleHistory[ch][1],graph.trebleHistory()[ch].previousOutput,test,ch);
     const auto h=graph.highcutHistory()[ch];unsigned i=0;for(auto value:{h.input2,h.input1,h.output2,h.output1})check("graph highcut history",highcutHistory[ch][i++],value,test,ch);graphStates+=8;
     for(unsigned i=0;i<64;++i){check("graph audio",get(MemArea_X,0x72000+ch*512+i),expected[ch][i],test,i);++graphWords;}
    }
    check("graph treble countdown",trebleCountdown,graph.trebleCountdown(),test,0);check("graph highcut countdown",highcutCountdown,graph.highcutCountdown(),test,0);graphStates+=2;
   }
 }
 if(playback)std::cout<<"PASS modern MAIN56533 offset producer and ordinary playback control context maxError=0\n";
 if(waveStreamOnly)std::cout<<"PASS scoped Wave Shaper6 stream vectors=8192 maxError=0; only the129-word supplied sine-atlas epoch consumed\n";
 else if(legacyStreamOnly)std::cout<<"PASS scoped Digital/Rectifier stream5/7 vectors=16384 maxError=0; no mutable wave resources consumed\n";
 else if(streamOnly)std::cout<<"PASS scoped common stream selectors12..17 vectors=49152 maxError=0; no mutable wave resources consumed\n";
 std::cout<<"PASS common continuous graph audioWords="<<graphWords<<" stateWords="<<graphStates<<" producerWords="<<producerWords<<" maxError=0\n";
 if(!streamOnly)std::cout<<"PASS legacy selectors5–7 contexts=16384 audioWords="<<legacyWords<<" stateWords="<<legacyStates<<" controlWords="<<legacyControl<<" unavailableVectors="<<unavailable<<" maxError=0\n";
 std::cout<<"PASS additional common selectors12–17 contexts=32768 controlWords="<<controlWords<<" audioWords="<<audioWords<<" maxError=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

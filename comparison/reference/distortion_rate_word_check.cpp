#include "virion/ti2_distortion_rate_stream.hpp"
#include "virion/ti2_distortion_legacy_rate_stream.hpp"
#include "virion/ti2_distortion_legacy_part.hpp"
#include "virion/ti2_distortion_legacy_rate_resource.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::distortion_classic_word;
namespace r=virion::ti2::distortion_rate_word;
int main(int argc,char** argv){try{
 if(argc!=4&&argc!=5&&argc!=6)return 2;
 const bool modernMain=argc==5&&std::string(argv[4])=="--modern-main";
 const bool legacyMain=argc==6&&std::string(argv[4])=="--legacy-main";
 if(argc==5&&!modernMain)return 2;
 if(argc==6&&!legacyMain)return 2;
 std::optional<r::LegacyTables> legacyTables;
 if(legacyMain){std::ifstream file(argv[5],std::ios::binary);legacyTables=r::loadLegacyTables(file);if(!legacyTables)throw std::runtime_error("legacy bus resource");}
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){const auto x=memory.get(a,p);return x&0x800000?int(x)-0x1000000:int(x);};
 const auto wr=[&](EReg reg,unsigned x){dsp.writeReg(reg,TReg24(x));};
 const auto run=[&](unsigned entry){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);put(MemArea_X,0x70000,0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x71000&&steps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x71000)throw std::runtime_error("timeout");};
 std::ifstream f2(argv[2],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f2)),{});const auto resources=r::Resources::parse(bytes.data(),bytes.size());if(!resources)throw std::runtime_error("resource");
 std::ifstream cf(argv[3],std::ios::binary);std::vector<unsigned char> cb((std::istreambuf_iterator<char>(cf)),{});const auto controlResources=c::ControlResources::parse(cb.data(),cb.size());if(!controlResources)throw std::runtime_error("controls");
 std::mt19937 rng(710071);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
 const auto check=[&](const char* what,int actual,int expected,unsigned t,unsigned i){if(actual==expected)return;std::cerr<<"FAIL "<<what<<" t="<<t<<" i="<<i<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(what);};
 unsigned audio=0,state=0,controls=0;
 for(unsigned test=0;test<4096;++test){
  const unsigned s=8+test%4;const std::array<int,4> owners{{0x345400,0x45404,0x4540c,0x45414}};
  c::RawControls raw{word(),int(rng()&0x7fffff)};if(test<512)raw={0x200000,int(test/4*65536)};
  const int rateScale=(test/4)%2?0x400000:0x459999,rateOffset=test%3?0:0x10e76;
  const auto control=r::legacyControls(*resources,s,raw,rateScale,rateOffset);if(!control){std::cerr<<"native controls t="<<test<<" s="<<s<<" y="<<raw.y34<<"\n";throw std::runtime_error("native controls");}
  r::LegacyHistory history{};for(auto& row:history)for(auto& v:row)v=word();
  std::array<std::array<int,64>,2> expected{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<66;++i){const int v=test%23?word():0;if(i<64)expected[ch][i]=v;put(MemArea_X,0x72000+512*ch+i,v);}
  for(unsigned ch=0;ch<2;++ch){put(MemArea_X,0x1035+ch,history[ch][0]);put(MemArea_Y,0x1035+ch,history[ch][1]);}
  if(!r::processLegacy(*resources,s,raw,rateScale,rateOffset,history,expected))throw std::runtime_error("native process");
  put(MemArea_X,0,0x1000);put(MemArea_Y,0,0x1000);put(MemArea_X,0x1033,owners[s-8]);put(MemArea_X,0x1034,raw.x34);put(MemArea_Y,0x1034,raw.y34);put(MemArea_X,0x1f00,0x72000);put(MemArea_X,0x1f01,0x72200);put(MemArea_Y,0x4856e,32);put(MemArea_Y,0x4856c,64);put(MemArea_X,0x484b5,rateScale);put(MemArea_X,0x484b7,rateOffset);
  run(0x56c52);if(s==9){TReg24 v;dsp.readReg(Reg_X1,v);check("rate increment",v.var,control->scale,test,0);}
  if(s!=8)check("gain",get(MemArea_X,0xb33),control->gain,test,0);++controls;
  for(unsigned ch=0;ch<2;++ch){for(unsigned i=0;i<64;++i){check("audio",get(MemArea_X,0x72000+512*ch+i),expected[ch][i],test,i);++audio;}check("stateX",get(MemArea_X,0x1035+ch),history[ch][0],test,ch);check("stateY",get(MemArea_Y,0x1035+ch),history[ch][1],test,ch);state+=2;}
 }

 unsigned modernAudio=0,modernState=0;
 const auto node=[&](unsigned entry,const std::vector<int>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,args[i]);put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x71000&&steps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x71000)throw std::runtime_error("node timeout");};
 const int mainUnity=get(MemArea_X,0x1f04),mainReload=get(MemArea_X,0x1fa7),
     mainTableOffset=get(MemArea_Y,0x16),mainBitUnity=get(MemArea_Y,0x17),mainHigh=get(MemArea_X,0x1e72);
 for(unsigned test=0;test<4096;++test){
  r::ModernControls controls{int(rng()&0x7fffff),int(rng()&0x7fffff)};
  if(test%7==0)controls.increment=0;if(test%11==0)controls.gain=0x7fffff;
  r::RateState state{word(),word(),word()};
  std::array<int,64> input{},output{};for(unsigned i=0;i<66;++i){const auto v=test%23?word():0;put(MemArea_X,0x72000+i,v);if(i<64)input[i]=v;}
  put(MemArea_X,0x74000,controls.increment);put(MemArea_X,0x74001,controls.gain);put(MemArea_Y,0x24,63);put(MemArea_Y,0x27,0);
  node(0x5c17b,{0x74000,0x74001,0x72000,0x72200,state.phase,state.current,state.previous});
  if(!r::processRate(controls,state,input,output))throw std::runtime_error("rate process");
  for(unsigned i=0;i<64;++i){check("modern rate audio",get(MemArea_X,0x72200+i),output[i],test,i);++modernAudio;}
  check("modern rate phase",get(MemArea_X,0x70004),state.phase,test,0);check("modern rate current",get(MemArea_X,0x70005),state.current,test,0);check("modern rate previous",get(MemArea_X,0x70006),state.previous,test,0);modernState+=3;
 }
 for(unsigned test=0;test<4096;++test){
  r::ModernControls controls{int(rng()&0x7fffff),int(rng()&0x7fffff)};const int limit=test%2?0xc0000:0x7fffff,unity=0x7fffff;
  std::array<int,64> input{};for(unsigned i=0;i<66;++i){const auto v=test%23?word():0;put(MemArea_X,0x72000+i,v);if(i<64)input[i]=v;}
  put(MemArea_X,0x74000,controls.increment);put(MemArea_X,0x74001,controls.gain);put(MemArea_X,0x1fa8,limit);put(MemArea_Y,0x17,unity);put(MemArea_Y,0x24,63);put(MemArea_Y,0x27,0);
  node(0x5c128,{0x74000,0x74001,0x72000,0x72200});
  for(unsigned i=0;i<64;++i){const auto out=r::processBit(*controlResources,controls,limit,unity,input[i]);if(!out)throw std::runtime_error("bit process");check("modern bit audio",get(MemArea_X,0x72200+i),*out,test,i);++modernAudio;}
 }

 unsigned producerWords=0;
 for(unsigned test=0;test<32768;++test){
  const unsigned sel=18+test%2;const int drive=test<16384?int(rng()&0x7fffff):0x7f0000+int(test&0xffff),smooth=test<16384?int(rng()&0x7fffff):0x7f0000+int((test*3)&0xffff),offset=1,rate=controlResources->firstOrder.rateWords[(test/2)%2],high=-1241210;
  const auto produced=r::modernControls(*resources,*controlResources,sel,drive,smooth,offset,rate,high,0x7fffff);if(!produced)throw std::runtime_error("modern controls");
  put(MemArea_Y,0x16,offset);put(MemArea_Y,0x43,rate);put(MemArea_Y,0x17,0x7fffff);put(MemArea_X,0x74000,drive);put(MemArea_X,0x74001,smooth);
  if(sel==18){put(MemArea_X,0x74002,controlResources->highcutLow);put(MemArea_X,0x74003,high);node(0x5ba12,{0x74000,0x74002,0x74003,0x74004});node(0x59234,{0x74004,0x74005});}
  else node(0x5ba4c,{0x74000,0x5c10d,0x74005});
  node(0x5ba4c,{0x74001,0x590a0,0x74006});
  check("modern producer increment",get(MemArea_X,0x74005),produced->increment,test,0);check("modern producer gain",get(MemArea_X,0x74006),produced->gain,test,0);producerWords+=2;
 }

 std::array<r::Graph,6> graphs{};constexpr std::array<unsigned,6> selectors{{8,9,10,11,18,19}};
 for(unsigned i=0;i<6;++i)if(!graphs[i].construct(selectors[i]))return 2;
 std::array<r::ModernStream,2> streams{};
 for(unsigned i=0;i<2;++i)if(!streams[i].construct(18+i))return 2;
 std::array<r::LegacyStream,4> legacyStreams{};
 for(unsigned i=0;i<4;++i)if(!legacyStreams[i].construct(8+i))return 2;
 unsigned legacyStreamWords=0,legacyStreamStates=0;
 unsigned streamWords=0,streamStates=0;
 std::array<std::array<int,2>,6> dryHistory{},wetHistory{};for(auto& row:dryHistory)row.fill(-8388608);wetHistory=dryHistory;
 std::array<std::array<r::RateState,2>,6> rateHistory{};std::array<int,6> countdown{};c::CommonLegacyState actual;
 c::Resources primary;unsigned graphWords=0,graphStates=0;
 unsigned initialGraphWords=0,initialGraphStates=0,initialStreamWords=0,initialStreamStates=0,mainProducerWords=0;
 for(unsigned test=0;test<(legacyMain?10240u:modernMain?8192u:6144u);++test){
  if(test==6144){initialGraphWords=graphWords;initialGraphStates=graphStates;initialStreamWords=streamWords;initialStreamStates=streamStates;}
  const unsigned which=test<6144?test%6:legacyMain?(test-6144)%4:4+test%2,sel=selectors[which];auto& graph=graphs[which];
  r::GraphVisit visit;visit.mix=test%13==0?0x7fffff:test%17==0?0:word();visit.unity=0x7fffff;visit.legacySelector=sel<18?(test%7?8+(test/6)%4:0):0;visit.legacy={word(),int(rng()&0x7fffff)};visit.legacyRateScale=0x7fffff;visit.actualLegacyHistory=actual;visit.drive=test%11?0x400000:0;visit.reload=test%19?128:0;visit.bitLimit=0x7fffff;visit.bitUnity=0x7fffff;visit.produced=r::ModernControls{int(rng()&0x7fffff),int(rng()&0x7fffff)};
  if(test>=6144&&legacyMain){
   const unsigned rawDrive=(test/4)%128,rawMix=(test*13)%128;
   visit.unity=legacyTables->unity;visit.legacySelector=sel;
   c::LegacyPart receiver;if(!receiver.select(sel)||!receiver.drive(int(rawDrive*65536)))throw std::runtime_error("legacy MAIN receiver");
   visit.legacy=receiver.controls();visit.legacyRateScale=legacyTables->rateScale;visit.legacyRateOffset=legacyTables->rateOffset;
   visit.mix=rawMix==127?0x7fffff:int(rawMix*65536);
  }
  if(test>=6144&&modernMain){
   const auto expanded=[](unsigned raw){return raw==127?0x7fffff:int(raw*65536);};
   visit.unity=mainUnity;visit.reload=mainReload;visit.bitUnity=mainBitUnity;visit.tableOffset=mainTableOffset;
   visit.rate=controlResources->firstOrder.rateWords[1];visit.cutoffHigh=mainHigh;
   visit.drive=int((test/2)%128)*65536;visit.smoothing=expanded(((test/256)*17+(test/2)*29)%128);visit.mix=expanded((test*13)%128);
   node(0x5b8ab,{0x56521,0x1fa8});visit.bitLimit=get(MemArea_X,0x1fa8);
   check("modern MAIN offset",visit.bitLimit,get(MemArea_X,0x56521),test,0);
   visit.produced=r::modernControls(*resources,*controlResources,sel,visit.drive,visit.smoothing,visit.tableOffset,visit.rate,visit.cutoffHigh,visit.bitUnity);
   if(!visit.produced)throw std::runtime_error("modern MAIN native controls");
   put(MemArea_Y,0x16,visit.tableOffset);put(MemArea_Y,0x43,visit.rate);put(MemArea_Y,0x17,visit.bitUnity);put(MemArea_X,0x74000,visit.drive);put(MemArea_X,0x74001,visit.smoothing);
   if(sel==18){put(MemArea_X,0x74002,controlResources->highcutLow);put(MemArea_X,0x74003,visit.cutoffHigh);node(0x5ba12,{0x74000,0x74002,0x74003,0x74004});node(0x59234,{0x74004,0x74005});}
   else node(0x5ba4c,{0x74000,0x5c10d,0x74005});
   node(0x5ba4c,{0x74001,0x590a0,0x74006});
   check("modern MAIN increment",get(MemArea_X,0x74005),visit.produced->increment,test,0);
   check("modern MAIN smoothing",get(MemArea_X,0x74006),visit.produced->gain,test,0);mainProducerWords+=2;
  }
  std::array<std::array<int,64>,2> expected{};
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<66;++i){const int v=test%23?word():0;put(MemArea_X,0x72000+512*ch+i,v);if(i<64)expected[ch][i]=v;}
  const auto streamInput=expected;
  if(!graph.process(*resources,*controlResources,primary,nullptr,visit,expected))throw std::runtime_error("native complete graph");
  if(sel>=18){
   auto& stream=streams[sel-18];if(!stream.begin(visit))throw std::runtime_error("native stream begin");
   for(unsigned i=0;i<64;++i){const auto output=stream.step(*controlResources,{streamInput[0][i],streamInput[1][i]});if(!output)throw std::runtime_error("native stream step");for(unsigned ch=0;ch<2;++ch){check("stream graph output",(*output)[ch],expected[ch][i],test,i);++streamWords;}}
   check("stream countdown",stream.countdown(),graph.countdown(),test,0);++streamStates;
   for(unsigned ch=0;ch<2;++ch){check("stream dry history",stream.dryHistory()[ch].previousTarget,graph.dryHistory()[ch].previousTarget,test,ch);check("stream wet history",stream.wetHistory()[ch].previousTarget,graph.wetHistory()[ch].previousTarget,test,ch);const auto a=stream.rateHistory()[ch],b=graph.rateHistory()[ch];check("stream rate phase",a.phase,b.phase,test,ch);check("stream rate current",a.current,b.current,test,ch);check("stream rate previous",a.previous,b.previous,test,ch);streamStates+=5;}
  }else {
   auto& stream=legacyStreams[which];if(!stream.begin(*resources,visit))throw std::runtime_error("legacy stream begin");
   for(unsigned i=0;i<64;++i){const auto output=stream.step({streamInput[0][i],streamInput[1][i]});if(!output)throw std::runtime_error("legacy stream step");for(unsigned ch=0;ch<2;++ch){check("legacy stream output",(*output)[ch],expected[ch][i],test,i);++legacyStreamWords;}}
   for(unsigned ch=0;ch<2;++ch){check("legacy stream dry",stream.dryHistory()[ch].previousTarget,graph.dryHistory()[ch].previousTarget,test,ch);check("legacy stream wet",stream.wetHistory()[ch].previousTarget,graph.wetHistory()[ch].previousTarget,test,ch);for(unsigned field=0;field<2;++field)check("legacy stream PART",stream.legacyHistory()->history[ch][field],graph.legacyHistory()->history[ch][field],test,ch);legacyStreamStates+=4;}
  }
  put(MemArea_Y,0x22,64);put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);put(MemArea_Y,0x24,63);put(MemArea_Y,0x20,6);
  const bool mixed=visit.mix<0x7ffff0;
  if(mixed){put(MemArea_X,0x74100,visit.mix);put(MemArea_X,0x74101,visit.unity);node(0x5bbcc,{0x74100,0x74101,0x73000,0x73001});for(unsigned ch=0;ch<2;++ch){node(0x5af5f,{0x73000,int(0x72000+512*ch),int(0x72400+512*ch),dryHistory[which][ch]});dryHistory[which][ch]=get(MemArea_X,0x70003);}}
  if(sel<18){
   for(unsigned ch=0;ch<2;++ch){put(MemArea_X,0x1035+ch,actual.history[ch][0]);put(MemArea_Y,0x1035+ch,actual.history[ch][1]);}
   constexpr std::array<int,4> owners{{0x345400,0x45404,0x4540c,0x45414}};
   put(MemArea_X,0,0x1000);put(MemArea_Y,0,0x1000);put(MemArea_X,0x1033,visit.legacySelector?owners[visit.legacySelector-8]:0);put(MemArea_X,0x1034,visit.legacy.x34);put(MemArea_Y,0x1034,visit.legacy.y34);put(MemArea_X,0x1f00,0x72000);put(MemArea_X,0x1f01,0x72200);put(MemArea_Y,0x4856e,32);put(MemArea_Y,0x4856c,64);put(MemArea_X,0x484b5,visit.legacyRateScale);put(MemArea_X,0x484b7,visit.legacyRateOffset);run(0x56c52);
   for(unsigned ch=0;ch<2;++ch){actual.history[ch][0]=get(MemArea_X,0x1035+ch);actual.history[ch][1]=get(MemArea_Y,0x1035+ch);check("graph shared PART X",actual.history[ch][0],graph.legacyHistory()->history[ch][0],test,ch);check("graph shared PART Y",actual.history[ch][1],graph.legacyHistory()->history[ch][1],test,ch);graphStates+=2;}
  }else {
   put(MemArea_X,0x74000,visit.drive);put(MemArea_X,0x1fa7,visit.reload);
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   const std::array<int,7> args{{0x74000,countdown[which],4,0x71000,0,0,0x71001}};for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,args[i]);wr(Reg_R3,0x70000);dsp.setPC(0x54e29);unsigned steps=0;while(dsp.getPC().var!=0x71000&&dsp.getPC().var!=0x71001&&steps++<100)dsp.execInterpreter();countdown[which]=visit.drive?visit.reload:std::max(0,countdown[which]-64);check("graph cooldown",get(MemArea_X,0x70001),countdown[which],test,0);check("native cooldown",graph.countdown(),countdown[which],test,0);++graphStates;
   if(std::int64_t(visit.drive)+countdown[which]!=0){
    put(MemArea_X,0x74000,visit.produced->increment);put(MemArea_X,0x74001,visit.produced->gain);put(MemArea_X,0x1fa8,visit.bitLimit);put(MemArea_Y,0x17,visit.bitUnity);
    for(unsigned ch=0;ch<2;++ch){const int address=int(0x72000+512*ch);if(sel==18){auto& history=rateHistory[which][ch];node(0x5c17b,{0x74000,0x74001,address,address,history.phase,history.current,history.previous});history={get(MemArea_X,0x70004),get(MemArea_X,0x70005),get(MemArea_X,0x70006)};const auto& native=graph.rateHistory()[ch];check("graph rate phase",history.phase,native.phase,test,ch);check("graph rate current",history.current,native.current,test,ch);check("graph rate previous",history.previous,native.previous,test,ch);graphStates+=3;}else node(0x5c128,{0x74000,0x74001,address,address});}
   }
  }
  if(mixed)for(unsigned ch=0;ch<2;++ch){node(0x5aff2,{0x73001,int(0x72000+512*ch),int(0x72400+512*ch),int(0x72000+512*ch),wetHistory[which][ch]});wetHistory[which][ch]=get(MemArea_X,0x70004);}
  for(unsigned ch=0;ch<2;++ch){check("graph dry history",dryHistory[which][ch],graph.dryHistory()[ch].previousTarget,test,ch);check("graph wet history",wetHistory[which][ch],graph.wetHistory()[ch].previousTarget,test,ch);graphStates+=2;for(unsigned i=0;i<64;++i){check("graph audio",get(MemArea_X,0x72000+512*ch+i),expected[ch][i],test,i);++graphWords;}}
 }
 if(modernMain){
  std::cout<<"PASS modern MAIN appendedVectors=2048 audioWords="<<graphWords-initialGraphWords<<" graphStateWords="<<graphStates-initialGraphStates<<" streamStateWords="<<streamStates-initialStreamStates<<" producerWords="<<mainProducerWords<<" maxError=0\n";
  graphWords=initialGraphWords;graphStates=initialGraphStates;streamWords=initialStreamWords;streamStates=initialStreamStates;
 }
 if(legacyMain){
  std::cout<<"PASS legacy MAIN appendedVectors=4096 audioWords="<<graphWords-initialGraphWords<<" graphStateWords="<<graphStates-initialGraphStates<<" rateScale="<<legacyTables->rateScale<<" rateOffset="<<legacyTables->rateOffset<<" maxError=0\n";
  graphWords=initialGraphWords;graphStates=initialGraphStates;
 }
 std::cout<<"PASS completeGraphAudioWords="<<graphWords<<" completeGraphStateWords="<<graphStates<<"\n";
 std::cout<<"PASS modern stream retainedVectors=2048 audioWords="<<streamWords<<" stateWords="<<streamStates<<" maxError=0\n";
 std::cout<<"PASS legacy stream retainedVectors="<<(legacyMain?8192:4096)<<" audioWords="<<legacyStreamWords<<" stateWords="<<legacyStreamStates<<" maxError=0\n";
 std::cout<<"PASS modernProducerWords="<<producerWords<<"\n";
 std::cout<<"PASS modernAudioWords="<<modernAudio<<" modernStateWords="<<modernState<<"\n";
 std::cout<<"PASS original56C52 contexts=4096 audioWords="<<audio<<" stateWords="<<state<<" controlWords="<<controls<<" maxError=0\n";
 // Separate receiver cohort, after the unchanged audio/RNG recipe. The actual
 // no-program PART context avoids executing a guessed rebuild or supervisor.
 const auto receive=[&](unsigned entry){
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,int(entry));dsp.setPC(0x1ef0);unsigned steps=0;
  while(dsp.getPC().var!=0x1ef2&&steps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ef2)throw std::runtime_error("receiver timeout");
 };
 put(MemArea_X,0x1126,0);put(MemArea_X,0x54132,0);put(MemArea_X,0x54133,0);put(MemArea_X,0x27,0);
 for(unsigned field:{0x28u,0x29u,0x2au}){put(MemArea_X,0x1000+field,0x400000);put(MemArea_Y,0x1000+field,0x400000);}put(MemArea_X,0x102e,0);
 c::LegacyPart part;unsigned receiverWords=0;
 const std::array<int,12> records{{0,0x1453e4,0x1453e8,0x1453ec,0x1453f0,0x3453f4,0x7453f8,0x453fc,0x345400,0x45404,0x4540c,0x45414}};
 for(unsigned test=0;test<4096;++test){
  const unsigned selected=(test/3)%26;
  c::CommonLegacyState injected;for(auto& row:injected.history)for(auto& value:row)value=word();if(!part.publish(injected))throw std::runtime_error("PART injection");
  put(MemArea_X,0x1033,records[part.selected()]);for(unsigned ch=0;ch<2;++ch){put(MemArea_X,0x1035+ch,injected.history[ch][0]);put(MemArea_Y,0x1035+ch,injected.history[ch][1]);}
  put(MemArea_X,0x1034,part.controls().x34);wr(Reg_Y0,selected*65536);receive(0x50751);
  if(!part.select(selected))throw std::runtime_error("PART select");check("receiver X33",get(MemArea_X,0x1033),records[part.selected()],test,0);check("receiver X34",get(MemArea_X,0x1034),part.controls().x34,test,0);
  for(unsigned ch=0;ch<2;++ch){check("receiver X history",get(MemArea_X,0x1035+ch),part.history().history[ch][0],test,ch);check("receiver Y history",get(MemArea_Y,0x1035+ch),part.history().history[ch][1],test,ch);}
  const int drive=test<128?int(test*65536):int(rng()&0x7fffff);wr(Reg_Y0,unsigned(drive));receive(0x50766);
  if(!part.drive(drive))throw std::runtime_error("PART drive");check("receiver Y34",get(MemArea_Y,0x1034),part.controls().y34,test,0);check("receiver modern drive",get(MemArea_X,0x566a0),drive,test,0);receiverWords+=8;
 }
 std::cout<<"PASS legacy PART receiver contexts=4096 controlHistoryWords="<<receiverWords<<" maxError=0; no-program receiver context, full rebuild/supervisor excluded\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}

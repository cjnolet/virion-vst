#include "virion/ti2_filterbank_varislope.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <vector>
using namespace dsp56k;namespace v=virion::ti2_filterbank::varislope;
struct Node {unsigned address=0,descriptor=0;std::vector<unsigned> args;std::array<int,4> history{};int gate=0;};
int main(int argc,char** argv){try{
 if(argc!=6&&argc!=7)return 2;const auto model=unsigned(std::stoul(argv[4])),contexts=unsigned(std::stoul(argv[5]));
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,value;while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!seed.eof())return 2;
 std::ifstream data(argv[3],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(data)),{});const auto loaded=v::Resources::parse(bytes.data(),bytes.size());if(!loaded)throw std::runtime_error("resource");const auto& resources=*loaded;
 std::vector<int> rates;if(argc==7){std::ifstream f(argv[6]);int w;while(f>>w)rates.push_back(w);if(!f.eof()||rates.empty())return 2;}
 std::ifstream plan(argv[2]);std::vector<Node> nodes;std::string line;while(std::getline(plan,line)){Node n;unsigned count;std::istringstream fields(line);fields>>std::hex>>n.address>>n.descriptor>>count;while(fields>>std::hex>>value)n.args.push_back(value);if(n.args.size()!=count)return 2;nodes.push_back(n);}
 const auto put=[&](EMemArea a,unsigned p,int w){memory.set(a,p,unsigned(w)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};
 const auto wr=[&](EReg r,unsigned w){dsp.writeReg(r,TReg24(w&0xffffff));};
 std::uint64_t checks=0,audioChecks=0,controlChecks=0,constructorChecks=0,numeratorChecks=0;unsigned test=0,currentNode=0;
 const auto check=[&](const char* label,int a,int b){if(a!=b){std::cerr<<label<<" model="<<model<<" test="<<test<<" node="<<std::hex<<currentNode<<std::dec<<" original="<<a<<" native="<<b<<'\n';throw std::runtime_error(label);}++checks;};
 const auto run=[&](unsigned entry,const std::vector<unsigned>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x71000&&dsp.getPC().var!=0x71001&&steps++<100000)dsp.execInterpreter();if(dsp.getPC().var!=0x71000&&dsp.getPC().var!=0x71001)throw std::runtime_error("helper timeout");return unsigned(dsp.getPC().var);};
 std::mt19937 constructorRng(790080+model);
 for(unsigned caseIndex=0;caseIndex<2048;++caseIndex)for(unsigned descriptor:{0x5b9bbu,0x5ab6cu,0x5ac3cu,0x5ba46u,0x5969bu,0x54e23u,0x54e84u}){
  currentNode=descriptor;const unsigned count=descriptor==0x5b9bb?4:descriptor==0x5ab6c?5:descriptor==0x5ac3c?7:descriptor==0x5ba46?3:2;
  std::vector<unsigned> args(count);for(auto& w:args)w=constructorRng()&0xffffff;std::vector<int> expected;
  if(descriptor==0x5ac3c)for(unsigned i:{0u,1u,2u,3u,5u,6u,4u})expected.push_back(int(dsp_lab::sign_extend(args[i],24)));
  else if(descriptor==0x5ba46)for(unsigned i:{1u,0u,2u})expected.push_back(int(dsp_lab::sign_extend(args[i],24)));
  else if(descriptor==0x5969b){for(auto w:args)expected.push_back(int(dsp_lab::sign_extend(w,24)));for(unsigned i=0;i<4;++i)expected.push_back(0);}
  else if(descriptor==0x54e23||descriptor==0x54e84){expected.push_back(int(dsp_lab::sign_extend(args[0],24)));if(descriptor==0x54e23)expected.push_back(0);expected.push_back(0);}
  else for(auto w:args)expected.push_back(int(dsp_lab::sign_extend(w,24)));
  for(unsigned i=0;i<32;++i)put(MemArea_X,0x70000+i,0x3174);for(unsigned i=0;i<count;++i)put(MemArea_X,0x72000+i,int(args[i]));put(MemArea_X,0x54dba,0x65000);put(MemArea_X,0x54dbb,0x65000);put(MemArea_X,0x54dbc,0x66000);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_R3,0x70000);wr(Reg_R4,0x72000);put(MemArea_P,0x1ff00,0x0bf080);put(MemArea_P,0x1ff01,int(memory.get(MemArea_P,descriptor+1)));dsp.setPC(0x1ff00);unsigned steps=0;while(dsp.getPC().var!=0x1ff02&&steps++<1000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ff02)throw std::runtime_error("constructor timeout");
  for(unsigned i=0;i<32;++i){check("constructor footprint",get(MemArea_X,0x70000+i),i<expected.size()?expected[i]:0x3174);++constructorChecks;}TReg24 r3,r4;dsp.readReg(Reg_R3,r3);dsp.readReg(Reg_R4,r4);check("constructor R3",int(r3.var),int(0x70000+expected.size()));check("constructor R4",int(r4.var),int(0x72000+count));
 }
 for(test=0;test<65536;++test){currentNode=0x5966e;std::array<int,3> weights;for(auto& w:weights)w=int(constructorRng()&0xffffff)-8388608;const int f1=int(constructorRng()&0xffffff)-8388608,f2=int(constructorRng()&0xffffff)-8388608;put(MemArea_Y,0x3b,f1);put(MemArea_Y,0x3c,f2);for(unsigned i=0;i<3;++i)put(MemArea_X,0x73000+i,weights[i]);const auto c=virion::ti2_filterbank::xfadeNumerator(weights,f1,f2);if(!c)throw std::runtime_error("numerator rejected");run(0x59674,{0x73000,0x73001,0x73002});const std::array<int,3> expected{{c->b0,c->b1,c->b2}};for(unsigned i=0;i<3;++i){check("full56 numerator",get(MemArea_Y,0x38+i),expected[i]);++numeratorChecks;}}
 std::mt19937 rng(790079+model);v::Graph graph;if(!graph.construct(model))return 2;
 for(test=0;test<contexts;++test){
  const auto coordinate=[&](unsigned axis){if(test<128)return int(((test*(axis*2+1)+axis*17)%128)*65536);if(test<256)return int((test%8<3?0:test%8<6?0x7fffff:0x400000));if(test<131328)return int((test<65792?0x3f0000:0x7f0000)+((test-256)*(axis*2+1)%65536));return int(rng()&0x7fffff);};
  virion::ti2_filterbank::StoredControls raw{int(model*65536),coordinate(0),coordinate(1),coordinate(2),coordinate(3),coordinate(4),coordinate(5)};
  if(test>=128&&test<256)raw.shapeLeft=test%8<3?0:test%8<6?0x7fffff:0x400000;
  for(unsigned i=0;i<7;++i){const std::array<int,7> words{{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope}};put(MemArea_X,0x56698+i,words[i]);}
  const int rate=rates.empty()?resources.denominator.rateWords[test%2]:rates[test%rates.size()];put(MemArea_Y,0x43,rate);
  const unsigned frames=test<512?std::array<unsigned,7>{{2,4,8,16,32,64,128}}[test%7]:64;v::Context context{get(MemArea_Y,0x16),test%9==0?0:test%9==1?64:test%9==2?128:220500};put(MemArea_X,0x1fa7,context.cooldownReloadX1FA7);put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x27,0);
  std::array<std::array<int,128>,2> audio{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){audio[ch][i]=test%19?int(rng()&0xffffff)-8388608:0;put(MemArea_X,0x74000+ch*0x1000+i,audio[ch][i]);}
  if(!graph.process(resources,context,raw,rate,audio,frames)){const auto c=v::controls(raw,resources);std::cerr<<"native reject test="<<test<<" resource="<<resources.valid()<<" Y16="<<context.tableOffsetY16<<" rate="<<rate<<" controls="<<bool(c);if(c){const auto low=v::weight(c->slope,false,resources);const auto nl=v::nonlinear(c->slope,raw.shapeRight,0x40000,resources);std::cerr<<" freq="<<c->frequency<<" slope="<<c->slope<<" low="<<bool(low)<<" nonlinear="<<bool(nl);if(nl){const auto d=virion::ti2_filterbank::denominator(c->frequency,nl->resonance,0,rate,resources.denominator);std::cerr<<" res="<<nl->resonance<<" f2="<<(d?d->f2:999999);const auto later=v::later(c->slope,raw.shapeRight,c->amount[0],resources);if(later){const auto lnl=v::nonlinear(later->slope,later->resonance,0x7fffff,resources);std::cerr<<" later="<<later->slope<<","<<later->resonance<<" lnl="<<bool(lnl);if(lnl){const auto ld=virion::ti2_filterbank::denominator(c->frequency,lnl->resonance,0,rate,resources.denominator);std::cerr<<" laterRes="<<lnl->resonance<<" laterF2="<<(ld?ld->f2:999999);}}}}std::cerr<<'\n';throw std::runtime_error("native graph rejected");}
  unsigned audioIndex=0,gateIndex=0;std::array<bool,3> executed{};
  for(unsigned index=0;index<nodes.size();++index){auto& n=nodes[index];currentNode=n.address;if(n.descriptor==0x454dbe)continue;
   auto args=n.args;std::optional<int> expected;std::optional<v::LaterControl> expectedLater;std::optional<v::NonlinearControl> expectedNonlinear;
   if(n.descriptor==0x54e23||n.descriptor==0x54e84){const auto amount=get(MemArea_X,args[0]);const auto target=args[1];bool jump=false;
    if(n.descriptor==0x54e23){v::Gate native{n.gate};const bool execute=v::advance(native,amount,context.cooldownReloadX1FA7,frames);const auto pc=run(memory.get(MemArea_P,n.descriptor),{args[0],unsigned(n.gate)&0xffffff,4,0x71000,0,0,0x71001});n.gate=get(MemArea_X,0x70001);check("gate counter",n.gate,native.remaining);check("gate decision",int(pc==0x71000),int(execute));check("retained gate",n.gate,graph.gates()[gateIndex++].remaining);jump=pc==0x71001;
    }else{const auto pc=run(memory.get(MemArea_P,n.descriptor),{args[0],4,0x71000,0,0,0x71001});jump=pc==0x71001;check("full gate",int(jump),int(amount>=0x7ffff0));}
    if(jump){unsigned destination=0;while(destination<nodes.size()&&nodes[destination].address!=target)++destination;if(destination==nodes.size())throw std::runtime_error("unresolved jump");index=destination-1;}continue;
   }
   if(n.descriptor==0x5969b){const unsigned stage=audioIndex/2,ch=audioIndex%2;args={args[0],args[1],unsigned(n.history[1])&0xffffff,unsigned(n.history[0])&0xffffff,unsigned(n.history[3])&0xffffff,unsigned(n.history[2])&0xffffff};run(0x596a1,args);n.history={get(MemArea_X,0x70003),get(MemArea_X,0x70002),get(MemArea_X,0x70005),get(MemArea_X,0x70004)};const auto& h=graph.histories()[stage][ch];check("history input1",n.history[0],h.input1);check("history input2",n.history[1],h.input2);check("history output1",n.history[2],h.output1);check("history output2",n.history[3],h.output2);executed[stage]=true;++audioIndex;continue;}
   if(n.descriptor==0x5ba46){const auto source=get(MemArea_X,args[1]);if(args[0]==0x5d891)expected=v::table(resources.pole,source);else if(args[0]==0x5d8a3)expected=v::table(resources.slope,source);else if(args[0]==0x5d8b5)expected=v::table(resources.stage[0],source);else if(args[0]==0x5d8b9)expected=v::table(resources.stage[1],source);else throw std::runtime_error("unknown table");std::swap(args[0],args[1]);}
   if(n.descriptor==0x5ab49)expected=v::slopeWord(get(MemArea_X,args[0]),get(MemArea_X,args[1]),resources);
   if(n.descriptor==0x5aba4||n.descriptor==0x5abd4)expected=v::weight(get(MemArea_X,args[0]),n.descriptor==0x5abd4,resources);
   if(n.descriptor==0x5ab6c)expectedLater=v::later(get(MemArea_X,args[0]),get(MemArea_X,args[1]),get(MemArea_X,args[2]),resources);
   if(n.descriptor==0x5ac3c){expectedNonlinear=v::nonlinear(get(MemArea_X,args[0]),get(MemArea_X,args[3]),int(args[4]),resources);args={args[0],args[1],args[2],args[3],args[5],args[6],args[4]};}
   if(n.descriptor==0x5b9bb)expected=v::rt::roundShiftEvenClampI64x2<24,24>({v::I(get(MemArea_X,args[2]))*v::unit+2*v::I(get(MemArea_X,args[0]))*get(MemArea_X,args[1]),0})[0];
   run(memory.get(MemArea_P,n.descriptor),args);
   if(expected){check("control",get(MemArea_X,args.back()),*expected);++controlChecks;}
   if(expectedLater){check("later slope",get(MemArea_X,args[3]),expectedLater->slope);check("later resonance",get(MemArea_X,args[4]),expectedLater->resonance);controlChecks+=2;}
   if(expectedNonlinear){check("nonlinear resonance",get(MemArea_X,args[4]),expectedNonlinear->resonance);check("nonlinear weight",get(MemArea_X,args[5]),expectedNonlinear->weight);controlChecks+=2;}
  }
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){check("audio",get(MemArea_X,0x74000+ch*0x1000+i),audio[ch][i]);++audioChecks;}
  unsigned retainedAudio=0,retainedGate=0;for(const auto& n:nodes){if(n.descriptor==0x5969b){currentNode=n.address;const auto& h=graph.histories()[retainedAudio/2][retainedAudio%2];check("retained input1",n.history[0],h.input1);check("retained input2",n.history[1],h.input2);check("retained output1",n.history[2],h.output1);check("retained output2",n.history[3],h.output2);++retainedAudio;}else if(n.descriptor==0x54e23){currentNode=n.address;check("retained unvisited gate",n.gate,graph.gates()[retainedGate++].remaining);}}
  for(unsigned i=0;i<3;++i)check("executed section",int(executed[i]),int(graph.executed()[i]));
  const auto& writes=graph.producedScratch();if(!writes)throw std::runtime_error("missing scratch writes");check("actual Y34 store",get(MemArea_Y,0x34),writes->shapeY34);const auto& row=writes->row;const std::array<int,5> words{{row.b0,row.b1,row.b2,row.f1,row.f2}};for(unsigned i=0;i<5;++i)check("final coefficients",get(MemArea_Y,0x38+i),words[i]);
 }
 std::cout<<"PASS VariSlope"<<model<<" contexts="<<contexts<<" checks="<<checks<<" audio="<<audioChecks<<" controls="<<controlChecks<<" constructors="<<constructorChecks<<" numerators="<<numeratorChecks<<" max_error=0\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

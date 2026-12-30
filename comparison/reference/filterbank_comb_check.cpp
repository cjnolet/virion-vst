#include "virion/ti2_filterbank_comb.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <random>
#include <vector>
#include <memory>
using namespace dsp56k;namespace r=virion::ti2_filterbank::comb;
struct Node{unsigned descriptor;std::vector<unsigned> args;};
int main(int argc,char**argv){try{
 if(argc!=4&&argc!=5)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 std::ifstream f(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});const auto resource=r::Resources::parse(bytes.data(),bytes.size());if(!resource)return 2;
 std::ifstream plan(argv[3]);std::vector<Node> nodes;std::string line;while(std::getline(plan,line)){std::istringstream s(line);Node n{};s>>std::hex>>n.descriptor;unsigned a;while(s>>std::hex>>a)n.args.push_back(a);nodes.push_back(n);}
 const auto put=[&](EMemArea a,unsigned at,int v){memory.set(a,at,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea a,unsigned at){return int(dsp_lab::sign_extend(memory.get(a,at),24));};
 const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};
 bool traceRing=false,outsideRing=false;unsigned traceFirst=0,traceCount=0;
 const auto run=[&](unsigned entry,const std::vector<unsigned>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,int(args[i]));put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x71000&&steps++<100000){if(traceRing){const auto pc=unsigned(dsp.getPC().var);const bool r5=pc==0x5c210||pc==0x5c211||pc==0x5c221||pc==0x5c222;const bool r6=pc==0x5c219||pc==0x5c21a||pc==0x5c227||pc==0x5c229||pc==0x5c241||pc==0x5c242||pc==0x5c247||pc==0x5c24a||pc==0x5c24d;
 if(r5||r6){TReg24 address;dsp.readReg(r5?Reg_R5:Reg_R6,address);if(unsigned(address.var)<traceFirst||unsigned(address.var)>=traceFirst+traceCount)outsideRing=true;}}dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("helper timeout");};
 struct Live{int y43,y45,y48;};std::vector<Live> live;if(argc==5){std::ifstream f(argv[4]);Live v;while(f>>v.y43>>v.y45>>v.y48)live.push_back(v);if(!f.eof()||live.empty())return 2;}
 std::mt19937 rng(630063);unsigned count=0;
 const auto check=[&](const char* name,int actual,int expected,unsigned test){if(actual!=expected){std::cerr<<name<<" test="<<test<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error("word mismatch");}++count;};
 for(unsigned test=0;test<655360;++test){virion::ti2_filterbank::StoredControls raw{4*65536,int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),0,0};
  if(test<128){raw.mix=int(test*65536);raw.frequency=int(test*65536);raw.resonance=int(test*65536);raw.shapeLeft=int(test*65536);}
  r::RateContext rate{resource->rateWords[test%2],1849688};
  if(test>=131072){const unsigned high=test-131072,axis=(high/65536)%4;std::array<int*,4> target{{&raw.mix,&raw.frequency,&raw.resonance,&raw.slope}};*target[axis]=int(0x7f0000+(high%65536));rate.y43=resource->rateWords[high/(65536*4)];}
  if(!live.empty()){const auto& actual=live[test%live.size()];rate={actual.y43,actual.y45};}const auto c=r::controls(*resource,raw,rate);if(!c)throw std::runtime_error("native controls rejected");
  put(MemArea_Y,0x43,rate.y43);put(MemArea_Y,0x45,rate.y45);unsigned i=0;for(auto v:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+i++,v);
  unsigned delays=0,mixes=0;
  for(const auto& n:nodes){if(n.descriptor==0x5c3d8)break;run(memory.get(MemArea_P,n.descriptor),n.args);
   if(n.descriptor==0x5b9f0)check("frequency",get(MemArea_X,n.args[2]),c->frequency,test);
   if(n.descriptor==0x5b812)check("spread",get(MemArea_X,n.args[3]),c->spread,test);
   if(n.descriptor==0x5925a)check("delay",get(MemArea_X,n.args[1]),delays++?c->rightDelay:c->leftDelay,test);
   if(n.descriptor==0x5b988)check("feedback",get(MemArea_X,n.args[2]),c->feedback,test);
   if(n.descriptor==0x5c3bb)check("capacity",get(MemArea_X,n.args[1]),c->capacity,test);
  }
  for(const auto& n:nodes)if(n.descriptor==0x5ba0c){run(memory.get(MemArea_P,n.descriptor),n.args);check("mix",get(MemArea_X,n.args[3]),mixes++?c->dry:c->wet,test);}
 }




 unsigned nullWords=0;
 for(unsigned test=0;test<1024;++test){const unsigned shift=std::array<unsigned,5>{{1,2,4,6,7}}[test%5],frames=1u<<shift;auto absent=std::make_unique<r::DelayOwner>();r::Reader reader{int(rng()&0x7fffff),int(rng()&0xffffffu)-8388608};const auto old=reader;const int target=256+int(rng()%0x7fff00);std::array<int,128> out{};
  if(!r::read(*absent,reader,target,frames,shift,out.data(),out.size()))throw std::runtime_error("null read");
  put(MemArea_X,0x78100,0);put(MemArea_X,0x78000,target);put(MemArea_Y,0x27,0);put(MemArea_Y,0x22,frames);run(0x5c1d3,{0x78100,0x78000,unsigned(old.previousDelay)&0xffffffu,0x74000,unsigned(old.previousOutput)&0xffffffu});
  for(unsigned i=0;i<frames;++i){check("null output",get(MemArea_X,0x74000+i),out[i],test);++nullWords;}check("null delay",get(MemArea_X,0x70002),reader.previousDelay,test);check("null history",get(MemArea_X,0x70004),reader.previousOutput,test);nullWords+=2;
 }
 unsigned constructorWords=0;
 for(unsigned test=0;test<4096;++test){const unsigned descriptor=std::array<unsigned,6>{{0x5c1cd,0x5c307,0x5c3d8,0x5b1de,0x5b281,0x5c3bb}}[test%6];
  const unsigned count=descriptor==0x5c1cd?3:descriptor==0x5b281?0:descriptor==0x5b1de?1:2;std::vector<unsigned> args;
  for(unsigned j=0;j<count;++j){args.push_back(rng()&0xffffffu);put(MemArea_X,0x70000+j,int(args.back()));}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);wr(Reg_R3,0x70100);wr(Reg_R4,0x70000);put(MemArea_Y,0x17,0x7fffff);
  put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,int(memory.get(MemArea_P,descriptor+1)));dsp.setPC(0x1ef0);unsigned cycles=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&cycles++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("constructor timeout");
  std::vector<unsigned> expected;if(descriptor==0x5c1cd)expected={args[1],args[0],0,args[2],0};else if(descriptor==0x5c3d8)expected={0,args[0],args[1]};else if(descriptor==0x5b1de)expected={args[0],0,0,0};else if(descriptor==0x5b281)expected={0x7fffff};else expected=args;
  for(unsigned j=0;j<expected.size();++j){check("constructor",get(MemArea_X,0x70100+j),int(dsp_lab::sign_extend(expected[j],24)),test);++constructorWords;}
  TReg24 actual;dsp.readReg(Reg_R3,actual);check("constructor R3",int(actual.var),int(0x70100+expected.size()),test);dsp.readReg(Reg_R4,actual);check("constructor R4",int(actual.var),int(0x70000+count),test);constructorWords+=2;
 }
 unsigned scheduleWords=0;
 for(unsigned scenario=0;scenario<1024;++scenario){r::ScheduleHistory history{};unsigned previous=0x7fffff;
  for(unsigned visit=0;visit<32;++visit){const unsigned base=1+rng()%7,total=1u<<base,minimum=rng()%(base+1);int input=256+int(rng()%0x7fff00);unsigned remaining=total,selected=base;
   do{auto target=input;const auto old=history;const auto before=selected;
    if(!r::schedule(history,target,remaining,total,base,minimum,previous,selected))throw std::runtime_error("native schedule");
    put(MemArea_Y,0x30,remaining);put(MemArea_Y,0x2e,total);put(MemArea_Y,0x31,previous);put(MemArea_Y,0x2d,base);put(MemArea_Y,0x49,minimum);put(MemArea_Y,0x2f,before);put(MemArea_Y,0x16,1);put(MemArea_X,0x78000,input);
    run(0x5b1e4,{0x78000,unsigned(old.target)&0xffffffu,unsigned(old.delta)&0xffffffu,unsigned(old.shift)&0xffffffu});
    check("scheduled target",get(MemArea_X,0x78000),target,scenario);check("schedule history",get(MemArea_X,0x70001),history.target,scenario);check("schedule delta",get(MemArea_X,0x70002),history.delta,scenario);check("schedule shift",get(MemArea_X,0x70003),history.shift,scenario);check("selected",get(MemArea_Y,0x2f),int(selected),scenario);scheduleWords+=5;
    if(selected==base)break;remaining-=1u<<selected;selected=base;
   }while(remaining);previous=remaining;
  }
 }
 unsigned delayWords=0,rejectedMemoryContexts=0;auto owner=std::make_unique<r::DelayOwner>();r::Reader reader{};
 constexpr unsigned descriptor=0x68000,first=0x80000,second=0x90000,buffer=0x74000,delayWord=0x78000;
 for(unsigned test=0;test<4096;++test){
  const unsigned count0=test&1?32766u:256u<<(test%6),count1=128u<<((test/6)%6);owner->first.count=count0;owner->first.position=rng()%count0;owner->second.count=count1;owner->second.position=rng()%count1;owner->secondPresent=bool(test&1);
  for(unsigned i=0;i<count0;++i){owner->first.words[i]=int(rng()&0xffffffu)-8388608;put(MemArea_X,first+i,owner->first.words[i]);}
  for(unsigned i=0;i<count1;++i){owner->second.words[i]=int(rng()&0xffffffu)-8388608;put(MemArea_X,second+i,owner->second.words[i]);}
  for(unsigned i=0;i<8;++i)put(MemArea_X,descriptor+i,0);
  put(MemArea_X,descriptor,first+owner->first.position);put(MemArea_X,descriptor+1,count0-1);put(MemArea_X,descriptor+2,first);put(MemArea_X,descriptor+3,count0);
  if(owner->secondPresent){put(MemArea_X,descriptor+4,second+owner->second.position);put(MemArea_X,descriptor+5,count1-1);put(MemArea_X,descriptor+6,second);put(MemArea_X,descriptor+7,count1);}
  put(MemArea_X,0x78100,descriptor);
  const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5],shift=std::array<unsigned,5>{{1,2,4,6,7}}[test%5];
  int target=256+int(rng()%((std::min(count0,count1)-4)*128));reader.previousDelay=test%3?target:std::max(256,target+int(rng()%4096)-2048);reader.previousOutput=int(rng()&0xffffffu)-8388608;
  if(test%7==0){target+=0x3f0000;reader.previousDelay=target;}
  if(test%17==0){target=0x7fffff;reader.previousDelay=target;}if(test%19==0)target=256;if(test%11==0)reader.previousDelay=0;
  const auto old=reader;std::array<int,128> output{};const bool readAccepted=r::read(*owner,reader,target,frames,shift,output.data(),output.size());
  put(MemArea_X,delayWord,target);put(MemArea_Y,0x21,shift+7);put(MemArea_Y,0x22,frames);put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,0);put(MemArea_X,0x1f48,0x7fffff);
  traceRing=!readAccepted;outsideRing=false;const auto oldDelay=old.previousDelay?old.previousDelay:target;const bool bank2=owner->secondPresent&&oldDelay>=0x3f8000;traceFirst=bank2?second:first;traceCount=bank2?count1:count0;
  run(0x5c1d3,{0x78100,delayWord,unsigned(old.previousDelay)&0xffffffu,buffer,unsigned(old.previousOutput)&0xffffffu});
  traceRing=false;if(!readAccepted){if(!outsideRing)throw std::runtime_error("overly narrow memory-context rejection");check("rejected delay preserved",reader.previousDelay,old.previousDelay,test);check("rejected output preserved",reader.previousOutput,old.previousOutput,test);++rejectedMemoryContexts;continue;}
  for(unsigned i=0;i<frames;++i){if(get(MemArea_X,buffer+i)!=output[i])std::cerr<<"delay context target="<<target<<" previous="<<old.previousDelay<<" history="<<old.previousOutput<<" count="<<count0<<" position="<<owner->first.position<<" second="<<owner->secondPresent<<" frames="<<frames<<" shift="<<shift<<" index="<<i<<"\n";check("delay output",get(MemArea_X,buffer+i),output[i],test);++delayWords;}
  check("delay previous",get(MemArea_X,0x70002),reader.previousDelay,test);check("delay history",get(MemArea_X,0x70004),reader.previousOutput,test);delayWords+=2;
  for(unsigned i=0;i<frames;++i){output[i]=int(rng()&0xffffffu)-8388608;put(MemArea_X,buffer+i,output[i]);}
  if(!r::write(*owner,output.data(),frames,output.size()))throw std::runtime_error("native delay write rejected");
  put(MemArea_Y,0x25,frames/2);run(0x5c30d,{0x78100,buffer});
  check("first cursor",get(MemArea_X,descriptor),int(first+owner->first.position),test);++delayWords;
  if(owner->secondPresent){check("second cursor",get(MemArea_X,descriptor+4),int(second+owner->second.position),test);++delayWords;}
  for(unsigned i=0;i<count0;++i){check("first ring",get(MemArea_X,first+i),owner->first.words[i],test);++delayWords;}
  if(owner->secondPresent)for(unsigned i=0;i<count1;++i){check("second ring",get(MemArea_X,second+i),owner->second.words[i],test);++delayWords;}
 }

 unsigned graphWords=0;auto graph=std::make_unique<r::Graph>();auto graphScratch=std::make_unique<r::Graph>();auto rings=std::make_unique<std::array<r::DelayOwner,2>>();
 std::vector<unsigned> states;
 const auto reg=[&](EReg rr){TReg24 v;dsp.readReg(rr,v);return unsigned(v.var);};
 for(unsigned scenario=0;scenario<8;++scenario){
  unsigned cursor=0x68000;states.clear();
  for(const auto& node:nodes){
   states.push_back(cursor);wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);
   for(unsigned j=0;j<node.args.size();++j){auto arg=node.args[j];if((scenario&1)&&arg==0x73000)arg=0x72000;if((scenario&2)&&arg==0x73200)arg=0x72200;put(MemArea_X,0x70000+j,int(arg));}wr(Reg_R3,cursor);wr(Reg_R4,0x70000);
   put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,int(memory.get(MemArea_P,node.descriptor+1)));dsp.setPC(0x1ef0);unsigned cycles=0;
   while(unsigned(dsp.getPC().var)!=0x1ef2&&cycles++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("graph constructor");cursor=reg(Reg_R3);put(MemArea_X,cursor++,0);
  }
  for(unsigned n=0;n<nodes.size();++n){const auto next=n+1<nodes.size()?memory.get(MemArea_P,nodes[n+1].descriptor):0x71000;put(MemArea_X,(n+1<states.size()?states[n+1]:cursor)-1,int(next));}
  unsigned alloc=0;
  for(unsigned n=0;n<nodes.size();++n)if(nodes[n].descriptor==0x5c3d8){
   auto& owner=(*rings)[alloc];owner={};owner.first.count=scenario&4?32766:8192;owner.first.position=31;owner.secondPresent=bool(scenario&4);owner.second.count=4096;owner.second.position=17;
   const unsigned first=0x80000+alloc*0x10000,second=first+0x8000,descriptor=0x69000+alloc*16;
   for(unsigned i=0;i<owner.first.count;++i){owner.first.words[i]=int(rng()&0xffffffu)-8388608;put(MemArea_X,first+i,owner.first.words[i]);}
   if(owner.secondPresent)for(unsigned i=0;i<owner.second.count;++i){owner.second.words[i]=int(rng()&0xffffffu)-8388608;put(MemArea_X,second+i,owner.second.words[i]);}
   for(unsigned i=0;i<8;++i)put(MemArea_X,descriptor+i,0);
   put(MemArea_X,descriptor,first+owner.first.position);put(MemArea_X,descriptor+1,owner.first.count-1);put(MemArea_X,descriptor+2,first);put(MemArea_X,descriptor+3,owner.first.count);
   if(owner.secondPresent){put(MemArea_X,descriptor+4,second+owner.second.position);put(MemArea_X,descriptor+5,owner.second.count-1);put(MemArea_X,descriptor+6,second);put(MemArea_X,descriptor+7,owner.second.count);}
   put(MemArea_X,states[n],descriptor);++alloc;
  }
  if(!graph->construct(*rings,{{bool(scenario&1),bool(scenario&2)}}))throw std::runtime_error("native graph construct");
  for(unsigned visit=0;visit<1024;++visit){const unsigned shift=std::array<unsigned,5>{{1,2,4,6,7}}[visit%5],frames=1u<<shift;unsigned minimum=std::min(shift,3u);
   virion::ti2_filterbank::StoredControls raw{4*65536,int(rng()&0x7fffff),int(rng()&0x7fffff),int(rng()&0x7fffff),0,0,int(rng()&0x7fffff)};
   if(visit<128){raw.mix=int(visit*65536);raw.frequency=int(visit*65536);raw.resonance=int(visit*65536);raw.slope=int(visit*65536);}if(visit%17<2)raw.mix=0;if(visit%23<2)raw.mix=0x7fffff;
   r::RateContext rate{resource->rateWords[(visit/64)%2],1849688};if(!live.empty()){const auto& actual=live[(visit+scenario)%live.size()];rate={actual.y43,actual.y45};minimum=std::min(shift,unsigned(actual.y48));}unsigned i=0;for(auto v:{raw.type,raw.mix,raw.frequency,raw.resonance,raw.shapeLeft,raw.shapeRight,raw.slope})put(MemArea_X,0x56698+i++,v);
   std::array<std::array<int,2>,128> input{},output{};for(unsigned i=0;i<frames;++i)for(unsigned channel=0;channel<2;++channel){input[i][channel]=visit%19?int(rng()&0xffffffu)-8388608:0;put(MemArea_X,(channel?0x72200:0x72000)+i,input[i][channel]);}
   if(!graph->process(*graphScratch,*resource,raw,rate,input.data(),output.data(),frames,shift,minimum))throw std::runtime_error("native full graph process");graph.swap(graphScratch);
   put(MemArea_Y,0x43,rate.y43);put(MemArea_Y,0x45,rate.y45);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,0x7fffff);put(MemArea_Y,0x27,0);put(MemArea_Y,0x2d,shift);put(MemArea_Y,0x2e,frames);put(MemArea_Y,0x2f,shift);put(MemArea_Y,0x49,minimum);
   for(unsigned j=0;j<7;++j)put(MemArea_Y,0x20+j,int(memory.get(MemArea_P,0x4f000+shift*8+j)));
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);wr(Reg_R3,states[0]);dsp.setPC(memory.get(MemArea_P,nodes[0].descriptor));unsigned cycles=0;
   while(unsigned(dsp.getPC().var)!=0x71000&&cycles++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x71000)throw std::runtime_error("full graph timeout");

   unsigned readerIndex=0,feedbackIndex=0,dryIndex=0,wetIndex=0;
   for(unsigned n=0;n<nodes.size();++n){const auto descriptor=nodes[n].descriptor;
    if(descriptor==0x5c1cd){if(get(MemArea_X,states[n]+2)!=graph->readers()[readerIndex].previousDelay)std::cerr<<"reader="<<readerIndex<<" rawfreq="<<raw.frequency<<" res="<<raw.resonance<<" shift="<<shift<<" nativeSched="<<graph->schedules()[0].target<<","<<graph->schedules()[0].delta<<","<<graph->schedules()[0].shift<<" originalSched="<<get(MemArea_X,states[12]+1)<<","<<get(MemArea_X,states[12]+2)<<","<<get(MemArea_X,states[12]+3)<<" nativeRemaining="<<graph->schedulerRemaining()<<" originalRemaining="<<get(MemArea_Y,0x30)<<" offset="<<get(MemArea_Y,0x27)<<"\n";check("graph reader delay",get(MemArea_X,states[n]+2),graph->readers()[readerIndex].previousDelay,visit);check("graph reader output",get(MemArea_X,states[n]+4),graph->readers()[readerIndex++].previousOutput,visit);graphWords+=2;}
    if(descriptor==0x5b1de){const auto& h=graph->schedules()[0];check("graph schedule target",get(MemArea_X,states[n]+1),h.target,visit);check("graph schedule delta",get(MemArea_X,states[n]+2),h.delta,visit);check("graph schedule shift",get(MemArea_X,states[n]+3),h.shift,visit);graphWords+=3;}
    if(descriptor==0x5af59){check("graph dry history",get(MemArea_X,states[n]+3),graph->dry()[dryIndex++].previousTarget,visit);++graphWords;}
    if(descriptor==0x5afec){const auto value=feedbackIndex<2?graph->feedback()[feedbackIndex++].previousTarget:graph->wet()[wetIndex++].previousTarget;check("graph gain history",get(MemArea_X,states[n]+4),value,visit);++graphWords;}
   }
   for(unsigned i=0;i<frames;++i)for(unsigned ch=0;ch<2;++ch){check("full graph output",get(MemArea_X,(ch?(scenario&2?0x72200:0x73200):(scenario&1?0x72000:0x73000))+i),output[i][ch],visit);++graphWords;}
   for(unsigned ch=0;ch<2;++ch){const auto& owner=graph->buffers()[ch];const auto descriptor=0x69000+ch*16,first=0x80000+ch*0x10000,second=first+0x8000;
    check("graph first cursor",get(MemArea_X,descriptor),int(first+owner.first.position),visit);++graphWords;
    for(unsigned i=0;i<owner.first.count;++i){check("graph first ring",get(MemArea_X,first+i),owner.first.words[i],visit);++graphWords;}
    if(owner.secondPresent){check("graph second cursor",get(MemArea_X,descriptor+4),int(second+owner.second.position),visit);++graphWords;for(unsigned i=0;i<owner.second.count;++i){check("graph second ring",get(MemArea_X,second+i),owner.second.words[i],visit);++graphWords;}}
   }
  }
 }
 std::cout<<"PASS control_cases=655360 words="<<count<<" null_words="<<nullWords<<" constructor_words="<<constructorWords<<" graph_words="<<graphWords<<" schedule_words="<<scheduleWords<<" delay_words="<<delayWords<<" rejected_missing_memory_context="<<rejectedMemoryContexts<<" max_word_error=0 seed=630063\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "virion/ti2_canonical_graph_nodes.hpp"
#include "virion/ti2_canonical_main_output_nodes.hpp"
#include "virion/ti2_canonical_main_raw511.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <string_view>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_graph_nodes;
int main(int argc,char**argv){try{
 namespace cm=virion::ti2::canonical_memory;namespace startup=virion::ti2::canonical_startup;
 if(argc!=2&&argc!=3)return 2;
 const std::string_view mode=argc==3?argv[2]:"";
 const bool work=mode=="--work-call", mainPrefix=mode=="--main-prefix";
 const bool mainOutput=mode=="--main-output-nodes";
 const bool analogBoost=mode=="--main-analog-boost";
 const bool raw511=mode=="--main-raw511";
 if(argc==3&&!work&&!mainPrefix&&!mainOutput&&!analogBoost&&!raw511)return 2;
 const unsigned continuation=work?0xf60:0xe85,stop=work?0x1ef2:0xe85;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);startup::Owner retained;if(retained.freshOsTirusAllocation()!=startup::Status::applied)return 2;
 {std::ifstream f(argv[1]);unsigned area,at,value;std::vector<cm::Seed> seeds;while(f>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,int(dsp_lab::sign_extend(value,24))});}if(!f.eof()||retained.load(seeds.data(),seeds.size())!=startup::Status::applied)return 2;}
 const auto nativeArea=[](EMemArea area){return area==MemArea_X?cm::Area::x:area==MemArea_Y?cm::Area::y:cm::Area::p;};
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> j;if(!j.stage(*cm::Owner::key(nativeArea(area),at),value)||retained.publish(j)!=startup::Status::applied)throw std::runtime_error("fixture publication");};const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};const auto reg=[&](EReg reg){TReg24 value;dsp.readReg(reg,value);return unsigned(value.var);};
 auto journal=std::make_unique<virion::ti2::wave_cache::Writes>();std::mt19937 random(0x9854c2a);const auto word=[&](){return int(dsp_lab::sign_extend(random()&0xffffffu,24));};std::uint64_t checks=0,scenarios=0;
 unsigned bypasses=0;
 const std::array<unsigned,6> prefixNodes{{0x5cfba,0x5b8ab,0x54e0b,0x5cc0e,0x5cbd5,0x5cb83}};
 const std::array<unsigned,3> outputNodes{{0x594a8,0x59525,0x5af5f}};
 const std::array<unsigned,2> analogNodes{{0x5ba12,0x57c8d}};
 const std::array<unsigned,6> raw511Nodes{{0x5c3de,0x5c34a,0x5c273,0x5c3de,0x5c34a,0x5c273}};
 const std::array<unsigned,4> gainNodes{{0x5ee65,0x5af96,0x5afc4,0x5aff2}};
 unsigned alignedCalls=0,linkedCalls=0,activeReaders=0,mirroredReaders=0,nonzeroReaderWords=0;
 std::array<unsigned,3> stackPeaks{};
 const bool mainNodes=mainOutput||analogBoost||raw511;
 const unsigned cases=mainPrefix?32u:mainNodes?96u:256u;
 for(unsigned test=0;test<cases;++test){
  constexpr unsigned record=0x70000,coefficient=0x71000,sourceA=0x72000,sourceB=0x73000,target=0x74000;
  for(unsigned at=0;at<1024;++at){put(MemArea_X,sourceA+at,word());put(MemArea_X,sourceB+at,word());put(MemArea_X,target+at,word());}put(MemArea_X,coefficient,word());put(MemArea_Y,0x27,int(test%3*64));put(MemArea_Y,0x20,6+int(test%4));put(MemArea_Y,0x24,(1<<unsigned(6+test%4))-1);
  put(MemArea_X,0x1f8a,word());put(MemArea_X,0x5524a,int(test%4));put(MemArea_Y,0x55247,0x4a000);put(MemArea_X,0x55249,0);
  const auto passes=mainOutput?outputNodes.size():analogBoost?analogNodes.size():
                   raw511?raw511Nodes.size():mainPrefix?prefixNodes.size():gainNodes.size();
  for(unsigned pass=0;pass<passes;++pass){
   const unsigned entry=mainOutput?outputNodes[pass]:analogBoost?analogNodes[pass]:
                        raw511?raw511Nodes[pass]:mainPrefix?prefixNodes[pass]:gainNodes[pass];
   const bool newCall=!raw511||pass%3==0;
   const unsigned address=work?0xf59:entry;
   const unsigned next=raw511&&pass%3!=2?raw511Nodes[pass+1]:continuation;
   const unsigned reached=work?stop:next;
   if(newCall)put(MemArea_X,record-1,int(entry));
   if(mainNodes){
    if(newCall){
     wr(Reg_SR,0);wr(Reg_SP,0);
     if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC write width");
     for(unsigned i=0;i<8;++i){
      wr(EReg(Reg_R0+i),random()&0xffffffu);
      wr(EReg(Reg_N0+i),random()&0xffffffu);
      wr(EReg(Reg_M0+i),test&16?0x12ffff:0xffffff);
     }
     wr(Reg_R3,record);
     wr(Reg_X0,unsigned(word()));wr(Reg_X1,unsigned(word()));
     wr(Reg_Y0,unsigned(word()));wr(Reg_Y1,unsigned(word()));
     dsp.writeReg(Reg_A,TReg56((std::uint64_t(random())<<24)^random()));
     dsp.writeReg(Reg_B,TReg56((std::uint64_t(random())<<24)^random()));
    }
    const unsigned frames=2u<<(test%9),destination=test%2?sourceA:target;
    if(newCall){
     for(unsigned i=1;i<=16;++i){put(MemArea_X,sourceA-i,word());put(MemArea_X,target-i,word());}
     put(MemArea_Y,0x27,int(test%31)-15);
     put(MemArea_Y,0x26,int(frames/2-1));
     put(MemArea_Y,0x24,int(frames-1));
     put(MemArea_Y,0x20,int(test%10));
    }
    if(raw511){
     constexpr unsigned pointer=0x75000,delay=0x75001;
     if(!pass){
      const int size=std::array<int,4>{{0x10000,0x18000,0,0x8010}}[test%4];
      const int base=test%4==3?0x7fffe:0x80000;
      const int capacity=(test%4==1||test%4==3?0x400000:0x80000)+int(random()%0x8000);
      put(MemArea_X,0x53b03,0x53983);put(MemArea_X,0x53b04,0x53985);
      put(MemArea_X,0x53b05,0x53b03);put(MemArea_X,0x53b06,size);
      put(MemArea_X,0x53983,base);put(MemArea_X,0x53984,size);
      put(MemArea_X,0x1f02,0);put(MemArea_Y,0x16,1);
      put(MemArea_X,coefficient,capacity);
      put(MemArea_X,record,0);put(MemArea_X,record+1,coefficient);
      put(MemArea_X,record+2,pointer);put(MemArea_X,record+3,0x5c34a);
      put(MemArea_X,record+4,pointer);put(MemArea_X,record+5,sourceA);
      put(MemArea_X,record+6,0x5c273);put(MemArea_X,record+7,delay);
      put(MemArea_X,record+8,pointer);put(MemArea_X,record+9,word());
      put(MemArea_X,record+10,sourceB);put(MemArea_X,record+11,int(continuation));
      put(MemArea_X,pointer,-1);put(MemArea_X,0x1f48,word());
      put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x25,int(frames/2));
      put(MemArea_X,delay,test%5==0?-1000:capacity);
      for(unsigned i=1;i<=16;++i)put(MemArea_X,sourceB-i,word());
     }else if(pass==3){
      for(unsigned i=0;i<frames+2;++i)put(MemArea_X,sourceA+i,word());
      put(MemArea_X,delay,test%4==1?0x3f8000:test%5==1?-512:0x80000);
     }
     if(pass%3==2){
      const auto descriptor=get(MemArea_X,pointer);
      activeReaders+=descriptor!=0;
      mirroredReaders+=descriptor&&get(MemArea_X,unsigned(descriptor)+4)!=0;
     }
    }else if(analogBoost){
     constexpr std::array<int,8> edge{{-0x800000,-1,0,0x17ffff,0x180000,0x180001,0x7f0000,0x7fffff}};
     put(MemArea_X,record,coefficient);
     put(MemArea_X,coefficient,test%4==3?word():edge[test%edge.size()]);
     if(pass==0){
      put(MemArea_X,record+1,sourceA);put(MemArea_X,record+2,sourceB);
      put(MemArea_X,record+3,target);put(MemArea_X,record+4,int(continuation));
     }else{
      const unsigned tuneAddress=test%2?sourceA:0x3100;
      put(MemArea_X,record+1,int(tuneAddress));put(MemArea_X,record+2,int(continuation));
      put(MemArea_Y,tuneAddress,test%5==4?word():edge[(test/2)%edge.size()]);
      put(MemArea_Y,0x38,word());put(MemArea_Y,0x39,word());
     }
    }else if(pass==0){
     put(MemArea_X,record,coefficient);put(MemArea_X,record+1,sourceB);
     put(MemArea_X,record+2,test%5?0x4594cd:0);
     put(MemArea_X,record+3,int(continuation));
     put(MemArea_X,coefficient,word());put(MemArea_Y,0x43,(int(test%9)-4)*65536);
    }else if(pass==1){
     put(MemArea_X,record,sourceA);put(MemArea_X,record+1,destination);
     put(MemArea_X,record+2,word());put(MemArea_X,record+3,word());
     put(MemArea_X,record+4,int(continuation));
     if(test%2)for(unsigned i=0;i<3;++i)put(MemArea_Y,0x38+i,word());
    }else{
     const auto gain=test%4<2?0x7fffff:word();
     const auto previous=test%4<2?0x7ffff0:test%7?-8388608:word();
     put(MemArea_X,coefficient,gain);
     put(MemArea_X,record,coefficient);put(MemArea_X,record+1,sourceA);
     put(MemArea_X,record+2,destination);put(MemArea_X,record+3,previous);
     put(MemArea_X,record+4,int(continuation));
     bypasses+=test%4==1;
    }
   }else if(!mainPrefix){
   if(pass==0){put(MemArea_X,record,coefficient);put(MemArea_X,record+1,sourceA);put(MemArea_X,record+2,target);put(MemArea_X,record+3,int(continuation));}else if(pass<3){put(MemArea_X,record,coefficient);put(MemArea_X,record+1,sourceA);put(MemArea_X,record+2,target);put(MemArea_X,record+3,test%5==0?get(MemArea_X,coefficient):word());put(MemArea_X,record+4,int(test%5));put(MemArea_X,record+5,int(continuation));}else{put(MemArea_X,record,coefficient);put(MemArea_X,record+1,sourceA);put(MemArea_X,record+2,sourceB);put(MemArea_X,record+3,target);put(MemArea_X,record+4,test%5==0?get(MemArea_X,coefficient):word());put(MemArea_X,record+5,int(continuation));}
   wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC write width");for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),random()&0xffffffu);wr(EReg(Reg_N0+i),random()&0xffffffu);wr(EReg(Reg_M0+i),test&32?0x12ffff:0xffffff);}wr(Reg_M0,std::array<unsigned,4>{{0xffffff,7,0x8007,0x80ffff}}[test%4]);wr(Reg_M1,test&16?0x80ffff:0xffffff);wr(Reg_R3,work?record-1:record);wr(Reg_R7,0x4a800+test%512);wr(Reg_X0,unsigned(word()));wr(Reg_X1,unsigned(word()));wr(Reg_Y0,unsigned(word()));wr(Reg_Y1,unsigned(word()));dsp.writeReg(Reg_A,TReg56((std::uint64_t(random())<<24)^random()));dsp.writeReg(Reg_B,TReg56((std::uint64_t(random())<<24)^random()));
   }else{
    wr(Reg_SR,0);wr(Reg_SP,0);
    if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC write width");
    for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),random()&0xffffffu);wr(EReg(Reg_N0+i),random()&0xffffffu);wr(EReg(Reg_M0+i),0xffffff);}
    wr(Reg_R3,record);
    if(pass==0){
     put(MemArea_X,0x5cfb0,word());put(MemArea_X,0x5cfaf,word());put(MemArea_X,record,int(continuation));
    }else if(pass==1){
     put(MemArea_X,record,coefficient);put(MemArea_X,record+1,sourceA);put(MemArea_X,record+2,int(continuation));
    }else if(pass==2){
     const auto current=std::array<int,4>{{0x7fffff,-0x800000,0x123456,0}}[test%4];
     const auto prior=test%4==2?-current:test%4==3?0:current;
     put(MemArea_X,coefficient,current);put(MemArea_X,record,coefficient);put(MemArea_X,record+1,prior);
     put(MemArea_X,record+2,12);put(MemArea_X,record+3,int(continuation));put(MemArea_X,record+14,int(continuation));
    }else if(pass==3){
     const unsigned frames=4u<<(test%6);
     if(test&8)wr(Reg_M6,0xff);
     put(MemArea_X,record,0x1f50);put(MemArea_X,record+1,sourceB);put(MemArea_X,record+2,int(continuation));
     put(MemArea_X,0x1f50,target);put(MemArea_X,0x54139,test&8?254:int(test*2));
     put(MemArea_X,0x53c5c,0);put(MemArea_X,0x54132,0x6f900);
     put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x22,int(frames));
    }else{
     const unsigned countdown=pass==4?0x1f4c:0x1f49;
     const auto level=std::array<int,4>{{0,63,64,65}}[(test/4)%4];
     put(MemArea_X,record,sourceA);put(MemArea_X,record+1,sourceB);put(MemArea_X,record+2,int(continuation));
     put(MemArea_X,sourceA,test&16?-0x800000:-level);put(MemArea_X,sourceB,0);
     put(MemArea_X,0x1f3c,test%8==0?1:0);put(MemArea_X,0x1f3e,0);
     put(MemArea_X,0x1f6d,test%8==1?1:0);
     put(MemArea_X,countdown,test%8==2?0:113);put(MemArea_X,countdown+1,0);
     put(MemArea_X,0x1f48,0x1234);put(MemArea_X,0x1f3b,test&1?0x20000:0x30000);
     put(MemArea_X,0x54130,test&16?1:29);put(MemArea_X,0x1f4b,test&4?0x100000:0x10);
     put(MemArea_Y,0x22,64);put(MemArea_Y,0x28,test&2?137:3);put(MemArea_Y,0x44,0x39adfa);
    }
   }
   p::Registers input;for(unsigned i=0;i<8;++i){input.r[i]=reg(EReg(Reg_R0+i));input.n[i]=reg(EReg(Reg_N0+i));input.m[i]=reg(EReg(Reg_M0+i));}input.x0=int(dsp_lab::sign_extend(reg(Reg_X0),24));input.x1=int(dsp_lab::sign_extend(reg(Reg_X1),24));input.y0=int(dsp_lab::sign_extend(reg(Reg_Y0),24));input.y1=int(dsp_lab::sign_extend(reg(Reg_Y1),24));TReg56 wide;dsp.readReg(Reg_A,wide);input.a=dsp_lab::sign_extend(wide.var,56);dsp.readReg(Reg_B,wide);input.b=dsp_lab::sign_extend(wide.var,56);
   if(newCall){put(MemArea_P,0x1ef0,0xbf080);put(MemArea_P,0x1ef1,int(address));}
   const auto read=[&](p::Space area,unsigned location){return retained.read(area,location);};journal->clear();auto native=input;p::Services dependencies;
   const auto result=raw511?virion::ti2::canonical_main_raw511::process(entry,0,native,read,*journal):
    mainOutput||analogBoost?virion::ti2::canonical_main_output_nodes::process(entry,native,read,*journal):
    work?virion::ti2::canonical_program_supervisor::process(0xf59,native,read,*journal,dependencies):
    p::process(entry,continuation,native,read,*journal);
   if(!result){std::cerr<<"native test="<<test<<" pass="<<pass<<" status="<<int(result.status)<<" endpoint="<<std::hex<<result.endpoint<<'\n';return 1;}if(retained.publish(*journal)!=startup::Status::applied)throw std::runtime_error("native publication");
   if(mainNodes&&result.nextEntry!=next)throw std::runtime_error("MAIN output continuation mismatch");
   if(newCall)dsp.setPC(0x1ef0);
   unsigned steps=0;
   while(unsigned(dsp.getPC().var)!=reached&&steps++<2000000){
    if(raw511){
     const auto pc=unsigned(dsp.getPC().var);
     alignedCalls+=pc==0x5c422;
     linkedCalls+=pc==0x53b71;
     TReg5 depth;
     if(!dsp.readReg(Reg_SC,depth))throw std::runtime_error("MAIN Raw511 stack depth read failed");
     stackPeaks[pass%3]=std::max(stackPeaks[pass%3],unsigned(depth.var));
    }
    dsp.execInterpreter();
   }
   if(unsigned(dsp.getPC().var)!=reached||(raw511&&dsp.hasPendingInterrupts()))throw std::runtime_error("watchdog or pending interrupt");
   if(raw511){
    TReg5 depth;
    if(!dsp.readReg(Reg_SC,depth)||depth.var!=1||reg(Reg_SP)!=1||reg(Reg_SSH)!=0x1ef2)
     throw std::runtime_error("MAIN Raw511 did not preserve its caller stack");
    if(pass%3==2){
     const auto first=sourceB+get(MemArea_Y,0x27);
     for(int i=0;i<get(MemArea_Y,0x22);++i)nonzeroReaderWords+=get(MemArea_X,first+i)!=0;
    }
   }
   if(work){TReg5 sc;dsp.readReg(Reg_SC,sc);if(sc.var!=0||reg(Reg_SP)!=0)throw std::runtime_error("complete work RTS depth");}
   const auto check=[&](EMemArea area,unsigned location){++checks;const auto actual=get(area,location);const auto predicted=retained.read(nativeArea(area),location);if(!predicted||actual!=*predicted){std::cerr<<"memory test="<<test<<" pass="<<pass<<" area="<<unsigned(area)<<" at="<<std::hex<<location<<" native="<<(predicted?*predicted:0)<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}};for(unsigned i=0;i<cm::Owner::end;++i)check(MemArea_X,i);for(unsigned i=0;i<cm::Owner::externalBegin;++i){check(MemArea_Y,i);check(MemArea_P,i);}
   for(unsigned i=0;i<8;++i){const std::array<unsigned,3> predicted{{native.r[i],native.n[i],native.m[i]}},actual{{reg(EReg(Reg_R0+i)),reg(EReg(Reg_N0+i)),reg(EReg(Reg_M0+i))}};for(unsigned j=0;j<3;++j){++checks;if(predicted[j]!=actual[j]){std::cerr<<"register test="<<test<<" pass="<<pass<<" kind="<<j<<" index="<<i<<" native="<<std::hex<<predicted[j]<<" original="<<actual[j]<<'\n';return 1;}}}
   const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};const std::array<EReg,4> ids{{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1}};for(unsigned i=0;i<4;++i){++checks;const auto actual=int(dsp_lab::sign_extend(reg(ids[i]),24));if(data[i]!=actual){std::cerr<<"data test="<<test<<" pass="<<pass<<" index="<<i<<" native="<<std::hex<<data[i]<<" original="<<actual<<'\n';return 1;}}
   for(unsigned i=0;i<2;++i){++checks;dsp.readReg(i?Reg_B:Reg_A,wide);const auto actual=dsp_lab::sign_extend(wide.var,56),predicted=i?native.b:native.a;if(actual!=predicted){std::cerr<<"acc test="<<test<<" pass="<<pass<<" index="<<i<<" native="<<std::hex<<predicted<<" original="<<actual<<'\n';return 1;}}
   ++scenarios;
  }
 }
 if(mainOutput){
  namespace output=virion::ti2::canonical_main_output_nodes;
  constexpr unsigned record=0x70000,source=0x72000,destination=0x74000;
  p::Registers before;
  before.r[3]=record;
  before.m.fill(0xffffff);
  const auto unchanged=[&](const auto& next){
   return next.r==before.r&&next.n==before.n&&next.m==before.m&&next.x0==before.x0&&
          next.x1==before.x1&&next.y0==before.y0&&next.y1==before.y1&&next.a==before.a&&next.b==before.b;
  };
  unsigned absent=0;
  const auto read=[&](p::Space area,unsigned location)->std::optional<int>{
   if(absent&&area==p::Space::x&&location==absent)return {};
   return retained.read(area,location);
  };
  constexpr unsigned sentinel=0x71000;
  const auto preserve=[&](auto& pending,unsigned entry,p::Status expected){
   auto next=before;
   pending.clear();
   if(!pending.stage(sentinel,234))throw std::runtime_error("MAIN probe journal seed");
   const auto result=output::process(entry,next,read,pending);
   if(result.status!=expected||!unchanged(next)||pending.size()!=1||
      pending.at(0)->address!=sentinel||pending.at(0)->value!=234)
    throw std::runtime_error("MAIN output rejection did not preserve transaction");
  };
  put(MemArea_X,record,source);put(MemArea_X,record+1,destination);
  put(MemArea_X,record+2,0x4594d2);put(MemArea_X,record+3,int(continuation));
  preserve(*journal,0x594a8,p::Status::unsupportedGraph);
  put(MemArea_Y,0x26,3);put(MemArea_Y,0x27,0);
  put(MemArea_X,record+2,1);put(MemArea_X,record+3,-1);put(MemArea_X,record+4,int(continuation));
  absent=source+7;
  preserve(*journal,0x59525,p::Status::missingWord);
  absent=0;
  put(MemArea_Y,0x24,7);put(MemArea_Y,0x20,3);
  put(MemArea_X,record,sentinel+1);put(MemArea_X,record+1,source);
  put(MemArea_X,record+2,destination);
  dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> full;
  preserve(full,0x5af5f,p::Status::capacity);
  std::cout<<"PASS MAIN high-pass and dry gain, scenarios="<<scenarios
           <<" exact_checks="<<checks<<" gain_bypasses="<<bypasses<<" rollback_controls=3\n";
 }else if(analogBoost)std::cout<<"PASS MAIN Analog Boost nodes, scenarios="<<scenarios<<" exact_checks="<<checks<<'\n';
 else if(raw511){
  if(!alignedCalls||!linkedCalls||!activeReaders||!mirroredReaders||!nonzeroReaderWords)
   throw std::runtime_error("vacuous MAIN Raw511 coverage");
  namespace output=virion::ti2::canonical_main_raw511;
  constexpr unsigned record=0x70000,pointer=0x75000,descriptor=0x76000,source=0x72000,ring=0x80000;
  put(MemArea_X,record,pointer);put(MemArea_X,record+1,source);
  put(MemArea_X,record+2,int(continuation));put(MemArea_X,pointer,descriptor);
  put(MemArea_X,descriptor,ring);put(MemArea_X,descriptor+1,511);put(MemArea_X,descriptor+4,0);
  put(MemArea_Y,0x22,64);put(MemArea_Y,0x25,32);put(MemArea_Y,0x27,0);
  p::Registers initial;
  initial.r[3]=record;
  initial.m.fill(0xffffff);
  const auto read=[&](p::Space area,unsigned location)->std::optional<int>{
   if(area==p::Space::x&&location==source+65)return {};
   return retained.read(area,location);
  };
  journal->clear();
  if(!journal->stage(0x71000,234))throw std::runtime_error("MAIN Raw511 probe journal seed");
  auto after=initial;
  const auto rejected=output::process(0x5c34a,0,after,read,*journal);
  if(rejected.status!=p::Status::missingWord||after.r!=initial.r||after.n!=initial.n||after.m!=initial.m||
     after.x0!=initial.x0||after.x1!=initial.x1||after.y0!=initial.y0||after.y1!=initial.y1||
     after.a!=initial.a||after.b!=initial.b||journal->size()!=1||journal->at(0)->value!=234)
   throw std::runtime_error("missing MAIN Raw511 source tail changed a transaction");
  std::cout<<"PASS MAIN Raw511 allocation, writer and reader, scenarios="<<scenarios<<" exact_checks="<<checks
           <<" aligned_calls="<<alignedCalls<<" linked_calls="<<linkedCalls<<" active_readers="<<activeReaders
           <<" mirrored_readers="<<mirroredReaders<<" nonzero_reader_words="<<nonzeroReaderWords
           <<" nested_stack="<<stackPeaks[0]-1<<','<<stackPeaks[1]-1<<','<<stackPeaks[2]-1
           <<" source_tail_rollback=true\n";
 }
 else std::cout<<"work_call="<<work<<" main_prefix="<<mainPrefix<<" PASS uncut actual graph nodes independent retained whole P/X/Y and registers scenarios="<<scenarios<<" checks="<<checks<<" max_error=0; condition flags and complete stack are not outputs\n";
}catch(const std::exception&error){std::cerr<<error.what()<<'\n';return 1;}}

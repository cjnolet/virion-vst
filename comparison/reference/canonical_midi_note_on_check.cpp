#include "virion/ti2_canonical_midi_note_on.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>

namespace n=virion::ti2::canonical_midi_note_on;
namespace cm=virion::ti2::canonical_memory;
using namespace dsp56k;
static_assert(!g_useJIT, "Matching interpreter reference required");

namespace {
void require(bool condition,const char* reason) {
 if(!condition)throw std::runtime_error(reason);
}

EMemArea bank(cm::Area area) {
 return area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P;
}

int word(unsigned value) {
 return int(dsp_lab::sign_extend(value&0xffffffu,24));
}

const std::array<unsigned,5> continuationPCs{{0x53379,0x5347d,0x516a4,0x53548,0x5ef93}};
constexpr std::int64_t unit=0x1000000;
constexpr unsigned stub=0x1ef0,returned=stub+2;
}

int main(int argc,char** argv) {try{
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;
 Peripherals56367 py;
 Peripherals56362 px(&py);
 Memory original(validator,0x100000,0x100000,0x20000);
 auto dspOwner=std::make_unique<DSP>(original,&px,&py);
 auto& dsp=*dspOwner;
 cm::Owner native;
 require(native.prepare(nullptr,0)==cm::Status::applied,"native memory setup");
 for(auto area:{cm::Area::x,cm::Area::y,cm::Area::p})
  for(unsigned at=0;at<cm::Owner::externalBegin;++at)
   require(native.write(area,at,0)==cm::Status::applied,"initial on-chip image");
 for(unsigned at=cm::Owner::externalBegin;at<cm::Owner::end;++at)
  require(native.write(cm::Area::x,at,0)==cm::Status::applied,"initial external image");
 const auto fixture=[&](cm::Area area,unsigned at,int value){
  original.set(bank(area),at,unsigned(value)&0xffffffu);
  require(native.write(area,at,value)==cm::Status::applied,"fixture");
 };
 std::ifstream input(argv[1]);
 unsigned area,at,value;
 while(input>>std::hex>>area>>at>>value) {
  const auto canonical=area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y;
  fixture(canonical,at,word(value));
 }
 require(input.eof(),"loader parse");
 for(const auto seed:std::array<std::array<unsigned,3>,6>{{
    {{0,0x1ffff,0x111111}},{{1,0x1ffff,0x222222}},{{2,0x1ffff,0x333333}},
    {{0,0x20000,0x444444}},{{0,0x20001,0x555555}},{{0,0x20002,0x666666}}}})
  fixture(cm::Area(seed[0]),seed[1],word(seed[2]));

 const auto wr=[&](EReg location,unsigned v){dsp.writeReg(location,TReg24(v&0xffffffu));};
 const auto reg=[&](EReg location){TReg24 v;dsp.readReg(location,v);return unsigned(v.var);};
 const auto acc=[&](EReg location){TReg56 v;dsp.readReg(location,v);return dsp_lab::sign_extend(v.var,56);};
 const auto read=[&](n::Space s,unsigned address){return native.read(s,address);};
 auto writes=std::make_unique<n::Journal>();
 std::mt19937 random(0x53337);
 const auto randomWord=[&]{return word(random());};
 constexpr unsigned paths=18,variants=16;
 std::array<unsigned,6> results{};
 std::uint64_t comparisons=0;
 unsigned visits=0,maximumStores=0,ownerMisses=0;
 for(unsigned path=0;path<paths;++path)for(unsigned v=0;v<variants;++v){
  const unsigned scene=path*variants+v;
  const unsigned part=v&1?0x3000:0x74040,partY=part<0x4000?part:part+0x169,program=0x79000;
  const unsigned note=60+v%5;
  const bool loaded=v&2,normalRange=path!=7&&path!=8;
  const bool tap=path==13||path==14;
  const auto x=[&](unsigned address,int w){fixture(cm::Area::x,address,w);};
  const auto y=[&](unsigned address,int w){fixture(cm::Area::y,address,w);};
  x(part+0x126,program);x(0x54133,loaded?program:0);x(0x54132,randomWord());x(0x54136,randomWord());
  x(1,randomWord());x(0x54137,randomWord());x(0x482c6,randomWord());
  x(0x54145,randomWord());x(0x55868,randomWord());x(3,randomWord());y(3,randomWord());
  x(program+0x27,0x800);x(0x1f38+0x27,0x800);
  x(program+0x2,path==3?0x100001:0x100000);x(0x1f38+0x2,path==3?0x100001:0x100000);
  x(program+0x37,path==2?1:0);x(0x1f38+0x37,path==2?1:0);
  x(0x48293,path==4||path==15?1:0);y(0x16,1);
  y(partY+0x116,path==1?0:1);
  x(part+0x93,path==5?0x30000:0);x(part+0x111,path==6?0x20000:path==16?0x30000:0);
  x(part+0x95,path==9?0x51608:0);y(partY+0x118,path==10?0x30000:path==11?0x50000:0);
  x(part+0x11a,int(normalRange?(path==12?note+1:note):(path==7?note+1:note))*0x10000);
  y(partY+0x11a,int(normalRange?(path==12?note+2:note+4):note-1)*0x10000);
  x(0x4923b,randomWord());x(0x49239,randomWord());
  x(0x566b0+(loaded?0:0x800),int(tap));x(0x5eead,path==13?program:program+0x80);
  if(path==15)x(loaded?0x1f3a:program+2,0x100001);
  if(path==17){
   x(1,part);x(0x54136,0x100000);x(0x54132,program);
  }

  const auto entry=path==17?n::Entry::afterAtomizer5334E:n::Entry::incoming53337;
  n::Registers start;
  for(unsigned i=0;i<8;++i){
   start.r[i]=random()&0xffffffu;start.n[i]=random()&0xffffffu;start.m[i]=v&4?0x12ffff:0xffffff;
  }
  start.r[1]=path==17?(loaded?0x1f38:program):part;
  start.r[4]=partY;start.x0=randomWord();start.x1=randomWord();
  start.y0=!path?0:0x640000;start.y1=int(note)*0x10000;
  start.a=std::int64_t(randomWord())*unit+138;start.b=std::int64_t(randomWord())*unit+345;
  wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);
  require(dsp.writeReg(Reg_SC,TReg5(0)),"SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),start.r[i]);wr(EReg(Reg_N0+i),start.n[i]);wr(EReg(Reg_M0+i),start.m[i]);}
  wr(Reg_X0,unsigned(start.x0));wr(Reg_X1,unsigned(start.x1));wr(Reg_Y0,unsigned(start.y0));wr(Reg_Y1,unsigned(start.y1));
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(start.a)&0xffffffffffffffULL));
  dsp.writeReg(Reg_B,TReg56(std::uint64_t(start.b)&0xffffffffffffffULL));
  original.set(MemArea_P,stub,0xbf080);
  original.set(MemArea_P,stub+1,unsigned(entry));
  dsp.setPC(stub);
  unsigned pc=stub;
  for(unsigned steps=0;steps<4096;++steps){
   pc=unsigned(dsp.getPC().var);
   if(pc==0x5ef93&&path==14)++ownerMisses;
   else if(pc==returned||std::find(continuationPCs.begin(),continuationPCs.end(),pc)!=continuationPCs.end())break;
   dsp.execInterpreter();
  }
  const auto found=std::find(continuationPCs.begin(),continuationPCs.end(),pc);
  require(pc==returned||found!=continuationPCs.end(),"onset original watchdog");
  const unsigned category=pc==returned?0:1+unsigned(found-continuationPCs.begin());
  ++results[category];

  auto next=start;
  writes->clear();
  n::Result result;
  const auto status=n::process(entry,next,read,*writes,result);
  if(status!=n::Status::applied||(pc!=returned?unsigned(result.continuation)!=pc:
       result.continuation!=n::Continuation::returned)){
   std::cerr<<"dispatch scene="<<scene<<" native="<<std::hex<<unsigned(result.continuation)
            <<" original="<<pc<<" status="<<unsigned(status)<<'\n';return 1;
  }
  const auto compare=[&](const char* name,unsigned index,std::int64_t expected,std::int64_t actual){
   ++comparisons;
   if(expected!=actual){
    std::cerr<<name<<" scene="<<scene<<" index="<<index<<" PC="<<std::hex<<pc
             <<" native="<<expected<<" original="<<actual<<'\n';
    throw std::runtime_error("onset state mismatch");
   }
  };
  for(unsigned i=0;i<8;++i){
   compare("R",i,next.r[i],reg(EReg(Reg_R0+i)));
   compare("N",i,next.n[i],reg(EReg(Reg_N0+i)));
   compare("M",i,next.m[i],reg(EReg(Reg_M0+i)));
  }
  compare("X",0,next.x0,word(reg(Reg_X0)));compare("X",1,next.x1,word(reg(Reg_X1)));
  compare("Y",0,next.y0,word(reg(Reg_Y0)));compare("Y",1,next.y1,word(reg(Reg_Y1)));
  compare("A",0,next.a,acc(Reg_A));compare("B",0,next.b,acc(Reg_B));
  TReg5 sc;dsp.readReg(Reg_SC,sc);
  const unsigned depth=pc==returned?0:pc==0x5ef93?2:1;
  compare("SP",0,depth,reg(Reg_SP));compare("SC",0,depth,unsigned(sc.var));
  compare("LA",0,0x12345,reg(Reg_LA));compare("LC",0,7,reg(Reg_LC));
  if(pc==0x5ef93)compare("Atomizer SSH",0,result.atomizerReturn,reg(Reg_SSH));
  require(!dsp.hasPendingInterrupts(),"unexpected IRQ");
  require(native.publish(*writes)==cm::Status::applied,"native onset publication");
  for(auto memory:{cm::Area::x,cm::Area::y,cm::Area::p})
   for(unsigned address=0;address<(memory==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++address){
    if(memory==cm::Area::p&&(address==stub||address==stub+1))continue;
    compare("RAM",address,*native.read(memory,address),word(original.get(bank(memory),address)));
   }
  maximumStores=std::max(maximumStores,unsigned(writes->size()));
  ++visits;
 }
 require(ownerMisses&&std::all_of(results.begin(),results.end(),[](unsigned count){return count!=0;}),"missing onset routes");
 std::cout<<"PASS genuine MIDI part Note On P53337/P5334E full represented registers and independent P/X/Y"
          <<" visits="<<visits<<" compared_words="<<comparisons<<" maximum_writes="<<maximumStores
          <<" returned="<<results[0]<<" poly="<<results[1]<<" held="<<results[2]
          <<" arp="<<results[3]<<" zero_velocity="<<results[4]<<" atomizer="<<results[5]
          <<" unmatched_atomizer="<<ownerMisses<<" max_error=0\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

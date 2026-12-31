#include "virion/ti2_canonical_voice_envelope.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace f=virion::ti2::canonical_filter;namespace v=virion::ti2::canonical_voice_envelope;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream seed(argv[1]);unsigned bank,at,value;while(seed>>std::hex>>bank>>at>>value)memory.set(EMemArea(bank),at,value);if(!seed.eof())return 2;}
 const auto get=[&](f::Space space,unsigned at){return f::Word(dsp_lab::sign_extend(memory.get(space==f::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto put=[&](f::Space space,unsigned at,f::Word value){memory.set(space==f::Space::x?MemArea_X:MemArea_Y,at,unsigned(value)&0xffffffu);};
 const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v&0xffffffu));};
 const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto accumulator=[&](EReg r){TReg56 v;dsp.readReg(r,v);return dsp_lab::sign_extend(std::uint64_t(v.var)&0xffffffffffffffULL,56);};
 const auto read=[&](f::Space s,unsigned at)->std::optional<f::Word>{return at<=0xbffff?std::optional<f::Word>(get(s,at)):std::nullopt;};
 std::mt19937 rng(100010);const auto word=[&](){return f::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0,scenarios=0;
 for(unsigned kind=0;kind<3;++kind)for(unsigned test=0;test<1024;++test){
  const unsigned physical=0x50+(test%55)*0x32,part=test%2?0x72040:0x2000,partY=part+(part>=0x4000?0x169:0);
  f::Registers context;context.r={{physical,part,0x1234,0x2345,partY,0x3456,0xc00,0x4567}};context.m.fill(0xffffff);context.n.fill(0x41);
  context.x0=word();context.x1=word();context.y0=word();context.y1=word();context.a=f::I(word())*f::unit+unsigned(word())%0x1000000;context.b=f::I(word())*f::unit+unsigned(word())%0x1000000;
  std::map<unsigned,f::Word> expected;const auto initialize=[&](f::Space space,unsigned at,f::Word value){put(space,at,value);expected[virion::ti2::wave_cache::key(space,at)]=get(space,at);};
  for(unsigned i=0;i<0x40;++i){initialize(f::Space::x,i,word());initialize(f::Space::y,i,word());}
  for(unsigned i=0;i<0x40;++i){initialize(f::Space::x,physical+i,word());initialize(f::Space::y,physical+i,word());}
  for(unsigned lane=0;lane<4;++lane){
   const unsigned cell=physical+3*lane,stage=test%11?part-0x40+lane*2:0xb12+(lane%2)*2,stageY=stage+(stage>=0x4000?0x169:0),mode=(test/4)%7;
   initialize(f::Space::x,cell,int(rng()&0x7fffff));initialize(f::Space::y,cell,word());initialize(f::Space::x,cell+1,int(stage));initialize(f::Space::y,cell+1,mode==6?-0x100000:0);
   initialize(f::Space::x,cell+2,mode==6&&test%2?-8388608:int(test%400)-10);initialize(f::Space::y,cell+2,word());
   int coefficient=word(),target=int(rng()&0x7fffff);
   if(mode==0)coefficient=int(rng()&0x7fffff);if(mode==1){coefficient=-1-int(rng()&0x7fffff);target=0;}if(mode==2)coefficient=0;
   if(mode>=3)target=mode==5?-0x200000:-0x100000;if(mode==3)coefficient=int(rng()%400);if(mode==4)coefficient=-1-int(rng()%400);if(mode==5)coefficient=int(rng()%64);
   initialize(f::Space::x,stage,coefficient);initialize(f::Space::y,stageY,target);
  }
  initialize(f::Space::x,0,part);initialize(f::Space::y,0,partY);initialize(f::Space::x,2,physical);initialize(f::Space::y,2,0x45c80+59*(test%55));
  initialize(f::Space::y,0x4856b,int(test%8));initialize(f::Space::y,0x48571,test%2?64:0);
  initialize(f::Space::y,partY+0x32,test%3?int(0x80000|((test%8)<<20)):0);
  initialize(f::Space::y,physical+0x30,test%4?0x400000:-0x400000);
  initialize(f::Space::x,part-0x3a,word());initialize(f::Space::x,part-0x39,word());initialize(f::Space::y,partY-0x39,word());
  for(unsigned i=0;i<130;++i)initialize(f::Space::x,0x80000+i,word());
  const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
  const unsigned callback=kind==0?0x29b:kind==1?0x296:0x5648d;f::Journal writes;auto candidate=context;v::Result returned;
  const auto result=v::process(v::Entry(callback),candidate,read,writes,returned,advance);
  if(result!=f::Status::applied){std::cerr<<"native rejection kind="<<kind<<" test="<<test<<" status="<<int(result)<<'\n';return 1;}
  if(kind==2&&returned.nextEntry!=0x564a1)return 1;
  for(std::size_t i=0;i<writes.size();++i){const auto&e=*writes.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),context.r[i]);wr(EReg(Reg_M0+i),context.m[i]);wr(EReg(Reg_N0+i),context.n[i]);}
  wr(Reg_X0,unsigned(context.x0));wr(Reg_X1,unsigned(context.x1));wr(Reg_Y0,unsigned(context.y0));wr(Reg_Y1,unsigned(context.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(context.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(context.b)&0xffffffffffffffULL));
  if(kind==2)dsp.setPC(callback);else{dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,callback);dsp.setPC(0x1ef0);}unsigned steps=0;const unsigned stop=kind==2?0x564a1:0x1ef2;
  while(unsigned(dsp.getPC().var)!=stop&&steps++<200000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop){std::cerr<<"watchdog kind="<<kind<<" test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?f::Space::y:f::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word kind="<<kind<<" test="<<test<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i];const unsigned actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(actual!=wanted){std::cerr<<"register kind="<<kind<<" test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<f::Word,4> wantedWords{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}};for(unsigned i=0;i<4;++i){const auto actual=f::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(actual!=wantedWords[i]){std::cerr<<"data register kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wantedWords[i]<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto actual=accumulator(i?Reg_B:Reg_A),wanted=i?candidate.b:candidate.a;++checks;if(actual!=wanted){std::cerr<<"accumulator kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<" control="<<get(f::Space::y,0x46ace)<<" sr="<<reg(Reg_SR)<<" cut="<<get(f::Space::y,0x46aca)<<" res="<<get(f::Space::y,0x46acc)<<" gain="<<get(f::Space::y,0x46acd)<<" balance="<<get(f::Space::y,0x46ace)<<'\n';return 1;}}
  ++scenarios;
 }
 std::cout<<"PASS actual29B/296 and5648D envelope/control prefix scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

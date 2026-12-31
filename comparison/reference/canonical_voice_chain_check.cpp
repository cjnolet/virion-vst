#include "virion/ti2_canonical_voice_chain.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace f=virion::ti2::canonical_filter;namespace v=virion::ti2::canonical_voice_chain;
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
 std::mt19937 rng(100006);const auto word=[&](){return f::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0,scenarios=0;
 for(unsigned kind=0;kind<3;++kind)for(unsigned test=0;test<1024;++test){
  const unsigned physical=0x50+(test%55)*0x32,expanded=0x45c80+59*(test%55),part=test%2?0x72040:0xc40,partY=part+(part>=0x4000?0x169:0);
  const unsigned frames=64u<<(test%2);f::Registers context;
  context.r={{physical,part,0x4567,0x1234,partY,0x9999,0xc00u,0x8888}};context.m.fill(0xffffff);context.n.fill(0x41);context.n[6]=2;
context.m[6]=test%2?0xffffff:frames-1;
  context.x0=word();context.x1=word();context.y0=word();context.y1=word();context.a=f::I(word())*f::unit+unsigned(word())%0x1000000;context.b=f::I(word())*f::unit+unsigned(word())%0x1000000;
  std::map<unsigned,f::Word> expected;
  const auto remember=[&](f::Space space,unsigned at){expected[virion::ti2::wave_cache::key(space,at)]=get(space,at);};
  const auto initialize=[&](f::Space space,unsigned at,f::Word value){put(space,at,value);remember(space,at);};
  for(unsigned at=0;at<0x40;++at){initialize(f::Space::x,at,word());initialize(f::Space::y,at,word());}
  for(unsigned at=physical;at<physical+0x40;++at){initialize(f::Space::x,at,word());initialize(f::Space::y,at,word());}
  initialize(f::Space::x,2,int(physical));initialize(f::Space::y,0x4856c,int(frames));initialize(f::Space::y,0x4856e,int(frames/2));
  for(unsigned offset=0;offset<0x130;++offset){initialize(f::Space::x,context.r[1]+offset,word());initialize(f::Space::y,context.r[4]+offset,word());}
  initialize(f::Space::x,context.r[1]-8,word());
  initialize(f::Space::x,0x484b5,word());initialize(f::Space::x,0x484b7,word());initialize(f::Space::y,0x4847a,word());
  const unsigned callback=kind==0?0x5643a:kind==1?0x56465:0x56430;
  context.r[2]=expanded;context.n[2]=0x24;
  initialize(f::Space::x,context.r[1]+0x23,test%17?word():0);
  initialize(f::Space::x,context.r[1]+0x20,test%3?0xa92:0x50201);
  initialize(f::Space::x,context.r[1]-0x26,word());initialize(f::Space::y,context.r[4]-0x26,word());
  initialize(f::Space::y,context.r[4]+0x111,word());initialize(f::Space::x,context.r[1]-0x40,word());
  initialize(f::Space::y,0x4856d,int(frames-1));initialize(f::Space::y,0x55fda,test%9);
  initialize(f::Space::y,0x4856f,2+(test/6)%6);initialize(f::Space::y,0x48571,(test/36)%4);
  initialize(f::Space::x,0x54139,std::array<f::Word,6>{{0,0x5ff,0x5fe,0x5c0,0x540,0x300}}[(test/6)%6]);
  initialize(f::Space::x,0x1f86,test%7?word():0);initialize(f::Space::x,0x545fd,test%5?0:1);
  initialize(f::Space::x,0x1f50,0x80000);initialize(f::Space::x,0x1f51,0x82000);initialize(f::Space::x,0x46d02,0xbe8);initialize(f::Space::x,0x46d04,0xbf7);
  for(unsigned at=expanded;at<expanded+0x40;++at)initialize(f::Space::x,at,test%11?word():0);
  for(unsigned at=0xb43;at<0xb46;++at){initialize(f::Space::x,at,word());initialize(f::Space::y,at,word());}
  initialize(f::Space::y,0x3a,std::array<f::Word,4>{{0,1,2,3}}[test%4]);
  initialize(f::Space::x,physical,test%4?0x7f0000:0);
  for(unsigned offset=0;offset<frames*4+4;++offset){initialize(f::Space::x,context.r[6]+offset,word());initialize(f::Space::y,context.r[6]+offset,word());initialize(f::Space::x,0xc00+offset,word());}
  for(unsigned offset=0;offset<0x600;++offset){initialize(f::Space::y,0x80000+offset,word());initialize(f::Space::y,0x82000+offset,word());}
  initialize(f::Space::x,0,int(part));initialize(f::Space::y,0,int(partY));initialize(f::Space::y,2,expanded);
  if(test%8==0){
   initialize(f::Space::y,0x3a,0);initialize(f::Space::y,7,0);initialize(f::Space::y,physical+0x30,0);
   initialize(f::Space::y,context.r[4]+0x111,0x400000);initialize(f::Space::x,0x1f86,0x400000);
   initialize(f::Space::y,context.r[4]+0x2b,0);initialize(f::Space::x,context.r[1]+0x2d,0);initialize(f::Space::y,context.r[4]+0x2c,0);initialize(f::Space::y,context.r[4]+0x2d,0);
   const f::Word sign=test%16?1:-1;
   for(unsigned at=0xb43;at<0xb46;++at){initialize(f::Space::x,at,at==0xb43?sign*0x400000:0);initialize(f::Space::y,at,at==0xb43?sign*0x400000:0);}
   initialize(f::Space::x,expanded+0x24,0x400000);initialize(f::Space::x,expanded+0x25,sign*0x200000);initialize(f::Space::x,expanded+0x26,sign*0x200000);
  }
  initialize(f::Space::x,expanded+0x2a,test%4);
  initialize(f::Space::x,part+0x93,test%17?0:1);
  initialize(f::Space::x,part+0x1f,test%13?std::array<int,4>{{0xa58,0xa6b,0xa7f,0x50238}}[test%4]:0x4ffd2);
  initialize(f::Space::x,part+0x20,std::array<int,3>{{0xa92,0xac5,0x50201}}[(test/4)%3]);
  initialize(f::Space::x,part+0x21,std::array<int,4>{{0xa58,0xa6b,0xa7f,0x50238}}[test%4]);
  initialize(f::Space::x,part+0x22,std::array<int,3>{{0xaf1,0xb2b,0x5021d}}[test%3]);
  initialize(f::Space::y,partY+0x1f,std::array<int,4>{{0x46af4,0x46afd,0x46b06,0x46b0f}}[(test/12)%4]);
  initialize(f::Space::y,partY+0x20,std::array<int,3>{{0xb3a,0xb3d,0xb40}}[(test/4)%3]);
  initialize(f::Space::y,partY+0x21,std::array<int,4>{{0x46af4,0x46afd,0x46b06,0x46b0f}}[(test/12)%4]);
  initialize(f::Space::y,partY+0x1d,int((test%9)<<16));initialize(f::Space::x,part-0xa,word());
  initialize(f::Space::x,0x48163,test%2?0:word());initialize(f::Space::y,0x46acf,int(expanded+0x15));initialize(f::Space::y,0x46ace,word());
  for(unsigned at=0xb30;at<0xb43;++at){initialize(f::Space::x,at,word());initialize(f::Space::y,at,word());}
  for(unsigned at=0x46ac9;at<0x46ad0;++at)initialize(f::Space::y,at,word());
  initialize(f::Space::y,0x48570,test%5?0:1);initialize(f::Space::x,6,int(test%3));
  const unsigned saturation=std::array<unsigned,12>{{0x101,0xb62,0x50297,0x502cd,0x50305,0x50328,0x50339,0x5036d,0x50376,0x5037f,0x50388,0x502e6}}[(test/3)%12];
  initialize(f::Space::x,part+0x24,int(saturation));initialize(f::Space::x,part+0x25,saturation==0x50297?64:256);
  initialize(f::Space::y,partY+0x25,saturation==0x50297?0x400c2:0x45b61);
  initialize(f::Space::x,part+0x26,0x40000);initialize(f::Space::y,partY+0x26,int((test%128)<<16));initialize(f::Space::x,part+0x27,0x200000);
  for(unsigned site:{0x500b0u,0x500b4u,0x500b8u,0x500bdu}){dsp.memWriteP(site,site==0x500bd?0x565a00:0);remember(f::Space::x,site);}
  const auto advance=[&](unsigned at,int displacement,unsigned modifier)->std::optional<unsigned>{return dsp_lab::runtime::advanceDsp56300Address24(at,displacement,modifier,dsp_lab::runtime::AddressDirection::add);};
  if(kind==2){
   context.m[6]=frames-1;
   initialize(f::Space::y,0x55fd9,int(frames));initialize(f::Space::y,0x46ac2,test%3?word():0);
   initialize(f::Space::x,part+0x13,test%11?word():0);initialize(f::Space::y,partY+0x13,test%5?int(rng()&0x7fffff):0x400000);
   initialize(f::Space::x,part+9,test%7?0x700:0x6bc);
   for(unsigned i=0;i<frames+4;++i)initialize(f::Space::x,0x4c000+i,word());
  }
  f::Journal writes;auto candidate=context;
  v::Result output;const auto result=v::process(v::Entry(callback),candidate,read,writes,output,advance);
  if(result!=f::Status::applied){std::cerr<<"native rejection kind="<<kind<<" test="<<test<<" status="<<int(result)<<'\n';return 1;}
  for(std::size_t i=0;i<writes.size();++i){const auto&e=*writes.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),context.r[i]);wr(EReg(Reg_M0+i),context.m[i]);wr(EReg(Reg_N0+i),context.n[i]);}
  wr(Reg_X0,unsigned(context.x0));wr(Reg_X1,unsigned(context.x1));wr(Reg_Y0,unsigned(context.y0));wr(Reg_Y1,unsigned(context.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(context.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(context.b)&0xffffffffffffffULL));
  dsp.setPC(callback);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x5645c&&unsigned(dsp.getPC().var)!=0x5645d&&unsigned(dsp.getPC().var)!=0x56482&&steps++<200000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=output.nextEntry){std::cerr<<"watchdog kind="<<kind<<" test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<" expected="<<output.nextEntry<<'\n';return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?f::Space::y:f::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word kind="<<kind<<" test="<<test<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i];const unsigned actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(actual!=wanted){std::cerr<<"register kind="<<kind<<" test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<f::Word,4> wantedWords{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}};for(unsigned i=0;i<4;++i){const auto actual=f::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(actual!=wantedWords[i]){std::cerr<<"data register kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wantedWords[i]<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto actual=accumulator(i?Reg_B:Reg_A),wanted=i?candidate.b:candidate.a;++checks;if(actual!=wanted){std::cerr<<"accumulator kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<" control="<<get(f::Space::y,0x46ace)<<" sr="<<reg(Reg_SR)<<" cut="<<get(f::Space::y,0x46aca)<<" res="<<get(f::Space::y,0x46acc)<<" gain="<<get(f::Space::y,0x46acd)<<" balance="<<get(f::Space::y,0x46ace)<<'\n';return 1;}}
  ++scenarios;
 }
 std::cout<<"PASS actual56430/5643A/56465 joined drive-filter-saturation-filter-output segments scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

#include "virion/ti2_canonical_voice_noise.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace f=virion::ti2::canonical_filter;namespace v=virion::ti2::canonical_voice_noise;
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
 std::mt19937 rng(100009);const auto word=[&](){return f::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0,scenarios=0;
 for(unsigned kind=0;kind<7;++kind)for(unsigned test=0;test<512;++test){
  const unsigned expanded=0x45c80+59*(test%55),part=test%2?0x72040:0xc40,partY=part+(part>=0x4000?0x169:0),frames=64u<<(test%4);
  f::Registers context;context.r={{expanded,part,0x1234,0x2345,partY,0x3456,0xc00,0x4567}};context.m.fill(0xffffff);context.n.fill(0x41);context.m[6]=test%3?frames-1:0xffffff;context.n[6]=2;
  context.x0=word();context.x1=word();context.y0=word();context.y1=word();context.a=f::I(word())*f::unit+unsigned(word())%0x1000000;context.b=f::I(word())*f::unit+unsigned(word())%0x1000000;
  std::map<unsigned,f::Word> expected;
  const auto initialize=[&](f::Space space,unsigned at,f::Word value){put(space,at,value);expected[virion::ti2::wave_cache::key(space,at)]=get(space,at);};
  for(unsigned at=0;at<0x40;++at){initialize(f::Space::x,at,word());initialize(f::Space::y,at,word());}
  for(unsigned offset=0;offset<0x40;++offset){initialize(f::Space::x,expanded+offset,word());initialize(f::Space::y,expanded+offset,word());}
  for(unsigned offset=0;offset<frames+4;++offset){initialize(f::Space::x,0xc00+offset,word());initialize(f::Space::y,0xc00+offset,word());initialize(f::Space::x,0x4c000+offset,word());}
  initialize(f::Space::x,0,part);initialize(f::Space::y,0,partY);initialize(f::Space::x,2,0x50+(test%55)*0x32);initialize(f::Space::y,2,expanded);
  initialize(f::Space::x,part+0x13,test%11?word():0);initialize(f::Space::y,partY+0x13,test%5?int(rng()&0x7fffff):0x400000);
  initialize(f::Space::x,part+0x20,test%3?0xa92:0x50201);initialize(f::Space::x,part+9,test%7?0x700:0x6bc);
  initialize(f::Space::y,expanded+0xd,test%11?word():0);initialize(f::Space::y,0x46ac2,test%3?word():0);
  initialize(f::Space::y,0x55fd9,frames);initialize(f::Space::y,0x4856e,frames/2);initialize(f::Space::x,0x484b7,word());
  if(test<8){
   initialize(f::Space::x,expanded+0xc,std::array<int,8>{{-257,-256,-1,0,1,256,257,-8388608}}[test]);
   initialize(f::Space::y,expanded+0xd,std::array<int,8>{{0,1,-1,0x7fffff,-8388608,0x10000,-0x10000,0x200000}}[test]);
   initialize(f::Space::x,0x4c000,std::array<int,8>{{0,1,-1,0x7fffff,-8388608,0x123456,-0x123456,0x700000}}[test]);
  }
  initialize(f::Space::y,0x16,1);initialize(f::Space::y,0x55fda,6+(test%4));initialize(f::Space::y,0x56267,6+(test/4)%4);
  initialize(f::Space::y,0x28,int(frames));initialize(f::Space::y,0x29,6+(test%4));initialize(f::Space::y,0x4856c,int(frames));initialize(f::Space::y,0x4856d,int(frames-1));initialize(f::Space::y,0x48571,int(test%513));
  const unsigned callback=std::array<unsigned,7>{{0x905,0x4fdf2,0x4fe33,0x530c4,0x530e1,0x530e7,0x530f5}}[kind];
  const auto advance=[](unsigned at,int displacement,unsigned modifier){return dsp_lab::runtime::advanceDsp56300Address24(at,displacement,modifier,dsp_lab::runtime::AddressDirection::add);};
  f::Journal writes;auto candidate=context;const auto result=v::process(v::Entry(callback),candidate,read,writes,advance);
  if(result!=f::Status::applied){std::cerr<<"native rejection kind="<<kind<<" test="<<test<<" status="<<int(result)<<'\n';return 1;}
  for(std::size_t i=0;i<writes.size();++i){const auto&e=*writes.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),context.r[i]);wr(EReg(Reg_M0+i),context.m[i]);wr(EReg(Reg_N0+i),context.n[i]);}
  wr(Reg_X0,unsigned(context.x0));wr(Reg_X1,unsigned(context.x1));wr(Reg_Y0,unsigned(context.y0));wr(Reg_Y1,unsigned(context.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(context.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(context.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,callback);dsp.setPC(0x1ef0);unsigned steps=0;
  while(dsp.getPC().var!=0x1ef2&&steps++<200000)dsp.execInterpreter();
  if(dsp.getPC().var!=0x1ef2){std::cerr<<"watchdog kind="<<kind<<" test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?f::Space::y:f::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word kind="<<kind<<" test="<<test<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i];const unsigned actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(actual!=wanted){std::cerr<<"register kind="<<kind<<" test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<f::Word,4> wantedWords{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}};for(unsigned i=0;i<4;++i){const auto actual=f::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(actual!=wantedWords[i]){std::cerr<<"data register kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wantedWords[i]<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto actual=accumulator(i?Reg_B:Reg_A),wanted=i?candidate.b:candidate.a;++checks;if(actual!=wanted){std::cerr<<"accumulator kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<" control="<<get(f::Space::y,0x46ace)<<" sr="<<reg(Reg_SR)<<" cut="<<get(f::Space::y,0x46aca)<<" res="<<get(f::Space::y,0x46acc)<<" gain="<<get(f::Space::y,0x46acd)<<" balance="<<get(f::Space::y,0x46ace)<<'\n';return 1;}}
  ++scenarios;
 }
 std::cout<<"PASS actual905/4FDF2/4FE33 excitation, noise and vector scheduling calls scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

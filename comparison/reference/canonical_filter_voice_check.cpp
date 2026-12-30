#include "virion/ti2_canonical_filter_voice.hpp"
#include "virion/ti2_analog.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace f=virion::ti2::canonical_filter;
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
 std::mt19937 rng(100004);const auto word=[&](){return f::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0,scenarios=0;
 for(unsigned kind=0;kind<4;++kind)for(unsigned test=0;test<4096;++test){
  const unsigned frames=4u<<(test%6);f::Registers context;
  context.r={{0x100,0x72040,0x4567,0x1234,0x721a9,0x9999,test%3==0?0x78000u:0xc00u,0x8888}};context.m.fill(0xffffff);context.n.fill(0x41);
  context.m[6]=test%2?0xffffff:frames-1;context.m[2]=test%4?0xffffff:frames-1;
#ifdef VIRION_TEST_RAW_AGU
  context.m[6]=std::array<unsigned,6>{{0xffffff,frames-1,0x8000|(frames-1),0x00ffff,0x80ffff,2*frames-1}}[test%6];
  context.m[2]=std::array<unsigned,4>{{0xffffff,frames-1,0x8000|(frames-1),2*frames-1}}[(test/6)%4];
  context.m[0]=std::array<unsigned,6>{{0xffffff,7,0x8007,0x00ffff,0x10007,0x800001}}[(test/24)%6];
#endif
  context.x0=word();context.x1=word();context.y0=word();context.y1=word();context.a=f::I(word())*f::unit+unsigned(word())%0x1000000;context.b=f::I(word())*f::unit+unsigned(word())%0x1000000;
  std::map<unsigned,f::Word> expected;
  const auto remember=[&](f::Space s,unsigned at){expected[virion::ti2::wave_cache::key(s,at)]=get(s,at);};
  const auto initialize=[&](f::Space s,unsigned at,f::Word value){put(s,at,value);remember(s,at);};
  initialize(f::Space::x,context.r[1]+0x20,test%3==0?0x50201:0xa92);
  initialize(f::Space::y,context.r[4]+0x1d,test<128?f::Word(test<<16):word());
  initialize(f::Space::y,0x4856c,int(frames));initialize(f::Space::y,0x4856e,int(frames/2));
  for(unsigned at=0x10;at<=0x14;++at)initialize(f::Space::y,at,word());
  for(unsigned at=0x3a;at<=0x3e;++at)initialize(f::Space::y,at,word());
  for(unsigned at:{0x4au,0x4bu})initialize(f::Space::y,at,word());
  for(unsigned offset=0;offset<frames*4+4;++offset){initialize(f::Space::x,context.r[6]+offset,word());initialize(f::Space::y,context.r[6]+offset,word());}
  for(unsigned site:{0x500b0u,0x500b4u,0x500b8u,0x500bdu}){const unsigned selected=std::array<unsigned,4>{{0x500b0,0x500b4,0x500b8,0x500bd}}[(test/6)%4];dsp.memWriteP(site,site==selected?(test%5==0?0x5e5a00u:0x565a00u):0);remember(f::Space::x,site);}
  if(kind==2){
   for(unsigned at=0;at<0x40;++at){initialize(f::Space::x,at,word());initialize(f::Space::y,at,word());}
   for(unsigned offset=0;offset<0x130;++offset){initialize(f::Space::x,context.r[1]+offset,word());initialize(f::Space::y,context.r[4]+offset,word());}
   initialize(f::Space::x,context.r[1]-0xa,word());
   for(unsigned offset=0;offset<0x40;++offset){initialize(f::Space::x,context.r[0]+offset,word());initialize(f::Space::x,0x45c80+offset,word());}
   for(unsigned at=0x46ac9;at<=0x46acf;++at)initialize(f::Space::y,at,word());
   initialize(f::Space::y,0x4847a,word());initialize(f::Space::y,2,0x45c80);initialize(f::Space::x,0x484b7,word());
   initialize(f::Space::x,context.r[1]+0x20,test%3==0?0x50201:0xa92);initialize(f::Space::y,context.r[4]+0x1d,f::Word((test%9)<<16));
   initialize(f::Space::y,context.r[4]+0x26,test<128?f::Word(test<<16):word());
   // The original table RAM is current mutable data, including signed values.
   if(test%3==0)for(unsigned at=0x5ba8a;at<=0x5baca;++at)initialize(f::Space::y,at,word());
  }
  virion::ti2::AnalogState legacyState;virion::ti2::AnalogCoefficients legacyControls;std::array<f::Word,128> legacyOutput{};
  if(kind==3){
   initialize(f::Space::x,context.r[1]+0x20,0xa92);initialize(f::Space::y,context.r[4]+0x1d,f::Word((5+(test%4))<<16));
   initialize(f::Space::y,0x4a,0);initialize(f::Space::y,0x4b,0);context.r[6]=0xc00;context.m[6]=frames-1;context.m[2]=0xffffff;
   for(unsigned i=0;i<5;++i)legacyState.value[i]=get(f::Space::y,0x10+i);
   legacyControls={context.y0,context.y1,get(f::Space::y,0x3a),get(f::Space::y,0x3b),get(f::Space::y,0x3c),get(f::Space::y,0x3d),0};
   const unsigned selected=std::array<unsigned,4>{{0x500b0,0x500b4,0x500b8,0x500bd}}[test%4];
   for(unsigned site:{0x500b0u,0x500b4u,0x500b8u,0x500bdu}){dsp.memWriteP(site,site==selected?0x565a00u:0);remember(f::Space::x,site);}
   for(unsigned i=0;i<frames;++i)legacyOutput[i]=legacyState.step(get(f::Space::y,context.r[6]+i),legacyControls,1+test%4);
  }
  const auto advance=[&](unsigned at,int displacement,unsigned modifier)->std::optional<unsigned>{
#ifdef VIRION_TEST_RAW_AGU
   return dsp_lab::runtime::advanceDsp56300Address24(at,displacement,modifier,dsp_lab::runtime::AddressDirection::add);
#else
   if(modifier==0xffffff)return (at+unsigned(displacement))&0xffffffu;
   if(modifier==frames-1)return dsp_lab::runtime::advanceCircularAddress24(at,displacement,{frames,frames-1},dsp_lab::runtime::AddressDirection::add);
   return {};
#endif
  };
  f::Journal writes;auto candidate=context;
  const auto result=kind==2?f::processMoog(candidate,read,writes,advance):kind==1?f::selectMoogTap(candidate,read,writes,advance):f::processMoogCore(candidate,read,writes,advance);
  if(result!=f::Status::applied){std::cerr<<"native rejection kind="<<kind<<" test="<<test<<" status="<<int(result)<<'\n';return 1;}
  for(std::size_t i=0;i<writes.size();++i){const auto&e=*writes.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),context.r[i]);wr(EReg(Reg_M0+i),context.m[i]);wr(EReg(Reg_N0+i),context.n[i]);}
  wr(Reg_X0,unsigned(context.x0));wr(Reg_X1,unsigned(context.x1));wr(Reg_Y0,unsigned(context.y0));wr(Reg_Y1,unsigned(context.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(context.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(context.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,kind==2?0x4ffd2:kind==1?0x5013a:0x50073);dsp.setPC(0x1ef0);unsigned steps=0;
  while(dsp.getPC().var!=0x1ef2&&steps++<200000)dsp.execInterpreter();
  if(dsp.getPC().var!=0x1ef2){std::cerr<<"watchdog kind="<<kind<<" test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?f::Space::y:f::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word kind="<<kind<<" test="<<test<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  if(kind==3){for(unsigned i=0;i<frames;++i){++checks;if(get(f::Space::x,context.r[6]+i)!=legacyOutput[i]){std::cerr<<"legacy AnalogState output test="<<test<<" sample="<<i<<'\n';return 1;}}for(unsigned i=0;i<5;++i){++checks;if(get(f::Space::y,0x10+i)!=legacyState.value[i]){std::cerr<<"legacy AnalogState history test="<<test<<" index="<<i<<'\n';return 1;}}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i];const unsigned actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(actual!=wanted){std::cerr<<"register kind="<<kind<<" test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<f::Word,4> wantedWords{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}};for(unsigned i=0;i<4;++i){const auto actual=f::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(actual!=wantedWords[i]){std::cerr<<"data register kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wantedWords[i]<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto actual=accumulator(i?Reg_B:Reg_A),wanted=i?candidate.b:candidate.a;++checks;if(actual!=wanted){std::cerr<<"accumulator kind="<<kind<<" test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  ++scenarios;
 }
 std::cout<<"PASS canonical Moog core/tap selector scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

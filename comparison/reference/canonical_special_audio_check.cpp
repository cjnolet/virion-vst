#include "virion/ti2_canonical_program_supervisor.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_program_supervisor;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream stream(argv[1]);unsigned area,address,value;while(stream>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!stream.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){if(!dsp.writeReg(reg,TReg24(value&0xffffffu)))throw std::runtime_error("register write");};
 const auto reg=[&](EReg reg){TReg24 value;if(!dsp.readReg(reg,value))throw std::runtime_error("register read");return unsigned(value.var);};
 std::mt19937 random(0x53e1401);const auto word=[&](){return int(dsp_lab::sign_extend(random()&0xffffffu,24));};
 std::vector<int> x(0xc0000),y(0x20000),code(0x20000),expectedX(x.size()),expectedY(y.size()),expectedCode(code.size());
 using Journal=dsp_lab::runtime::LatestWriteJournal<int,unsigned,2048>;auto journal=std::make_unique<Journal>();std::uint64_t checks=0,scenarios=0;
 for(unsigned test=0;test<256;++test){
  const unsigned entry=std::array<unsigned,3>{{0x53e34,0x53e14,0xe65}}[test%3];
  p::Registers input;input.m.fill(0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  // Alternate linear, single-correction and multiple-mask addressing. Ring
  // ends force actual wrap; overlapping external owners exercise prefetch.
  const unsigned source=(test/3)%2?0x71000:0x1000;
  const unsigned destination=test%8==0?source:0x70000;
  input.r[0]=test%8==0?0:4;input.r[6]=source+0x3e;
  if(test&1){input.m[0]=0x7f;input.m[6]=0x3f;}else if(test&2){input.m[0]=0x807f;input.m[6]=0x803f;}
  const bool wideCount=test%64<2;
  const unsigned frames=wideCount?0x10000+test%2:test%17;
  const unsigned clearCount=test%13==0?0:wideCount?32:2*frames+2;
  if(wideCount){input.m[0]=0x7f;input.m[6]=0x3f;}
  for(unsigned at=0;at<0x100;++at){put(MemArea_Y,source+at,word());put(MemArea_X,destination+at,word());}
  put(MemArea_X,0x55247,int(destination));put(MemArea_X,0x54139,test%4==0?-3:int(test%4));put(MemArea_Y,0x26,int(frames));put(MemArea_Y,0x22,int(clearCount));
  put(MemArea_X,0x1f50,int(source+0x3e));put(MemArea_X,0x1f51,int(source+0x20));put(MemArea_X,0x1f3c,word());put(MemArea_X,0x1f49,word());put(MemArea_X,0x1f48,word());put(MemArea_X,0x1f3e,int(test%3)-1);put(MemArea_Y,0x28,word());
  put(MemArea_X,0x55c5e,word());put(MemArea_Y,0x29,0);put(MemArea_Y,0x48,word());put(MemArea_X,0x53c5d,0x70000);put(MemArea_X,0x54132,0x70000);
  for(unsigned i=0;i<7;++i)put(MemArea_Y,0x4f000+i,word());put(MemArea_Y,0x4f002,int(clearCount));put(MemArea_Y,0x4f006,int(frames));
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_N0+i),input.n[i]);wr(EReg(Reg_M0+i),input.m[i]);}
  wr(Reg_X0,unsigned(input.x0));wr(Reg_X1,unsigned(input.x1));wr(Reg_Y0,unsigned(input.y0));wr(Reg_Y1,unsigned(input.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);
  for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i){y[i]=get(MemArea_Y,i);code[i]=get(MemArea_P,i);}expectedX=x;expectedY=y;expectedCode=code;
  const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
  auto native=input;journal->clear();p::Reject calls;const auto result=p::process(entry,native,read,*journal,calls);
  if(!result){std::cerr<<"rejected test="<<test<<" status="<<int(result.status)<<" at="<<std::hex<<result.endpoint<<'\n';return 1;}
  for(unsigned i=0;i<journal->size();++i){const auto e=*journal->at(i);const auto area=e.address>>24,at=e.address&0xffffffu;(area==2?expectedCode:area==1?expectedY:expectedX).at(at)=e.value;}
  dsp.setPC(0x1ef0);unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<2000000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ef2)throw std::runtime_error("watchdog");
  const auto check=[&](EMemArea area,unsigned at,int predicted){++checks;const auto actual=get(area,at);if(actual!=predicted){std::cerr<<"memory test="<<test<<" entry="<<std::hex<<entry<<" area="<<unsigned(area)<<" address="<<at<<" native="<<predicted<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}};
  for(unsigned i=0;i<x.size();++i)check(MemArea_X,i,expectedX[i]);for(unsigned i=0;i<y.size();++i){check(MemArea_Y,i,expectedY[i]);check(MemArea_P,i,expectedCode[i]);}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){++checks;const auto wanted=bank==0?native.r[i]:bank==1?native.n[i]:native.m[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_N0:Reg_M0)+i));if(actual!=wanted){std::cerr<<"register test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};for(unsigned i=0;i<4;++i){++checks;if(data[i]!=int(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24)))throw std::runtime_error("data register mismatch");}
  for(unsigned i=0;i<2;++i){++checks;TReg56 value;dsp.readReg(i?Reg_B:Reg_A,value);const auto actual=dsp_lab::sign_extend(value.var,56),wanted=i?native.b:native.a;if(actual!=wanted){std::cerr<<"accumulator test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  TReg5 sc;if(!dsp.readReg(Reg_SC,sc)||unsigned(sc.var)||reg(Reg_SP)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7)throw std::runtime_error("stack/loop return mismatch");++scenarios;
 }
 std::cout<<"PASS uncut P53E34/P53E14 and supervisor E65 special audio, circular/linear/aliased RAM, full physical P/X/Y and registers scenarios="<<scenarios<<" checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

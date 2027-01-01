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
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,8192>;auto journal=std::make_unique<Journal>();std::uint64_t checks=0,scenarios=0;
 for(unsigned test=0;test<256;++test){
  const unsigned entry=test%4==3?0x5cc9f:0x5cc42;
  p::Registers input;input.m.fill(0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  if(test&1)input.m[0]=input.m[2]=0x7ff;if(test&2)input.m[6]=0xbff;
  std::array<std::array<int,63>,3> programs;const std::array<unsigned,3> roots{{0x70000,0x70100,0x70200}};
  const unsigned loaded=test%3;const int old=test&4?0x70000:0;
  for(unsigned row=0;row<3;++row){auto& values=programs[row];for(auto& value:values)value=word();values[1]=row<2?int(roots[row+1]):0;values[6]=row==0?int(test%5):row==1?int(test%12):int((test*7)%16);values[0x18]=int(0x78000+row*0x1000);values[0x19]=int(0x78600+row*0x1000);if(!row&&old){values[0x18]=0x1000;values[0x19]=0x1600;}for(unsigned i=0;i<values.size();++i)put(MemArea_X,roots[row]+i,values[i]);}
  for(unsigned i=0;i<programs[loaded].size();++i)put(MemArea_X,0x1f38+i,programs[loaded][i]);
  put(MemArea_X,6,0);put(MemArea_X,0x54131,0x70000);put(MemArea_X,0x54133,int(roots[loaded]));put(MemArea_X,0x54132,test&32?old:int(roots[loaded]));
  put(MemArea_X,0x5cc3e,old);put(MemArea_X,0x5cc3f,word());put(MemArea_X,0x5cc40,test%8==4?0x79000:0x77000);put(MemArea_X,0x5cc41,0x77600);
  put(MemArea_X,0x55248,std::array<int,4>{{0,0x3fffff,0x400000,0x500000}}[(test/16)%4]);
  for(unsigned i=0;i<0xc04;++i)put(MemArea_Y,0x1000+i,word());for(unsigned i=0;i<0x5004;++i)put(MemArea_X,0x77000+i,word());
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
 std::cout<<"PASS uncut P5CC42/P5CC9F source-buffer ownership, actual program scan and selection, circular/linear/aliased copies, full physical P/X/Y and registers scenarios="<<scenarios<<" checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

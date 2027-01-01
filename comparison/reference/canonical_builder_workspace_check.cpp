#include "virion/ti2_canonical_builder_workspace.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_builder_workspace;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream stream(argv[1]);unsigned area,address,value;while(stream>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!stream.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){if(!dsp.writeReg(reg,TReg24(value&0xffffffu)))throw std::runtime_error("register write");};
 const auto reg=[&](EReg reg){TReg24 value;if(!dsp.readReg(reg,value))throw std::runtime_error("register read");return unsigned(value.var);};
 std::mt19937 random(0x53e1401);const auto word=[&](){return int(dsp_lab::sign_extend(random()&0xffffffu,24));};
 std::vector<int> x(0xc0000),y(0x20000),code(0x20000),expectedX(x.size()),expectedY(y.size()),expectedCode(code.size());
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,8192>;auto journal=std::make_unique<Journal>();std::uint64_t checks=0,scenarios=0,allocations=0,resets=0;
 for(unsigned test=0;test<512;++test){
  const unsigned entry=test&16?0x551cc:0x5520d;
  p::Registers input;input.m.fill(test&128?0x12ffff:0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  put(MemArea_X,0x550a9,test%3?0:word());
  put(MemArea_X,0x53b03,0x53983);put(MemArea_X,0x53b04,test&8?0x53987:0x53985);put(MemArea_X,0x53b05,0x53b03);
  put(MemArea_X,0x53b06,0x10000+(test&8?512:0));put(MemArea_X,0x53983,0x80000);put(MemArea_X,0x53984,0x10000);put(MemArea_X,0x53985,0xa0000);put(MemArea_X,0x53986,512);
  for(unsigned at:{0x57da3u,0x57e30u,0x1f8cu,0x1f8du,0x1f8eu,0x1f97u,0x1f98u,0x1f99u,0x1f9bu,0x54d04u,0x54d05u,0x54d06u,0x54d08u,0x54dbau,0x54dbbu,0x54dbcu})put(MemArea_X,at,word());
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_N0+i),input.n[i]);wr(EReg(Reg_M0+i),input.m[i]);}
  wr(Reg_X0,unsigned(input.x0));wr(Reg_X1,unsigned(input.x1));wr(Reg_Y0,unsigned(input.y0));wr(Reg_Y1,unsigned(input.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);
  for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i){y[i]=get(MemArea_Y,i);code[i]=get(MemArea_P,i);}expectedX=x;expectedY=y;expectedCode=code;
  const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
  auto native=input;journal->clear();const auto result=p::process(entry==0x551cc?p::Entry::initialize551CC:p::Entry::reset5520D,native,read,*journal);
  if(result!=p::Status::applied){std::cerr<<"rejected test="<<test<<" entry="<<std::hex<<entry<<" status="<<int(result)<<'\n';return 1;}
  if(journal->latest(0x53b06)){++allocations;if(journal->latest(0x53b06)!=x[0x53b06]-4808)throw std::runtime_error("workspace allocation total");}else ++resets;
  const unsigned stop=0x1ef2;
  for(unsigned i=0;i<journal->size();++i){const auto e=*journal->at(i);const auto area=e.address>>24,at=e.address&0xffffffu;(area==2?expectedCode:area==1?expectedY:expectedX).at(at)=e.value;}
  dsp.setPC(0x1ef0);unsigned steps=0;if(stop==entry){dsp.execInterpreter();dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=stop&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("watchdog");
  const auto check=[&](EMemArea area,unsigned at,int predicted){++checks;const auto actual=get(area,at);if(actual!=predicted){std::cerr<<"memory test="<<test<<" entry="<<std::hex<<entry<<" area="<<unsigned(area)<<" address="<<at<<" native="<<predicted<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}};
  for(unsigned i=0;i<x.size();++i)check(MemArea_X,i,expectedX[i]);for(unsigned i=0;i<y.size();++i){check(MemArea_Y,i,expectedY[i]);check(MemArea_P,i,expectedCode[i]);}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){++checks;const auto wanted=bank==0?native.r[i]:bank==1?native.n[i]:native.m[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_N0:Reg_M0)+i));if(actual!=wanted){std::cerr<<"register test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};for(unsigned i=0;i<4;++i){++checks;if(data[i]!=int(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24)))throw std::runtime_error("data register mismatch");}
  for(unsigned i=0;i<2;++i){++checks;TReg56 value;dsp.readReg(i?Reg_B:Reg_A,value);const auto actual=dsp_lab::sign_extend(value.var,56),wanted=i?native.b:native.a;if(actual!=wanted){std::cerr<<"accumulator test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  TReg5 sc;if(!dsp.readReg(Reg_SC,sc)||unsigned(sc.var)!=0||reg(Reg_SP)!=0||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop return mismatch");++scenarios;
 }
 if(!allocations||!resets)throw std::runtime_error("missing workspace branch");
 std::cout<<"PASS native builder workspace551CC/5520D real high allocations, fragmented free-table selection, pool cursors and full returned scratch; full physical P/X/Y and R/N/M/data/accumulators scenarios="<<scenarios<<" allocating_calls="<<allocations<<" reset_calls="<<resets<<" checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

#include "virion/ti2_canonical_quality.hpp"
#include "virion/ti2_canonical_program_supervisor.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_quality;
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
 for(unsigned test=0;test<960;++test){
  const unsigned entry=std::array<unsigned,15>{{0x54a35,0x54a39,0x54a59,0x54ab6,0x54adb,0x54ae2,0x54b0c,0x54b1e,0x56268,0x56274,0x4f8bb,0x4f8cb,0x4f8e2,0x4f8f4,0x4f90d}}[(test/16)%15];
  p::Registers input;input.m.fill(0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  if(entry!=0x54a35&&entry!=0x54a39&&entry!=0x54a59)input.m[0]=std::array<unsigned,4>{{0xffffff,0x7ff,0x1ff,0xbff}}[test%4];
  input.m[2]=std::array<unsigned,3>{{0xffffff,0x1ff,0x807f}}[test%3];
  input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  const auto coordinate=std::array<int,9>{{0,-1,1,0xb0000,0x120000,0x1d0000,0x280000,0x300000,0x7fffff}}[(test/3)%9];
  if(test%4)input.a=p::I(std::clamp(coordinate+int(test%3)-1,-8388608,8388607))*0x1000000+(test%31?0:0x800000);
  const int overrideWord=test%5?0:word();
  put(MemArea_X,0x54a2f,overrideWord);put(MemArea_X,0x54a2c,word());put(MemArea_X,0x54a2d,test%7?word():overrideWord?overrideWord:virion::ti2::wave_cache::transfer(input.a));
  put(MemArea_X,0x54a2e,word());put(MemArea_X,0x54ab3,int(test%4));put(MemArea_X,0x54ab4,int((test/4)%4));put(MemArea_X,0x54ab5,test%2?0:word());put(MemArea_X,0x5412e,word());put(MemArea_X,0x545fd,test%3?0:word());
  put(MemArea_X,0x54143,word());put(MemArea_X,0x54144,std::array<int,4>{{0,-0x10000,1,int(2+test%31)}}[test%4]);put(MemArea_X,0x548d8,test%2?0:word());put(MemArea_X,0x56267,word());
  put(MemArea_Y,0x2b,6+int(test%4));put(MemArea_Y,0x2a,1<<unsigned(6+test%4));put(MemArea_Y,0x16,1);put(MemArea_Y,0x34,word());
  put(MemArea_Y,0x46a5a,test%3?word():get(MemArea_Y,0x469ca+2*(test%2)));put(MemArea_Y,0x46a5b,word());put(MemArea_Y,0x46a5c,word());put(MemArea_Y,0x46a5d,std::array<int,6>{{0,1,2,64,128,-1}}[test%6]);put(MemArea_Y,0x46a5e,word());
  for(unsigned at:{0x4a3u,0x4a9u,0x4aau})put(MemArea_P,at,word());
  put(MemArea_X,0x49236,int((test+test/16)%56));
  for(unsigned slot=0;slot<55;++slot)for(unsigned offset:{0x15u,0x16u,0x18u,0x23u,0x26u}){put(MemArea_X,0x50+0x32*slot+offset,word());put(MemArea_Y,0x50+0x32*slot+offset,word());}
  if(entry==0x4f8bb||entry==0x4f8e2)input.a=test%2?0x10000LL*0x1000000:0;
  if(entry==0x54a59){input.r[0]=std::array<unsigned,3>{{0x54a7b,0x54a8f,0x54aa6}}[test%3];put(MemArea_X,0x54a2c,virion::ti2::wave_cache::transfer(input.a));}
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_N0+i),input.n[i]);wr(EReg(Reg_M0+i),input.m[i]);}
  wr(Reg_X0,unsigned(input.x0));wr(Reg_X1,unsigned(input.x1));wr(Reg_Y0,unsigned(input.y0));wr(Reg_Y1,unsigned(input.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);
  for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i){y[i]=get(MemArea_Y,i);code[i]=get(MemArea_P,i);}expectedX=x;expectedY=y;expectedCode=code;
  const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
  auto native=input;journal->clear();virion::ti2::canonical_program_supervisor::Reject dependencies;
  virion::ti2::canonical_program_supervisor::Machine<decltype(read),Journal,decltype(dependencies)> bound{read,*journal,native,dependencies};
  if(!bound.external(entry)){const auto failure=bound.result();std::cerr<<"supervisor binding test="<<test<<" entry="<<std::hex<<entry<<" status="<<int(failure.status)<<" endpoint="<<failure.endpoint<<'\n';return 1;}
  auto direct=input;auto directWrites=std::make_unique<Journal>();const auto result=p::process(entry,direct,read,*directWrites);
  if(!result){std::cerr<<"rejected test="<<test<<" entry="<<std::hex<<entry<<" status="<<int(result.status)<<" missing="<<result.missingEntry<<'\n';return 1;}
  if(direct.r!=native.r||direct.n!=native.n||direct.m!=native.m||direct.x0!=native.x0||direct.x1!=native.x1||direct.y0!=native.y0||direct.y1!=native.y1||direct.a!=native.a||direct.b!=native.b||directWrites->size()!=journal->size())throw std::runtime_error("direct/bound result mismatch");
  for(unsigned i=0;i<journal->size();++i){const auto a=*journal->at(i),b=*directWrites->at(i);if(a.address!=b.address||a.value!=b.value)throw std::runtime_error("direct/bound publication mismatch");}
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
 std::cout<<"PASS canonical load/quality profiles, graph span/cooldown/target, maximum work, actual oscillator code publication and physical refresh; full physical P/X/Y and R/N/M/data/accumulators scenarios="<<scenarios<<" checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

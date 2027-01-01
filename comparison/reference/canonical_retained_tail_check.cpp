#include "virion/ti2_canonical_quality.hpp"
#include "virion/ti2_canonical_program_supervisor.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <algorithm>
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
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,8192>;auto journal=std::make_unique<Journal>();std::uint64_t checks=0,scenarios=0,physicalInitializations=0,joinedPhysical=0,extraWork=0;
 for(unsigned test=0;test<768;++test){
  const unsigned entry=std::array<unsigned,6>{{0x5442f,0x54667,0x54619,0x54624,0x545fe,0x541fe}}[(test/16)%6];
  p::Registers input;input.m.fill(test&128?0x12ffff:0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  input.r[7]=0x4a800+test%512;input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  for(unsigned at=0x1f38;at<0x1f8c;++at)put(MemArea_X,at,0);
  for(unsigned slot=0;slot<2;++slot)for(unsigned at=0;at<0x3f;++at)put(MemArea_X,0x70000+0x200*slot+at,0);
  for(unsigned at:{0x54131u,0x54132u,0x54133u})put(MemArea_X,at,0x70000);
  put(MemArea_X,0x545fb,std::array<int,5>{{-1,0,0x70000,0x1f38,0x70200}}[test%5]);put(MemArea_X,0x545fc,word());put(MemArea_X,0x545fd,0);
  const int state=std::array<int,4>{{0x20000,0x50000,0x60000,0x80000}}[test%4];
  put(MemArea_X,0x1f3b,state);put(MemArea_X,0x1f6f,test&8?0:1);put(MemArea_X,0x1f39,test&4?0:0x70200);
  put(MemArea_X,0x1f45,test%3?0x75000:0);put(MemArea_X,0x54147,test&1?1:0);put(MemArea_X,0x5412d,17);put(MemArea_X,0x1f6d,test&2?1:0);
  put(MemArea_X,0x1f64,0x71000);put(MemArea_X,0x71000,0xe1e);put(MemArea_X,0x1f6a,0x72000);put(MemArea_X,0x72000,0xe85);
  put(MemArea_X,0x1f67,0x73000);put(MemArea_X,0x1f68,1);put(MemArea_X,0x73000,0xf60);
  for(unsigned at=0;at<0x15;++at)put(MemArea_X,0x75000+at,0);
  put(MemArea_X,0x75000,0x70000);put(MemArea_X,0x75007,0x20000);put(MemArea_X,0x75008,0x20000);put(MemArea_X,0x75011,0x73000);
  put(MemArea_X,0x53b03,0x76000);put(MemArea_X,0x53b04,0x76002);put(MemArea_X,0x53b06,0x1000);put(MemArea_X,0x76000,0x77000);put(MemArea_X,0x76001,0x1000);
  put(MemArea_X,0x1f5b,std::array<int,4>{{0,0x10000,0x400000,0x400001}}[(test/4)%4]);put(MemArea_X,0x1f57,test&16?0:0x10000);
  put(MemArea_X,0x5412e,test&32?0:1);put(MemArea_X,0x54144,test&64?1:0);put(MemArea_X,0x548de,test&1?0:0x10000);
  put(MemArea_X,0x5524a,0);put(MemArea_Y,0x55247,0x4a000);put(MemArea_X,0x55249,test&256?0:0x400000);
  put(MemArea_X,0x54a2f,0);put(MemArea_X,0x54a2d,0);put(MemArea_X,0x54ab3,0);put(MemArea_X,0x54ab4,0);put(MemArea_X,0x54ab5,1);
  put(MemArea_X,0x548d4,std::array<int,4>{{0x100000,0x180000,0x280000,0x380000}}[test%4]);put(MemArea_X,0x548d8,0);
  put(MemArea_X,0x548d6,0x400000);put(MemArea_X,0x5413a,0x100000);put(MemArea_X,0x5413b,0x600);put(MemArea_X,0x5413c,0x100000);put(MemArea_X,0x54143,0);
  put(MemArea_X,0x53c5d,0);put(MemArea_X,0x55c5e,word());put(MemArea_X,0x548d2,word());put(MemArea_X,0x548d3,word());put(MemArea_X,0x548dd,word());put(MemArea_X,0x54b6f,word());
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x28,64);put(MemArea_Y,0x29,6);put(MemArea_Y,0x2b,6);put(MemArea_Y,0x2a,64);put(MemArea_Y,0x53eba,0);
  put(MemArea_X,0x49236,0);put(MemArea_Y,0x46a5d,1);put(MemArea_Y,0x46a5a,0);
  if((test&256)&&entry!=0x541fe){
   constexpr unsigned part=0x82040,partY=0x821a9;
   put(MemArea_X,0x1f3a,0x100000);put(MemArea_X,0x1f76,part);
   for(unsigned at=0;at<0x167;++at){put(MemArea_X,part-0x40+at,0);put(MemArea_Y,partY-0x40+at,0);}
   put(MemArea_X,part+0x111,0x20000);
   for(unsigned lane=0;lane<3;++lane)put(MemArea_X,part-0x26+8*lane,0x4f51a);
   put(MemArea_X,part+0xb2,test&1?1:0);
   for(unsigned field:{0xb4u,0xb6u,0xb8u,0xbcu,0xbeu,0xc0u})put(MemArea_X,part+field,test&2?0x4fc97:0x101);
   put(MemArea_X,0xb59+0x30,0);put(MemArea_Y,0xb59+0x30,-1);
  }
  if(entry==0x541fe){input.r[1]=0x70000;put(MemArea_X,0x1f3a,0);put(MemArea_X,0x1f3b,state);}
  for(unsigned slot=0;slot<2;++slot)for(unsigned at=0;at<0x3f;++at)put(MemArea_X,0x70000+0x200*slot+at,get(MemArea_X,0x1f38+at));
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_N0+i),input.n[i]);wr(EReg(Reg_M0+i),input.m[i]);}
  wr(Reg_X0,unsigned(input.x0));wr(Reg_X1,unsigned(input.x1));wr(Reg_Y0,unsigned(input.y0));wr(Reg_Y1,unsigned(input.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);
  for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i){y[i]=get(MemArea_Y,i);code[i]=get(MemArea_P,i);}expectedX=x;expectedY=y;expectedCode=code;
  const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
  auto native=input;journal->clear();p::Reject dependencies;virion::ti2::canonical_registers::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto result=p::process(entry,native,read,*journal,dependencies,&stack,0x12345);
  allocation_probe::trackAllocations=false;if(allocation_probe::allocations)throw std::runtime_error("native allocation");
  if(!result){std::cerr<<"rejected test="<<test<<" entry="<<std::hex<<entry<<" status="<<int(result.status)<<" endpoint="<<result.endpoint<<'\n';return 1;}
  const bool tail=entry==0x54619||entry==0x54624||entry==0x545fe;const unsigned stop=tail?0x5385f:0x1ef2;
  if(result.nextEntry!=(tail?0x5385fu:0u))throw std::runtime_error("wrong native continuation");
  if(journal->latest(0x1f8b).value_or(0)>0){++physicalInitializations;if(tail)++joinedPhysical;}
  if(journal->latest(0x545fc).value_or(0)>0)++extraWork;
  for(unsigned i=0;i<journal->size();++i){const auto e=*journal->at(i);const auto area=e.address>>24,at=e.address&0xffffffu;(area==2?expectedCode:area==1?expectedY:expectedX).at(at)=e.value;}
  dsp.setPC(0x1ef0);unsigned steps=0;if(stop==entry){dsp.execInterpreter();dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=stop&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("watchdog");
  const auto check=[&](EMemArea area,unsigned at,int predicted){++checks;const auto actual=get(area,at);if(actual!=predicted){std::cerr<<"memory test="<<test<<" entry="<<std::hex<<entry<<" area="<<unsigned(area)<<" address="<<at<<" native="<<predicted<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}};
  for(unsigned i=0;i<x.size();++i)check(MemArea_X,i,expectedX[i]);for(unsigned i=0;i<y.size();++i){check(MemArea_Y,i,expectedY[i]);check(MemArea_P,i,expectedCode[i]);}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){++checks;const auto wanted=bank==0?native.r[i]:bank==1?native.n[i]:native.m[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_N0:Reg_M0)+i));if(actual!=wanted){std::cerr<<"register test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};for(unsigned i=0;i<4;++i){++checks;if(data[i]!=int(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24)))throw std::runtime_error("data register mismatch");}
  for(unsigned i=0;i<2;++i){++checks;TReg56 value;dsp.readReg(i?Reg_B:Reg_A,value);const auto actual=dsp_lab::sign_extend(value.var,56),wanted=i?native.b:native.a;if(actual!=wanted){std::cerr<<"accumulator test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  TReg5 sc;if(!dsp.readReg(Reg_SC,sc)||unsigned(sc.var)!=(tail?1u:0u)||reg(Reg_SP)!=(tail?1u:0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop return mismatch");++scenarios;
 }
 if(!physicalInitializations||!joinedPhysical||!extraWork)throw std::runtime_error("missing declared branch");
 std::cout<<"PASS native retained program tail, extra-work allocation/initialization/scheduling and profile binding through authentic5385F; full physical P/X/Y and R/N/M/data/accumulators scenarios="<<scenarios<<" physical_initializations="<<physicalInitializations<<" joined_physical="<<joinedPhysical<<" extra_work="<<extraWork<<" native_allocations=0 checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

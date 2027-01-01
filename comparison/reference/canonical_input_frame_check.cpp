#include "virion/ti2_canonical_input_frame.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_input_frame;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream stream(argv[1]);unsigned area,address,value;while(stream>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!stream.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){if(!dsp.writeReg(reg,TReg24(value&0xffffffu)))throw std::runtime_error("register write");};
 const auto reg=[&](EReg reg){TReg24 value;if(!dsp.readReg(reg,value))throw std::runtime_error("register read");return unsigned(value.var);};
 std::mt19937 random(0x53e1401);const auto word=[&](){return int(dsp_lab::sign_extend(random()&0xffffffu,24));};
 std::vector<int> x(0xc0000),y(0x20000),code(0x20000),expectedX(x.size()),expectedY(y.size()),expectedCode(code.size());
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,8192>;auto journal=std::make_unique<Journal>();std::uint64_t checks=0,scenarios=0,active=0,disabled=0,excluded=0,constant=0,ramp=0,nonzero=0;
 for(unsigned test=0;test<768;++test){
  const unsigned entry=test&16?0x55435:0x5213e;
  p::Registers input;input.m.fill(test&128?0x12ffff:0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  input.m[6]=std::array<unsigned,4>{{0xffffff,0x1fff,0x3f,0x1ff}}[test%4];
  input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  put(MemArea_Y,0x48293,test%7?0:word());
  const int gain=std::array<int,6>{{0,0x100000,0x400000,0x7fffff,-1,-0x400000}}[(test/4)%6];put(MemArea_X,0x48299,gain);
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x27,int(test%3));put(MemArea_Y,0xe,word());
  for(unsigned channel=0;channel<2;++channel){
   const unsigned descriptor=channel?0x51ec9:0x51ec4;
   // Actual descriptor callback and coefficient identity remain firmware data.
   const unsigned coefficient=unsigned(get(MemArea_X,descriptor+2))&0xffffffu;
   if(coefficient>=x.size())throw std::runtime_error("descriptor coefficient address");
   const int factor=std::array<int,4>{{0x100000,0x400000,0x7fffff,-0x200000}}[(test+channel)%4];put(MemArea_X,coefficient,factor);
   put(MemArea_X,descriptor+1,channel?0x49100:0x49000);put(MemArea_X,descriptor+3,test&4?1:0);
   const int target=dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({2*p::I(gain)*factor,0})[0];
   put(MemArea_X,channel?0x4829d:0x4829c,test&8?word():target);
  }
  for(unsigned i=0;i<132;++i)put(MemArea_X,0x4c200+i,word());
  for(unsigned i=0;i<320;++i)put(MemArea_X,0x49000+i,word());
  if(entry==0x55435){input.r[1]=0x741ff;input.m[1]=test&1?0xff:0xffffff;const unsigned at=test&1?0x74100:0x74200;put(MemArea_X,at,0x49300);}
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_N0+i),input.n[i]);wr(EReg(Reg_M0+i),input.m[i]);}
  wr(Reg_X0,unsigned(input.x0));wr(Reg_X1,unsigned(input.x1));wr(Reg_Y0,unsigned(input.y0));wr(Reg_Y1,unsigned(input.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);
  for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i){y[i]=get(MemArea_Y,i);code[i]=get(MemArea_P,i);}expectedX=x;expectedY=y;expectedCode=code;
  const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
  auto native=input;journal->clear();p::Result result;
  if(entry==0x55435){const auto status=virion::ti2::canonical_input_mixer::process(entry,native,read,*journal);using S=virion::ti2::canonical_input_mixer::Status;result.status=status==S::applied?p::Status::applied:status==S::missingWord?p::Status::missingWord:status==S::capacity?p::Status::capacity:status==S::invalidAddress?p::Status::invalidAddress:p::Status::unsupportedCall;}
  else result=p::process(native,read,*journal);
  if(!result){std::cerr<<"rejected test="<<test<<" entry="<<std::hex<<entry<<" status="<<int(result.status)<<" endpoint="<<result.endpoint<<'\n';return 1;}
  if(entry==0x5213e){
   if(x[0x48293])++excluded;else if(!x[0x48299])++disabled;else {
    ++active;if(native.m[6]!=input.m[6]||native.n[6]!=2)throw std::runtime_error("input return modifier");
    for(unsigned at:{0x4829cu,0x4829du}){const auto target=journal->latest(at);if(!target)throw std::runtime_error("missing input history");if(*target==x[at])++constant;else ++ramp;}
    for(unsigned i=0;i<journal->size();++i){const auto e=*journal->at(i);const unsigned at=e.address&0xffffffu;if(at>=0x49000&&at<0x49200&&e.value)++nonzero;}
   }
  }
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
 if(!active||!excluded||!disabled||!constant||!ramp||!nonzero)throw std::runtime_error("missing declared input branch");
 std::cout<<"PASS native input-frame P5213E two-buffer mixer/retained histories and P55435 descriptor, actual callbacks/resources and caller modifiers; full physical P/X/Y and R/N/M/data/accumulators scenarios="<<scenarios<<" active="<<active<<" excluded="<<excluded<<" disabled="<<disabled<<" constant_channels="<<constant<<" ramp_channels="<<ramp<<" nonzero_output_stores="<<nonzero<<" checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

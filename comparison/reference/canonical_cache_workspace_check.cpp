#include "virion/ti2_canonical_cache_workspace.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_cache_workspace;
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
 for(unsigned test=0;test<1280;++test){
  const unsigned entry=std::array<unsigned,10>{{0x5fdfb,0x5fdb1,0x5fc4f,0x5fc2a,0x5fe2e,0x5fbac,0x5fbbd,0x5fbd2,0x5fbde,0x5fc03}}[(test/16)%10];
  p::Registers input;input.m.fill(0xffffff);for(unsigned i=0;i<8;++i){input.r[i]=0x74000+(random()&255);input.n[i]=random()&0xffffffu;}
  input.m[1]=std::array<unsigned,4>{{0xffffff,0x1ff,0x807f,0}}[test%4];input.m[2]=std::array<unsigned,4>{{0xffffff,0x7ff,0xbff,0x801f}}[(test/4)%4];
  input.x0=word();input.x1=word();input.y0=word();input.y1=word();input.a=p::I(word())*0x1000000+(random()&0xffffffu);input.b=p::I(word())*0x1000000+(random()&0xffffffu);
  put(MemArea_X,0x53b03,0x53983);put(MemArea_X,0x53b04,0x53985);put(MemArea_X,0x53b06,0x20000);put(MemArea_X,0x53983,0x90000+int(test%16)*0x1000);put(MemArea_X,0x53984,0x20000);
  for(unsigned at=0x200;at<0xa00;++at){put(MemArea_X,at,word());put(MemArea_Y,at,word());}
  for(unsigned at=0x5f786;at<0x5fa86;++at)put(MemArea_Y,at,word());
  put(MemArea_Y,0x5fb9e,int(test%8));put(MemArea_Y,0x5fba4,int((test/32)%4));put(MemArea_Y,0x5fba2,0x80000);put(MemArea_Y,0x5fba7,test%64==16?0:test%64==17?0x7fffff:word());for(unsigned at=0x80000;at<0x80204;++at)put(MemArea_X,at,word());
  if(entry==0x5fc4f||entry==0x5fc2a){
   put(MemArea_Y,0x16,1);put(MemArea_Y,0x5fb9e,int(test%12));put(MemArea_Y,0x5fba4,1+int(test%4));put(MemArea_Y,0x5fba3,0x5ff2c+2*int(test%100));put(MemArea_Y,0x5fba6,word());if(entry==0x5fc4f&&(test&64))put(MemArea_X,0x53b06,0);
   for(unsigned row=0;row<4;++row){const unsigned at=0x81000+64*row;put(MemArea_X,0x5fe51+row,int(at));put(MemArea_X,at,8*int(row+1));put(MemArea_X,at+1,int(row+1));for(unsigned band=0;band<row+1;++band)for(unsigned field=0;field<4;++field)put(MemArea_X,at+2+4*band+field,field?word():45+int(8*band));}
  }
  if(entry==0x5fc2a){
   input.m[0]=input.m[2]=0xffffff;
   const unsigned selected=std::array<unsigned,4>{{0,49,100,101}}[test%4];
   for(unsigned row=0;row<=100;++row){put(MemArea_X,0x5ff2b+2*row,0x80000);put(MemArea_X,0x5ff2c+2*row,row==selected?0x5fb90:row%2?0:0x5fb87);}
   const unsigned exponent=test%8,frames=1+test%4;
   put(MemArea_X,0x80000,int(exponent));put(MemArea_X,0x80001,int(frames));put(MemArea_X,0x80002,word());put(MemArea_X,0x80003,word());
   if(test&64){const unsigned count=0xe00+(frames<<exponent)+3;put(MemArea_X,0x53984,int(count));put(MemArea_X,0x53b06,int(count));}
  }
  if(entry==0x5fe2e){const unsigned source=std::array<unsigned,4>{{0x90000,0x200,0x400,0x800}}[test%4];put(MemArea_Y,0x5fbaa,int(source));for(unsigned i=0;i<0xe00;++i)put(MemArea_X,source+i,word());}
  if(entry==0x5fbac||entry==0x5fbbd){input.r[7]=test%0x1000+0x800;put(MemArea_X,0x55249,int(std::array<unsigned,4>{{0,0x700000,0x700001,0x7fffff}}[test%4]));put(MemArea_X,0x5524a,0);put(MemArea_Y,0x55247,int(test%0x1000));put(MemArea_Y,0x5fba9,test%3==0?0:1);put(MemArea_Y,0x5fba8,test%3==1?0:1);}
  if(entry==0x5fbd2)put(MemArea_Y,0x5fbd1,int(test%4)-1);
  if(entry==0x5fbde){input.a=p::I(test%16==15?0x5fff4:0x5ff2c+2*(test%100))*0x1000000;const auto row=unsigned(input.a/0x1000000);const int kind=int(test%8);put(MemArea_X,row,kind==0?0:kind==1?0x5fb90:0x82000);put(MemArea_X,0x82000,std::array<int,8>{{0,0,1,48,0,0x15f900,0x7fffff,-1}}[test%8]);put(MemArea_X,0x82001,64);}
  if(entry==0x5fc03)put(MemArea_Y,0x5fba3,0x5ff2e + 2*int(test%100));
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC setup");
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_N0+i),input.n[i]);wr(EReg(Reg_M0+i),input.m[i]);}
  wr(Reg_X0,unsigned(input.x0));wr(Reg_X1,unsigned(input.x1));wr(Reg_Y0,unsigned(input.y0));wr(Reg_Y1,unsigned(input.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);
  for(unsigned i=0;i<x.size();++i)x[i]=get(MemArea_X,i);for(unsigned i=0;i<y.size();++i){y[i]=get(MemArea_Y,i);code[i]=get(MemArea_P,i);}expectedX=x;expectedY=y;expectedCode=code;
  const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
  auto native=input;journal->clear();p::MetadataResult metadata;p::PrepareResult prepared;unsigned continuation=0;const auto result=entry==0x5fdfb?p::save(native,read,*journal):entry==0x5fdb1?p::decode(native,read,*journal):entry==0x5fc4f?p::metadata(native,read,*journal,metadata):entry==0x5fc2a?p::prepare(native,read,*journal,prepared):entry==0x5fe2e?p::restorePrefix(native,read,*journal):entry==0x5fbac||entry==0x5fbbd?p::budget(entry==0x5fbac,native,read,*journal,continuation):p::age(entry==0x5fbd2?p::AgeEntry::begin5FBD2:entry==0x5fbde?p::AgeEntry::row5FBDE:p::AgeEntry::resume5FC03,native,read,*journal,continuation);
  if(result!=p::Status::applied){std::cerr<<"rejected test="<<test<<" status="<<int(result)<<'\n';return 1;}
  const unsigned stop=entry==0x5fbd2?(test%4==3?0x101:0x5fbde):entry==0x5fbde?(test%16==15?0x101:(test%8==3||test%8==4)?0x5fc01:0x5fbde):entry==0x5fc03?0x5fbde:entry==0x5fbac?(test%4>=2?0x101:test%3==0?0x101:test%3==1?0x5fc2a:0x5fbb8):entry==0x5fbbd?(test%4>=2?0x5fbc2:0x5fca2):entry==0x5fe2e?0x53bdc:entry==0x5fc2a?(test%4==3?0x101:test&64?0x5fbc5:0x5fbbd):entry==0x5fc4f?(test&64?0x5fbc5:0x5fbbd):0x1ef2;
  if(entry==0x5fc4f&&(metadata.nextEntry!=stop||metadata.allocated==bool(test&64)))throw std::runtime_error("metadata continuation");
  if(entry==0x5fc2a&&(prepared.nextEntry!=stop||prepared.selected!=(test%4!=3)||prepared.allocated!=(test%4!=3&&!(test&64))))throw std::runtime_error("prepare continuation");
  if((entry==0x5fbac||entry==0x5fbbd||entry==0x5fbd2||entry==0x5fbde||entry==0x5fc03)&&continuation!=stop)throw std::runtime_error("budget continuation");
  for(unsigned i=0;i<journal->size();++i){const auto e=*journal->at(i);const auto area=e.address>>24,at=e.address&0xffffffu;(area==2?expectedCode:area==1?expectedY:expectedX).at(at)=e.value;}
  dsp.setPC(0x1ef0);unsigned steps=0;if(stop==entry){dsp.execInterpreter();dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=stop&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("watchdog");
  const auto check=[&](EMemArea area,unsigned at,int predicted){++checks;const auto actual=get(area,at);if(actual!=predicted){std::cerr<<"memory test="<<test<<" entry="<<std::hex<<entry<<" area="<<unsigned(area)<<" address="<<at<<" native="<<predicted<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}};
  for(unsigned i=0;i<x.size();++i)check(MemArea_X,i,expectedX[i]);for(unsigned i=0;i<y.size();++i){check(MemArea_Y,i,expectedY[i]);check(MemArea_P,i,expectedCode[i]);}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){++checks;const auto wanted=bank==0?native.r[i]:bank==1?native.n[i]:native.m[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_N0:Reg_M0)+i));if(actual!=wanted){std::cerr<<"register test="<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};for(unsigned i=0;i<4;++i){++checks;if(data[i]!=int(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24)))throw std::runtime_error("data register mismatch");}
  for(unsigned i=0;i<2;++i){++checks;TReg56 value;dsp.readReg(i?Reg_B:Reg_A,value);const auto actual=dsp_lab::sign_extend(value.var,56),wanted=i?native.b:native.a;if(actual!=wanted){std::cerr<<"accumulator test="<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  TReg5 sc;if(!dsp.readReg(Reg_SC,sc)||unsigned(sc.var)!=((entry==0x5fc4f||entry==0x5fc2a||entry==0x5fe2e||entry==0x5fbac||entry==0x5fbbd||entry==0x5fbd2||entry==0x5fbde||entry==0x5fc03)?1u:0u)||reg(Reg_SP)!=((entry==0x5fc4f||entry==0x5fc2a||entry==0x5fe2e||entry==0x5fbac||entry==0x5fbbd||entry==0x5fbd2||entry==0x5fbde||entry==0x5fc03)?1u:0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop return mismatch");++scenarios;
 }
 std::cout<<"PASS uncut P5FDFB/P5FDB1 and joined P5FC2A save/decode/metadata plus restore-to-resource and original entry/frame budget and aging frontiers, canonical workspace/packed spectrum/checked allocation, actual R/N/M addressing, full physical P/X/Y and registers scenarios="<<scenarios<<" checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

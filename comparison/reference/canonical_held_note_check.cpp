#include "virion/ti2_canonical_held_note.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace h=virion::ti2::held_note;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,v;while(f>>std::hex>>area>>at>>v)memory.set(EMemArea(area),at,v);if(!f.eof())return 2;}
 const auto get=[&](unsigned at){return h::Word(dsp_lab::sign_extend(memory.get(MemArea_X,at),24));};
 const auto put=[&](unsigned at,h::Word v){memory.set(MemArea_X,at,unsigned(v)&0xffffffu);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 std::mt19937 random(9852);std::uint64_t checks=0;const auto word=[&](){return h::Word(dsp_lab::sign_extend(random()&0xffffffu,24));};
 const std::array<unsigned,16> modes{{0xffffff,0x12ffff,0,1,2,3,5,7,15,31,63,127,255,0x8000,0x8003,0x8007}};
 for(unsigned test=0;test<4096;++test){
  const bool off=test&1;const auto mode=modes[(test/2)%modes.size()];
  for(unsigned at=0x49a00;at<0x49b00;++at)put(at,word());put(0x48355,word());
  unsigned at=0x49a31;for(unsigned i=0;i<16;++i){put(at,test%5==0?word():0);const auto next=dsp_lab::runtime::advanceDsp56300Address24(at,3,mode,dsp_lab::runtime::AddressDirection::add);if(!next||*next>0xbffff)throw std::runtime_error("bad fixture address");at=*next;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),random()&0xffffffu);wr(EReg(Reg_N0+i),random()&0xffffffu);wr(EReg(Reg_M0+i),0xffffff);}
  wr(Reg_M2,mode);wr(Reg_Y0,unsigned(word()));wr(Reg_Y1,unsigned(word()));wr(Reg_X1,unsigned(word()));
  if(test%3==0){at=0x49a31;for(unsigned i=0;i<test%16;++i)at=*dsp_lab::runtime::advanceDsp56300Address24(at,3,mode,dsp_lab::runtime::AddressDirection::add);put(at,off?int(dsp_lab::sign_extend(reg(Reg_Y1),24)):0);}
  const auto status=off?-0x800000:-0x700000;dsp.writeReg(Reg_B,TReg56(std::uint64_t(std::int64_t(status)*0x1000000)&0xffffffffffffffu));
  dsp.setPC(0x52cbd);dsp.execInterpreter();dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x52cbf)throw std::runtime_error("CMP prefix");
  h::Registers input;for(unsigned i=0;i<8;++i){input.r[i]=reg(EReg(Reg_R0+i));input.n[i]=reg(EReg(Reg_N0+i));input.m[i]=reg(EReg(Reg_M0+i));}
  input.x0=int(dsp_lab::sign_extend(reg(Reg_X0),24));input.x1=int(dsp_lab::sign_extend(reg(Reg_X1),24));input.y0=int(dsp_lab::sign_extend(reg(Reg_Y0),24));input.y1=int(dsp_lab::sign_extend(reg(Reg_Y1),24));TReg56 wide;dsp.readReg(Reg_A,wide);input.a=dsp_lab::sign_extend(wide.var,56);dsp.readReg(Reg_B,wide);input.b=dsp_lab::sign_extend(wide.var,56);
  std::map<unsigned,int> expected;for(unsigned address=0x49a00;address<0x49b00;++address)expected[address]=get(address);
  const auto read=[&](h::Space,unsigned address)->std::optional<h::Word>{if(address>0xbffff)return {};const auto value=get(address);expected[address]=value;return value;};h::Journal journal;auto native=input;
  if(h::process(off,native,read,journal)!=h::Status::applied)throw std::runtime_error("native rejected");for(std::size_t i=0;i<journal.size();++i){const auto e=*journal.at(i);expected[e.address]=e.value;}
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x52cc9);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("watchdog");
  for(auto e:expected){++checks;if(get(e.first)!=e.second){std::cerr<<"memory test="<<test<<" at="<<std::hex<<e.first<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i){const std::array<unsigned,3> predicted{{native.r[i],native.n[i],native.m[i]}},actual{{reg(EReg(Reg_R0+i)),reg(EReg(Reg_N0+i)),reg(EReg(Reg_M0+i))}};for(unsigned k=0;k<3;++k){++checks;if(predicted[k]!=actual[k]){std::cerr<<"register test="<<test<<" kind="<<k<<" index="<<i<<" native="<<std::hex<<predicted[k]<<" original="<<actual[k]<<'\n';return 1;}}}
  const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};const std::array<EReg,4> ids{{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1}};for(unsigned i=0;i<4;++i){++checks;if(data[i]!=int(dsp_lab::sign_extend(reg(ids[i]),24))){std::cerr<<"data test="<<test<<" index="<<i<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){++checks;dsp.readReg(i?Reg_B:Reg_A,wide);if((i?native.b:native.a)!=dsp_lab::sign_extend(wide.var,56)){std::cerr<<"accumulator test="<<test<<" index="<<i<<'\n';return 1;}}
 }
 std::cout<<"PASS actual52CC9 held-note transposition, all registers,16 actualM2 modes scenarios=4096 checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

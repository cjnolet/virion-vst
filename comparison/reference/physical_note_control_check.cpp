#include "virion/ti2_physical_note_control.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
namespace c=virion::ti2::physical_note_control;using namespace dsp56k;
int main(int argc,char**argv){
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream input(argv[1]);unsigned area,address,value;while(input>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!input.eof())return 2;
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto set=[&](c::Space space,unsigned at,c::Word v){memory.set(space==c::Space::x?MemArea_X:MemArea_Y,at,unsigned(v)&0xffffff);};
 const auto get=[&](c::Space space,unsigned at){return c::Word(dsp_lab::sign_extend(memory.get(space==c::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto read=[&](c::Space space,unsigned at)->std::optional<c::Word>{return get(space,at);};
 const unsigned entries[]{0x535af,0x535f1,0x535f5,0x535c2,0x536f1,0x5332b};std::mt19937 random(0x535f1);std::uint64_t checks=0;
 for(unsigned op=0;op<6;++op)for(unsigned row=0;row<1024;++row){
  const unsigned part=row&1?0x10000:0xc40,partY=part+(part>=0x4000?0x169:0);
  const c::Registers r{part,partY,c::Word((row%128)*65536+row%257),c::Word((row%127)*65536+row%255)};
  const auto control=c::Word((int(row%3)-1)*65536);set(c::Space::x,0x49236,1+random()%55);set(c::Space::x,part+0x117,c::Word((int(random()%3)-1)*65536));
  for(unsigned off=0x90;off<0x131;++off){if(off!=0x117)set(c::Space::x,part+off,c::Word(dsp_lab::sign_extend(random()&0xffffff,24)));set(c::Space::y,partY+off,c::Word(dsp_lab::sign_extend(random()&0xffffff,24)));}
  for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32;set(c::Space::x,at+0x2c,i%3?part:part+1);set(c::Space::y,at+0x2c,c::Word((int(random()%10)-4)*65536));}
  for(unsigned i=0;i<12;++i){set(c::Space::x,0x49b3e + i,c::Word(random()%5));set(c::Space::x,0x49b50+i,c::Word(random()%17));}set(c::Space::x,0x485a6,c::Word(random()%4096));
  std::map<unsigned,c::Word> expected;const auto remember=[&](c::Space space,unsigned at){expected[virion::ti2::wave_cache::key(space,at)]=get(space,at);};
  for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32;remember(c::Space::x,at+0x2c);remember(c::Space::y,at+0x2c);}
  for(unsigned off=0x90;off<0x131;++off){remember(c::Space::x,part+off);remember(c::Space::y,partY+off);}for(unsigned i=0;i<12;++i){remember(c::Space::x,0x49b3e + i);remember(c::Space::x,0x49b50+i);}remember(c::Space::x,0x485a6);remember(c::Space::x,3);remember(c::Space::y,3);
  c::Journal writes;if(c::process(c::Operation(op),r,read,writes,control)!=c::Status::applied)return 3;for(std::size_t i=0;i<writes.size();++i){const auto e=*writes.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0x300);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,part);wr(Reg_R4,partY);wr(Reg_Y1,unsigned(r.pitch));wr(Reg_Y0,unsigned(r.velocity));wr(Reg_A0,0);wr(Reg_A1,unsigned(control));dsp.writeReg(Reg_A2,TReg8(control<0?255:0));dsp.setPC(entries[op]);bool done=false;
  for(unsigned budget=0;budget<100000;++budget){const auto pc=unsigned(dsp.getPC().var);if(memory.get(MemArea_P,pc)==0xc&&reg(Reg_SP)==0){done=true;break;}dsp.execInterpreter();}
  if(!done||reg(Reg_R1)!=part||reg(Reg_R4)!=partY||reg(Reg_Y1)!=unsigned(r.pitch)||reg(Reg_Y0)!=unsigned(r.velocity)){std::cerr<<"register mismatch "<<op<<' '<<row<<'\n';return 1;}
  for(const auto& e:expected){const auto actual=get(e.first>>24?c::Space::y:c::Space::x,e.first&0xffffff);if(actual!=e.second){std::cerr<<"word mismatch "<<op<<' '<<row<<' '<<std::hex<<e.first<<'\n';return 1;}++checks;}checks+=4;
 }
 std::cout<<"PASS checks="<<checks<<" scenarios=6144\n";
}

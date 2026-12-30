#include "virion/ti2_canonical_midi_output.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace m=virion::ti2::midi_output;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned a,at,v;while(f>>std::hex>>a>>at>>v)memory.set(EMemArea(a),at,v);if(!f.eof())return 2;}
 const auto get=[&](m::Space s,unsigned at){return m::Word(dsp_lab::sign_extend(memory.get(s==m::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto put=[&](m::Space s,unsigned at,m::Word value){memory.set(s==m::Space::x?MemArea_X:MemArea_Y,at,unsigned(value)&0xffffffu);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 std::mt19937 random(980524);std::uint64_t checks=0;
 const auto word=[&](){return m::Word(dsp_lab::sign_extend(random()&0xffffffu,24));};
 for(unsigned test=0;test<4096;++test){
  const m::Word status=test<2048?m::Word(dsp_lab::sign_extend((0x80+(test%128))*65536,24)):word(),pitch=test%7==0?-1:word(),velocity=word();
  std::map<unsigned,m::Word> expected;
  const auto seed=[&](m::Space s,unsigned at,m::Word v){put(s,at,v);expected[virion::ti2::wave_cache::key(s,at)]=v;};
  seed(m::Space::x,0x29,0x4c800+test%640);seed(m::Space::x,0x480c9,test%2?word():m::Word((test%16)*65536));seed(m::Space::y,0x34,word());
  for(unsigned i=0;i<640;++i)seed(m::Space::x,0x4c800+i,word());
  px.reset();py.reset();px.write(0xffffc2,0);m::Context context;context.m1=test%2?-1:m::Word(0x3f);context.m0=std::array<m::Word,4>{{-1,63,0,0x8003}}[test%4];context.transmitControl=m::Word(dsp_lab::sign_extend(px.read(0xffffc2,Instruction(0)),24));
  const auto read=[&](m::Space s,unsigned at)->std::optional<m::Word>{auto i=expected.find(virion::ti2::wave_cache::key(s,at));return i==expected.end()?std::nullopt:std::optional<m::Word>(i->second);};
  m::Journal journal;m::Result native;if(m::send(status,pitch,velocity,context,read,journal,native)!=virion::ti2::note_owner::Status::applied)throw std::runtime_error("native rejected");
  for(std::size_t i=0;i<journal.size();++i){const auto e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_M0,unsigned(*context.m0));wr(Reg_M1,unsigned(*context.m1));wr(Reg_R0,0x12345);wr(Reg_Y1,unsigned(pitch));wr(Reg_Y0,unsigned(velocity));
  dsp.writeReg(Reg_B,TReg56(std::uint64_t(std::int64_t(status)*0x1000000)&0xffffffffffffffu));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x52430);dsp.setPC(0x1ef0);
  unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<4096)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("watchdog");
  const std::array<unsigned,7>a{{reg(Reg_R0),reg(Reg_M0),reg(Reg_Y1),reg(Reg_Y0),reg(Reg_A1),reg(Reg_B1),px.read(0xffffc2,Instruction(0))}};
  const std::array<unsigned,7>b{{native.r0,unsigned(*native.context.m0)&0xffffffu,unsigned(native.y1)&0xffffffu,unsigned(native.y0)&0xffffffu,unsigned(native.a1)&0xffffffu,unsigned(native.b1)&0xffffffu,unsigned(*native.context.transmitControl)&0xffffffu}};
  for(unsigned i=0;i<a.size();++i){++checks;if(a[i]!=b[i]){std::cerr<<"register test="<<test<<" i="<<i<<" native="<<std::hex<<b[i]<<" original="<<a[i]<<'\n';return 1;}}
  for(auto e:expected){++checks;const auto area=e.first>>24?m::Space::y:m::Space::x;if(get(area,e.first&0xffffffu)!=e.second){std::cerr<<"memory test="<<test<<" at="<<std::hex<<e.first<<'\n';return 1;}}
 }
 std::cout<<"PASS actual52430 four-word protocol send through523B9 ring, wrap, actualM1 restore and pending peripheral control scenarios=4096 checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

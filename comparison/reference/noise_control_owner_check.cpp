#include "virion/ti2_noise_control_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace nc=virion::ti2::noise_control;namespace pc=virion::ti2::part_control;
static std::vector<std::uint8_t> bytes(const char*p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv) {
 if(argc!=5)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto load=[&](const char*p,unsigned a){std::ifstream f(p);unsigned w;while(f>>std::hex>>w)memory.set(MemArea_P,a++,w);return f.eof();};
 if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
 auto payload=bytes(argv[3]);auto resources=virion::ti2::noise_color::Resources::parse(payload.data(),payload.size());
 payload=bytes(argv[4]);auto metadata=virion::ti2_control_receivers::Metadata::parse(payload.data(),payload.size());
 if(!resources||!metadata)return 2;
 const auto put=[&](EMemArea a,unsigned p,int v){memory.set(a,p,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};
 const auto wr=[&](EReg a,unsigned v){dsp.writeReg(a,TReg24(v));};
 for(unsigned i=0;i<33;++i)put(MemArea_Y,0x46d05+i,resources->volume.sustain[i]);
 std::mt19937 rng(570059);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
 nc::Owner owner;if(!owner.initialize(*resources))return 2;
 pc::PartSnapshot part;part.originalR1=0x74040;nc::Globals globals;
 std::uint64_t compared=0;
 for(unsigned test=0;test<147456;++test) {
  if(test%64==0){for(auto&v:part.x)v=word();for(auto&v:part.y)v=word();globals.interpolationY4847A=word();}
  const unsigned ordinal=test%2?39:37;
  const int q=test<256?int(test/2)<<16:test<131328?0x7f0000+int((test-256)/2):int(rng()&0x7fffff);
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,part.originalR1-0x40+i,part.x[i]);put(MemArea_Y,part.originalR1+0x169-0x40+i,part.y[i]);}
  put(MemArea_Y,0x4847a,globals.interpolationY4847A);
  if(owner.receive(ordinal,q,*metadata,part,globals)!=nc::Status::applied)return 4;
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,part.originalR1);wr(Reg_R4,part.originalR1+0x169);dsp.writeReg(Reg_A,TReg56(std::uint64_t(unsigned(q))<<24));
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,ordinal==37?0x4fe8d:0x4fe92);dsp.setPC(0x1ef0);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)return 3;
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)for(unsigned area=0;area<2;++area) {
   ++compared;const auto actual=get(area?MemArea_Y:MemArea_X,part.originalR1+(area?0x169:0)-0x40+i),expected=area?part.y[i]:part.x[i];
   if(actual!=expected){std::cerr<<"receiver FAIL test="<<test<<" ordinal="<<ordinal<<" raw="<<q<<" area="<<area<<" offset="<<i<<" actual="<<actual<<" expected="<<expected<<'\n';return 1;}
  }
  ++compared;if(get(MemArea_Y,0x4847a)!=globals.interpolationY4847A)return 1;
 }
 std::cout<<"PASS receiver_visits=147456 authored_values=128 exhaustive_high_fraction_both_axes=65536 canonical_words="<<compared<<" max_word_error=0 seed=570059\n";
}

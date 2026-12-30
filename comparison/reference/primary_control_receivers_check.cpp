#include "virion/ti2_primary_control_receivers.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace pr=virion::ti2::primary_receivers;namespace pc=virion::ti2::part_control;
static std::vector<std::uint8_t> bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv) {
 if(argc!=4)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!seed.eof())return 2;
 auto raw=bytes(argv[2]);auto resources=pr::Resources::parse(raw.data(),raw.size());raw=bytes(argv[3]);auto metadata=virion::ti2_control_receivers::Metadata::parse(raw.data(),raw.size());if(!resources||!metadata)return 2;
 const auto put=[&](EMemArea a,unsigned at,std::int64_t v){memory.set(a,at,unsigned(v)&0xffffffu);};
 const auto get=[&](EMemArea a,unsigned at){return pr::Word(dsp_lab::sign_extend(memory.get(a,at),24));};
 const auto wr=[&](EReg r,unsigned v){return dsp.writeReg(r,TReg24(v));};
 const auto run=[&](unsigned entry,pr::Word q){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,0x74040);wr(Reg_R4,0x741a9);dsp.writeReg(Reg_A,TReg56(std::uint64_t(q)<<24));wr(Reg_Y0,unsigned(q));put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);unsigned steps=0;while(dsp.getPC().var!=0x20002&&steps++<20000)dsp.execInterpreter();return dsp.getPC().var==0x20002;};
 std::mt19937 rng(530053);const auto word=[&](){return pr::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 pr::Owner owner;if(!owner.initialize(*resources))return 2;std::uint64_t compared=0;pc::PartSnapshot retained;pr::Globals oldGlobals;
 for(unsigned test=0;test<32768;++test) {
  pc::PartSnapshot part;part.originalR1=0x74040;for(auto& v:part.x)v=word();for(auto& v:part.y)v=word();
  part.x[0x40+0xc]=pr::Word(rng()&0x7fffffu);if(test%3==0)part.y[0x40+0xd]=0;
  pr::Globals g;g.physicalCount=1+test%55;g.revision55FE4=word();g.interpolationY4847A=word();
  if(test>=3072&&test%64){part=retained;g.revision55FE4=oldGlobals.revision55FE4;g.interpolationY4847A=oldGlobals.interpolationY4847A;}
  const auto& r=pr::receivers[test%12];const pr::Word q=test<3072?pr::Word((test/12)%128)*65536:test<6144?std::array<pr::Word,8>{{0x7f0000,0x7f0001,0x7f7fff,0x7f8000,0x7ffeff,0x7ffffe,0x7fffff,0x400001}}[(test/12)%8]:pr::Word(rng()&0x7fffffu);
  pr::Voices voices;std::array<pc::PhysicalWorkingCopy,55> physical{};
  for(unsigned i=0;i<55;++i) {
   voices.part[i]=i%3?part.originalR1:0x75040;voices.physical[i]=&physical[i];
   for(unsigned j=0;j<50;++j){physical[i].x[j]=word();physical[i].y[j]=word();}
   physical[i].x[0x2c]=pr::Word(voices.part[i]);
   for(unsigned j=0;j<50;++j){put(MemArea_X,0x50+0x32*i+j,physical[i].x[j]);put(MemArea_Y,0x50+0x32*i+j,physical[i].y[j]);}
  }
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,part.originalR1-0x40+i,part.x[i]);put(MemArea_Y,part.originalR1+0x169-0x40+i,part.y[i]);}
  put(MemArea_X,0x49236,g.physicalCount);put(MemArea_X,0x55fe4,g.revision55FE4);put(MemArea_Y,0x4847a,g.interpolationY4847A);
  const auto status=owner.receive(r.ordinal,q,*metadata,part,g,voices);
  if(status!=pr::Status::applied){std::cerr<<"reject test="<<test<<" ordinal="<<r.ordinal<<" q="<<q<<" status="<<int(status)<<'\n';return 1;}
  if(!run(r.callback,q)){std::cerr<<"timeout test="<<test<<" ordinal="<<r.ordinal<<'\n';return 1;}
  const auto check=[&](const char* stage,int offset,int actual,int expected){++compared;if(actual==expected)return true;std::cerr<<"FAIL test="<<test<<" ordinal="<<r.ordinal<<" q="<<q<<" stage="<<stage<<" offset="<<offset<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)for(unsigned a=0;a<2;++a)if(!check(a?"partY":"partX",int(i)-0x40,get(a?MemArea_Y:MemArea_X,part.originalR1+(a?0x169:0)-0x40+i),a?part.y[i]:part.x[i]))return 1;
  if(!check("revision",0,get(MemArea_X,0x55fe4),g.revision55FE4)||!check("scratch",0,get(MemArea_Y,0x4847a),g.interpolationY4847A))return 1;
  for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j)for(unsigned a=0;a<2;++a)if(!check(a?"physicalY":"physicalX",int(i*50+j),get(a?MemArea_Y:MemArea_X,0x50+0x32*i+j),a?physical[i].y[j]:physical[i].x[j]))return 1;
  retained=part;oldGlobals=g;
 }
 std::cout<<"PASS original primary receiver visits=32768 checked_words="<<compared<<" max_word_error=0 seed=530053\n";
}

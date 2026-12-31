// Literal original gain-node buffer aliases, including record and tail reads.
#include "virion/ti2_gain_buffer.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace native=virion::ti2::gain_buffer;
int main(int argc,char** argv){
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,w;
 while(seed>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);
 if(!seed.eof())return 2;
 const auto put=[&](unsigned addr,int value){memory.set(MemArea_X,addr,unsigned(value)&0xffffffu);};
 const auto get=[&](unsigned addr){const auto v=memory.get(MemArea_X,addr);return v&0x800000u?int(v)-0x1000000:int(v);};
 const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
 constexpr unsigned base=0x70000,count=0x1000,record=base+0x100;
 std::array<int,count> original{},candidate{};std::mt19937 rng(800135u);
 std::uint64_t words=0,reads=0,stores=0;unsigned bypasses=0,cases=0;
 for(unsigned kind=0;kind<2;++kind)for(unsigned test=0;test<16384;++test){
  const unsigned frames=std::array<unsigned,9>{{2,4,8,16,32,64,128,256,512}}[test%9];
  const unsigned shift=test%10;const int prefix=int((test/10)%11)-3;
  for(auto& value:candidate)value=int(rng()&0xffffffu)-8388608;
  unsigned source=base+0x500,addend=base+0x700,destination=base+0x900,targetPointer=base+0x300;
  switch((test/16)%12){
   case 0:destination=source;break;
   case 1:destination=source+1;break;
   case 2:destination=source-1;break;
   case 3:destination=addend;break;
   case 4:destination=addend+1;break;
   case 5:destination=addend-1;break;
   case 6:destination=record+int(test%9)-4;break;
   case 7:source=record+int(test%9)-4;break;
   case 8:addend=record+int(test%9)-4;break;
   case 9:source=addend+int(test%5)-2;destination=addend+1;break;
   case 10:targetPointer=destination+int(test%9);break;
   case 11:destination=native::offset(addend,prefix+1);break;
  }
  auto set=[&](unsigned addr,int value){candidate[addr-base]=value;};
  int target=int(rng()&0xffffffu)-8388608,previous=int(rng()&0xffffffu)-8388608;
  constexpr std::array<int,8> edges{{-8388608,-8388607,-1,0,1,0x7fffef,0x7ffff0,0x7fffff}};
  if(test%4!=3){target=edges[test%8];previous=edges[(test/8)%8];}
  if(test%7==0)previous=-8388608;
  if(test%13==0)target=previous=0;
  set(targetPointer,target);set(record,int(targetPointer));set(record+1,int(source));
  if(kind){set(record+2,int(addend));set(record+3,int(destination));set(record+4,previous);set(record+5,0x1f00);}
  else{set(record+2,int(destination));set(record+3,previous);set(record+4,0x1f00);}
  original=candidate;for(unsigned i=0;i<count;++i)put(base+i,original[i]);
  auto read=[&](unsigned addr)->std::optional<int>{++reads;if(addr<base||addr-base>=count)return {};return candidate[addr-base];};
  auto store=[&](unsigned addr,int value){++stores;if(addr<base||addr-base>=count||!virion::ti2::character::sampleWord(value))return false;candidate[addr-base]=value;return true;};
  native::Result result;const native::Geometry geometry{frames,shift,prefix};
  if(!(kind?native::wetAdd(record,geometry,read,store,result):native::dry(record,geometry,read,store,result))){std::cerr<<"candidate failure "<<kind<<' '<<test<<'\n';return 1;}
  wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R3,record);memory.set(MemArea_Y,0x27,unsigned(prefix)&0xffffffu);memory.set(MemArea_Y,0x20,shift);memory.set(MemArea_Y,0x24,frames-1);
  dsp.setPC(kind?0x5aff2:0x5af5f);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=result.continuation&&steps++<10000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=result.continuation){std::cerr<<"original did not return "<<kind<<' '<<test<<'\n';return 2;}
  for(unsigned i=0;i<count;++i){const auto actual=get(base+i);if(actual!=candidate[i]){std::cerr<<"mismatch kind="<<kind<<" case="<<test<<" at="<<std::hex<<base+i<<std::dec<<" expected="<<candidate[i]<<" actual="<<actual<<" frames="<<frames<<" shift="<<shift<<" prefix="<<prefix<<'\n';return 1;}++words;}
  if(unsigned(dsp.readRegs().r[3].var)!=result.recordEnd){std::cerr<<"record end mismatch\n";return 1;}
  bypasses+=result.bypass;++cases;
 }
 std::cout<<"cases="<<cases<<" memory_words="<<words<<" reads="<<reads<<" stores="<<stores<<" bypasses="<<bypasses<<'\n';
}

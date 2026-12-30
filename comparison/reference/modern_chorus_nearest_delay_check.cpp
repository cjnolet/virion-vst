#include "virion/ti2_delay_buffer.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace native=virion::ti2::delay_buffer;
int main(int argc,char**argv){
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,w;while(seed>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!seed.eof())return 2;
 const auto put=[&](unsigned p,int value){memory.set(MemArea_X,p,unsigned(value)&0xffffffu);};
 const auto get=[&](unsigned p){const auto value=memory.get(MemArea_X,p);return value&0x800000u?int(value)-0x1000000:int(value);};
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value&0xffffffu));};
 constexpr unsigned size=0xa0000,heapBase=0x70000;std::vector<int> candidate(size),baseline(size);for(unsigned i=0;i<size;++i)baseline[i]=get(i);std::mt19937 rng(780084u);
 const auto word=[&](){return int(rng()&0xffffffu)-8388608;};
 std::uint64_t checked=0;unsigned zeros=0,retunes=0;
 for(unsigned test=0;test<768;++test){
  candidate=baseline;for(unsigned i=0;i<0x2000;++i)candidate[i]=word();for(unsigned i=0x60000;i<size;++i)candidate[i]=word();
  unsigned record=0x60000,descriptor=0x76000,pointerCell=0x65000,targetCell=0x65001;
  const unsigned exponent=1+(test%7),frames=1u<<exponent,prefix=(test/7)%7;
  const unsigned ringCount=test%3&&((test/11)%8)!=6?1022:32766,cursor=0x80000+rng()%ringCount;
  unsigned destination=test%4==0?cursor+test%13:0x62000;
  switch((test/11)%8){case 0:record=0x1f46;break;case 1:record=0xa;break;case 2:record=0x80000;break;case 3:destination=record+test%7;break;case 4:pointerCell=0x1f48;break;case 5:targetCell=0x1f48;break;case 6:targetCell=record+3;break;default:break;}
  const bool forceZero=test%127==0;
  if(forceZero){record=0x60000;pointerCell=0x1f48;targetCell=0x65001;descriptor=0;destination=0x62000;}
  auto set=[&](unsigned p,int value){candidate[p]=value;};
  for(unsigned i=0;i<8;++i)set(descriptor+i,0);
  set(descriptor,int(cursor));set(descriptor+1,int(ringCount-1));set(descriptor+2,0x80000);set(descriptor+3,int(ringCount));
  if(test%3==0){set(descriptor+4,0x90000+int(test%1022));set(descriptor+5,1021);set(descriptor+6,0x90000);set(descriptor+7,1022);}
  const int target=256+int(rng()%((std::min(ringCount,1022u)-8)*128)),previous=test%4?target+int(test%1501)-750:0;
  set(pointerCell,int(descriptor));set(targetCell,target);set(0x1f48,test%5?0:0x7fffff);
  if(pointerCell==0x1f48)set(pointerCell,int(descriptor));if(targetCell==0x1f48)set(targetCell,0);
  set(record,int(targetCell));set(record+1,int(pointerCell));set(record+2,previous);set(record+3,int(destination));set(record+4,0x1f00);
  if(forceZero){set(0x1f48,-1);set(targetCell,-282240);++zeros;}
  for(unsigned i=0;i<size;++i)put(i,candidate[i]);
  std::array<int,80> y{},originalY{};for(unsigned i=0;i<y.size();++i){y[i]=word();memory.set(MemArea_Y,i,unsigned(y[i])&0xffffffu);}
  y[0x21]=int(exponent+7);y[0x22]=int(frames);y[0x26]=int(frames/2-1);y[0x27]=int(prefix);originalY=y;
  for(unsigned i=0;i<y.size();++i)memory.set(MemArea_Y,i,unsigned(y[i])&0xffffffu);
  const auto read=[&](unsigned p)->std::optional<int>{if(p>=size){std::cerr<<"unmapped address="<<std::hex<<p<<std::dec<<" test="<<test<<"\n";return {};}return candidate[p];};
  const auto store=[&](unsigned p,int value){if(p>=size||!virion::ti2::character::sampleWord(value))return false;candidate[p]=value;return true;};
  [[maybe_unused]] const auto storeY=[&](unsigned p,int value){if(p>=y.size())return false;y[p]=value;return true;};
  native::Result result;const native::Geometry geometry{frames,int(exponent+7),int(prefix)};
  if(!native::nearest(record,geometry,{candidate.data()+heapBase,heapBase,size-heapBase},read,store,result)){std::cerr<<"candidate failure test="<<test<<'\n';return 1;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R3,record);dsp.setPC(0x5c273);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=result.continuation&&steps++<100000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=result.continuation){std::cerr<<"original timeout test="<<test<<'\n';return 2;}
  for(unsigned i=0;i<size;++i){if(get(i)!=candidate[i]){std::cerr<<"mismatch test="<<test<<" at="<<std::hex<<i<<std::dec<<" original="<<get(i)<<" native="<<candidate[i]<<'\n';return 1;}++checked;}
  for(unsigned p=0;p<80;++p){const auto value=memory.get(MemArea_Y,p);const int actual=value&0x800000u?int(value)-0x1000000:int(value);if(actual!=y[p]){std::cerr<<"Y mismatch test="<<test<<" at="<<p<<" actual="<<actual<<" candidate="<<y[p]<<'\n';return 1;}++checked;}
  retunes+=y[0x34]!=originalY[0x34];
 }
 std::cout<<"PASS nearest cases=768 memory_words="<<checked<<" descriptor_zero="<<zeros<<" retunes="<<retunes<<" max_error=0\n";
}

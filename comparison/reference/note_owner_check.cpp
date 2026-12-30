#include "virion/ti2_note_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <vector>
#include <cstdlib>
namespace n=virion::ti2::note_owner;namespace a=virion::ti2::arpeggiator;using namespace dsp56k;
struct SourceCut {
 std::vector<std::array<a::Word,14>>* calls;
 template<class Read>bool operator()(const n::Call& c,const Read& staged,a::Journal&)const noexcept {if(c.entry!=0x564cb)return false;calls->push_back({a::Word(c.physical),a::Word(c.part),a::Word(c.partY),c.pitch,c.velocity,staged(a::Space::x,0x49238).value_or(-999),c.context.n5.value_or(-999),c.context.r5.value_or(-999),c.context.m0.value_or(-999),c.context.m6.value_or(-999),c.context.m5.value_or(-999),c.context.r6.value_or(-999),c.context.m1.value_or(-999),c.context.r3.value_or(-999)});return true;}
};
int main(int argc,char**argv){
 if(argc<2||argc>4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream input(argv[1]);unsigned area,address,value;while(input>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!input.eof())return 2;
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto set=[&](a::Space s,unsigned at,a::Word v){memory.set(s==a::Space::x?MemArea_X:MemArea_Y,at,a::bits(v));};
 const auto get=[&](a::Space s,unsigned at){return a::store(memory.get(s==a::Space::x?MemArea_X:MemArea_Y,at));};
 const auto read=[&](a::Space s,unsigned at)->std::optional<a::Word>{return get(s,at);};
 std::mt19937 random(0x53379);std::uint64_t checks=0,scenarios=0;
 const unsigned first=argc>2?unsigned(std::strtoul(argv[2],nullptr,0)):0,last=argc>3?unsigned(std::strtoul(argv[3],nullptr,0)):28;
 for(unsigned test=first;test<last;++test)for(unsigned row=0;row<(test==17?128u:1024u);++row){
  const unsigned part=row&1?0x10000:0xc40,partY=part+(part>=0x4000?0x169:0),program=0x71000;
  for(unsigned i=0;i<0x140;++i){set(a::Space::x,part+i,0);set(a::Space::y,partY+i,0);}
  for(unsigned i=0;i<0x3f;++i){set(a::Space::x,program+i,0);set(a::Space::x,0x1f38+i,0);}
  set(a::Space::x,part+0x126,program);set(a::Space::x,program+0x3e,part);set(a::Space::x,program+0x37,1);
  set(a::Space::x,0x54132,program);set(a::Space::x,0x54133,0);set(a::Space::x,0x54131,program);
  set(a::Space::x,program+2,0x100000);set(a::Space::x,program+3,(row%9)*65536);set(a::Space::x,program+0x10,a::store(random()));
  set(a::Space::x,0x548db,0);set(a::Space::x,0x1f55,0x18000);set(a::Space::x,0x1f57,0x18000);
  set(a::Space::x,0x485a4,0);set(a::Space::x,0x4923b,a::Word(row%2?0:random()%0x7f0000));set(a::Space::x,0x49236,55);
  set(a::Space::x,0x53c60,0);set(a::Space::x,0x53c5c,0);set(a::Space::x,0x53c5d,0);
  set(a::Space::x,part+0x117,a::Word((row%3)*65536));
  a::Request request{a::Endpoint::clearNotes,part,partY,program,a::Word((row%128)*65536),a::Word((row%127)*65536),a::Word((row%3)*65536)};
  if(test==1)request.entry=a::Endpoint::modeOn;if(test==2)request.entry=a::Endpoint::modeOff;if(test==3)request.entry=a::Endpoint::noteOff;
  if(test==4){request.entry=a::Endpoint::retireProgram;set(a::Space::x,program+2,0xf0000);}
  if(test==5){request.entry=a::Endpoint::matrixOff;set(a::Space::x,0x55868,a::store(random()));}
  if(test>=6){
   request.entry=a::Endpoint::noteOn;request.context={a::Word(0x169),a::Word(-1),a::Word(-1),a::Word(0x12345)};request.context.m5=-1;request.context.r6=0x34567;request.context.m1=-1;request.context.r3=0x45678;
   set(a::Space::x,program+3,0x50000);set(a::Space::x,program+0x38,1);set(a::Space::x,program+0x24,0x73000);set(a::Space::x,program+0x25,0x73100);set(a::Space::x,program+0x26,1);set(a::Space::x,0x73100,0x123);set(a::Space::x,0x73000,0x456);
   set(a::Space::y,partY+0x117,a::Word((row%8)*65536));set(a::Space::y,partY+0x118,0);set(a::Space::x,part+0x118,0);
   set(a::Space::x,0x49236,1);set(a::Space::x,0x49237,0x50);set(a::Space::x,0x49235,0x7ffff0);
   set(a::Space::x,0x53b03,0x6ff00);set(a::Space::x,0x53b04,0x6ff02);set(a::Space::x,0x53b06,0x8000);set(a::Space::x,0x6ff00,0x74000);set(a::Space::x,0x6ff01,0x8000);
   set(a::Space::x,0x4c000,a::store(random()));set(a::Space::x,0x4c001,a::store(random()));set(a::Space::x,0x49a61,0);for(unsigned i=0;i<80;++i)set(a::Space::x,0x49a62+i,0);
   set(a::Space::y,0x4848f,0x48490);set(a::Space::x,0x5ccea,0x5cceb);set(a::Space::x,0x54134,0);set(a::Space::x,0x5412e,0);
   set(a::Space::x,0x548d4,0);set(a::Space::x,0x54141,0);set(a::Space::x,0x548d8,0);set(a::Space::x,0x54144,0);set(a::Space::x,0x54142,0);set(a::Space::x,0x545fc,0);set(a::Space::x,0x548cf,0);set(a::Space::x,0x548db,0);set(a::Space::x,0x548d5,0);
   set(a::Space::x,program+0x23,0x8000);set(a::Space::x,program+0x1a,1490);set(a::Space::x,0x55865,0x100000);set(a::Space::x,0x54145,row%3==0?0x100000:0x120000);set(a::Space::y,0x2a,64);set(a::Space::x,0x55248,row%3==2?0x7f1000:0);
  }
  for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32;set(a::Space::x,at+0x2c,i%3?part:part+1);set(a::Space::x,at+0x2e,i%2?request.pitch:a::Word((i%128)*65536));set(a::Space::y,at+0x2c,a::Word((int(random()%10)-4)*65536));set(a::Space::y,at+0x2f,a::store(random()));}
  if(test>=6)for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32;set(a::Space::y,at+0x2c,-0x40000);set(a::Space::x,at+0x2b,0x45c80+i*0x3b);set(a::Space::x,at+0x30,(i^1u)<55?0x50+(i^1u)*0x32:0);if(row%4==0&&i>=(row/4)%7)set(a::Space::y,at+0x2c,0x10000);}
  if(test>=6){if(row&8){set(a::Space::x,0x49a62,12);set(a::Space::x,0x49a63,part);for(unsigned i=2;i<5;++i)set(a::Space::x,0x49a62+i,a::store(random()));}if(row&16){for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));set(a::Space::x,0x54133,program);}}
  if(test==7||test==19){request.entry=a::Endpoint::noteOnLegato;const unsigned number=1+row%8;set(a::Space::y,partY+0x118,a::Word((1+row%4)*65536));set(a::Space::x,0x49236,55);set(a::Space::x,program+4,number);set(a::Space::x,program+5,number);set(a::Space::x,part-0x40,0x100000);
   for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32,expanded=0x45c80+i*0x3b,work=0x77000+i*0x15;set(a::Space::x,at+0x30,0);set(a::Space::x,at+0x2c,i<number?part:part+1);set(a::Space::y,at+0x2c,i<number?a::Word((int(row%4)-2)*65536):-0x40000);set(a::Space::x,at+0x2d,i);set(a::Space::x,at,0x400000);set(a::Space::x,expanded+0x33,work);for(unsigned j=0;j<0x15;++j)set(a::Space::x,work+j,a::store(random()));set(a::Space::x,work+7,row%2?0x20000:0x40000);set(a::Space::x,work+8,row%3?0x30000:0x50000);}
   if(row&16)for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));
  }
  if(test==7)for(unsigned i=0;i+1<1+row%8;i+=2)if(row&4){set(a::Space::x,0x50+i*0x32+0x30,0x50+(i+1)*0x32);set(a::Space::x,0x50+(i+1)*0x32+0x30,0x50+i*0x32);}
  if(test==8||test==9||test==10){request.entry=test==9?a::Endpoint::noteOff:a::Endpoint::noteOn;set(a::Space::x,0x548d4,0x310000);set(a::Space::x,0x53c58,0x300000);set(a::Space::x,0x53c55,0x78000);set(a::Space::x,0x53c57,0x78800);set(a::Space::x,0x53c5c,test==8?0:program);set(a::Space::x,0x53c5d,row%2?program:0);set(a::Space::x,program+0x38,0);set(a::Space::x,program+6,1);set(a::Space::y,0x16,1);set(a::Space::x,0x48293,test==10?1:0);if(row&16)for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));}
  if(test==11){set(a::Space::x,part+0x111,0x10000);set(a::Space::y,partY+0x112,(row%2)*65536);set(a::Space::x,part+0xf,row%3?0:0x400000);}
  if(test==12){set(a::Space::x,0x49236,55);set(a::Space::x,0x4923c,row%3==0?0:row%3==1?0x50:0x82);set(a::Space::x,program+4,55);
   for(unsigned i=0;i<55;++i){const unsigned at=0x50+i*0x32,expanded=0x45c80+i*0x3b,work=0x77000+i*0x15;set(a::Space::x,at+0x2c,part);set(a::Space::y,at+0x2c,(i%3)?-0x10000:0x10000);set(a::Space::x,at+0x30,(i^1u)<55?0x50+(i^1u)*0x32:0);set(a::Space::x,at+0x1a,a::store(random()));set(a::Space::y,at+0x20,a::store(random()));set(a::Space::x,expanded+5,a::store(random()));set(a::Space::x,expanded+0x33,work);set(a::Space::x,work+7,i%2?0x20000:0x40000);}
   if(row&16)for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));
  }
  if(test==13||test==14){set(a::Space::y,0x481a6,row%5==0?1:0);set(a::Space::y,0x48467,row%5==0?1:0);set(a::Space::x,part+0x119,row%2?0x40000:0);set(a::Space::x,part+0x95,row%3==0?0:row%3==1?0x51607:0x51608);set(a::Space::x,0x49236,55);set(a::Space::x,part+0x9a,3);set(a::Space::y,partY+0x97,part+0xa4);set(a::Space::y,partY+0xa1,0x400001);set(a::Space::y,partY+0xa2,0x500000);set(a::Space::y,partY+0xa3,0x600001);request.control=test==13?a::Word((row%2)*65536):a::Word((row%8)*65536);for(unsigned i=0;i<55;++i){set(a::Space::x,0x50+i*0x32+0x2c,part);set(a::Space::y,0x50+i*0x32+0x2c,i%2?0:0x10000);}}
  if(test==15||test==16){request.entry=test==15?a::Endpoint::sendOn:a::Endpoint::sendOff;set(a::Space::x,0x482be,row%5==0?-1:0);set(a::Space::y,0x48467,row%2);set(a::Space::y,0x48466,row%3==0?0:a::Word((row%16)*65536));set(a::Space::x,part+0x116,a::Word(((row+3)%16)*65536));set(a::Space::x,0x480c9,a::Word((row%4)*65536));set(a::Space::x,0x29,0x4c800+row%640);px.write(0xffffc2,0);request.context.m1=-1;request.context.transmitControl=a::store(px.read(0xffffc2,Instruction(0)));if(row%7==0)request.pitch=-1;}
  if(test==17){
   px.reset();py.reset();set(a::Space::y,0x4c,-1);
   set(a::Space::x,0x53b03,0x53983);set(a::Space::x,0x53b04,0x53985);set(a::Space::x,0x53b05,0x53b03);set(a::Space::x,0x53b06,0x10000);set(a::Space::x,0x53981,0);set(a::Space::x,0x53982,0);for(unsigned i=0;i<384;++i)set(a::Space::x,0x53983+i,0);set(a::Space::x,0x53983,0x7d000);set(a::Space::x,0x53984,0x10000);for(unsigned i=7;i<=13;++i)set(a::Space::x,0x53b00+i,0);set(a::Space::y,0x4d,-2);
   set(a::Space::x,0x54134,0x79700);set(a::Space::x,0x5412e,8);set(a::Space::x,0x54142,0);set(a::Space::x,0x548d9,0);set(a::Space::x,0x548da,0);set(a::Space::x,0x5413c,0x40000);set(a::Space::x,program+0xb,0x79700);set(a::Space::x,program+0xc,0x79700);set(a::Space::x,program+4,8);set(a::Space::x,program+5,8);set(a::Space::x,program+6,8);set(a::Space::x,program+8,8*65536);set(a::Space::x,program+0xa,a::store(random()));set(a::Space::x,part+0x118,8*65536);set(a::Space::x,0x49236,8);set(a::Space::x,0x49237,0x50+7*0x32);set(a::Space::y,0x16,1);set(a::Space::y,0x17,0x7fffff);
   for(unsigned i=0;i<8;++i){const unsigned work=0x79000+i*0x100,at=0x50+i*0x32;for(unsigned j=0;j<0x15;++j)set(a::Space::x,work+j,0);set(a::Space::x,work,program);set(a::Space::x,work+1,i<7?work+0x100:0);set(a::Space::x,work+2,i?work-0x100:0);set(a::Space::x,work+3,0x79000+((i+7)%8)*0x100);set(a::Space::x,work+4,0x79000+((i+1)%8)*0x100);set(a::Space::x,work+5,i<7?work+0x100:0);set(a::Space::x,work+6,i?work-0x100:0);set(a::Space::x,work+7,(row+i)%3==0?0x10000:(row+i)%3==1?0x20000:0x40000);set(a::Space::x,work+8,row%3?0x30000:0x50000);set(a::Space::x,work+0x10,a::store(random()));set(a::Space::x,work+0x12,work-2);set(a::Space::x,work+0x14,at);set(a::Space::x,work-2,23);set(a::Space::x,work-1,0);if(row&4){const unsigned graph=0x7b000+i*0x100;set(a::Space::x,graph,64);set(a::Space::x,graph+1,work-2);set(a::Space::x,work+0x12,graph);}set(a::Space::x,at+0x2c,part);set(a::Space::y,at+0x2c,0x10000);set(a::Space::x,at+0x30,(i%2==0)?at+0x32:at-0x32);}
   request.context.r3=0x45678;if(row&16)for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));
  }
  if(test==18){request.entry=a::Endpoint::matrixOn;set(a::Space::y,partY+0x118,a::Word((1+row%4)*65536));set(a::Space::y,partY+0x11b,part+0x11c+(row%12));}
  if(test==19){request.entry=a::Endpoint::matrixOff;const unsigned count=1+row%10;set(a::Space::y,partY+0x11b,part+0x11c+count);for(unsigned i=0;i<count+(count<10?1u:0u);++i){set(a::Space::x,part+0x11c+i,a::Word((60+i%3)*65536+row%257));set(a::Space::y,partY+0x11c+i,a::Word((64+i%3)*65536+row%255));}request.pitch=a::Word((60+(row%4))*65536+row%257);}
  if(test==20||test==21){set(a::Space::x,0x485a3,row%3==0?0:-0x10000);set(a::Space::x,0x485a4,a::Word((row%128)*65536));set(a::Space::x,0x485a7,row%2?0:-1);unsigned mask=0;for(unsigned i=0;i<12;++i){const unsigned count=random()%3;set(a::Space::x,0x49b3e + i,count);if(count)mask|=1u<<i;set(a::Space::x,0x49b32+i,a::store(random()));set(a::Space::x,0x49b50+i,a::Word(i));}set(a::Space::x,0x485a6,mask);request.context.m5=-1;}
  if(test==22){if(row%5==0){set(a::Space::x,program+2,0xf0000);if(row&16)set(a::Space::x,0x1f3a,0xf0000);}set(a::Space::x,0x53c5c,row%2?program:0);set(a::Space::x,0x53c5d,0);set(a::Space::x,0x53c55,0x7a000);set(a::Space::x,0x53c57,0x7a800);set(a::Space::x,0x55868,0x765432);unsigned cursor=0x7c000;const auto push=[&](a::Word value){set(a::Space::y,cursor,value);cursor+=0x20;};push(0x123456);push(0x100000);push(request.pitch);push(request.velocity);push(0x123456);push(0x123457);push(request.pitch);push(0);push(0x123459);push(0x12345a);push(0x123458);push(0);}
  if(test==23||test==24){set(a::Space::x,program+2,0xf0000);set(a::Space::x,0x55c5d,0);set(a::Space::x,0x55c5c,a::Word((row%8)*65536));set(a::Space::x,0x55c62,a::Word(int(row%3)-1));
   if(test==24){set(a::Space::x,program+0xb,0x79700);set(a::Space::x,program+4,8);for(unsigned i=0;i<8;++i){const unsigned work=0x79000+i*0x100;for(unsigned j=0;j<0x15;++j)set(a::Space::x,work+j,0);set(a::Space::x,work+2,i?work-0x100:0);set(a::Space::x,work+7,a::Word((2+(i+row)%4)*65536));set(a::Space::x,work+9,i%3?request.pitch:a::Word(request.pitch+65536));set(a::Space::x,work+0xd,a::store(random()));}}
   for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));set(a::Space::x,0x54133,program);
  }
  if(test==25||test==26){px.reset();py.reset();set(a::Space::x,program+2,0xf0000);set(a::Space::x,program+3,0x50000);set(a::Space::x,program+4,8);set(a::Space::x,program+6,8);set(a::Space::x,program+0xb,0x79700);set(a::Space::x,program+0x1b,0x7b000);set(a::Space::x,0x55c5d,1);set(a::Space::x,0x55c62,0);set(a::Space::x,0x53b03,0x53983);set(a::Space::x,0x53b04,0x53985);set(a::Space::x,0x53b05,0x53b03);set(a::Space::x,0x53981,0);set(a::Space::x,0x53982,0);for(unsigned i=0;i<384;++i)set(a::Space::x,0x53983+i,0);set(a::Space::x,0x53983,0x7d000);set(a::Space::x,0x53984,0x10000);set(a::Space::x,0x53b06,0x10000);for(unsigned i=7;i<=13;++i)set(a::Space::x,0x53b00+i,0);set(a::Space::y,0x4d,-2);set(a::Space::y,0x16,1);
   const auto current=a::Word(60*65536+row%257);if(test==26)request.pitch=a::Word((60+row%4)*65536+row%257);
   for(unsigned i=0;i<8;++i){const unsigned work=0x79000+i*0x100;for(unsigned j=0;j<0x15;++j)set(a::Space::x,work+j,0);set(a::Space::x,work+2,i?work-0x100:0);set(a::Space::x,work+7,test==25&&row%2?0x20000:0x40000);set(a::Space::x,work+9,current);set(a::Space::x,work+0xa,a::Word((64+i)*65536+row%255));set(a::Space::x,work+0xc,a::Word(row));}
   set(a::Space::x,0x7b000,0x7b010);set(a::Space::x,0x7b001,a::Word(61*65536+row%257));set(a::Space::x,0x7b002,0x650000);set(a::Space::x,0x7b010,0);set(a::Space::x,0x7b011,a::Word(62*65536+row%257));set(a::Space::x,0x7b012,0x660000);
   if(test==26&&row%3==0){set(a::Space::x,0x53983,0x7b003);set(a::Space::x,0x53984,13);set(a::Space::x,0x53b06,13);}if(test==26&&row%3==1){set(a::Space::x,0x53983,0x7aff0);set(a::Space::x,0x53984,16);set(a::Space::x,0x53b06,16);}
   for(unsigned i=0;i<0x3f;++i)set(a::Space::x,0x1f38+i,get(a::Space::x,program+i));set(a::Space::x,0x54133,program);request.context.r3=0x45678;
  }
  if(test==27){request.entry=a::Endpoint::retireProgram;set(a::Space::x,program+0x37,row%3?1:0);set(a::Space::x,program+2,0x100000);set(a::Space::x,program+3,(row%2?6:7)*65536);set(a::Space::x,program+0x3e,part);set(a::Space::y,partY-0x24,row%4==0?0:3);set(a::Space::y,partY-0x1c,row%4==1?0:6);set(a::Space::y,partY-0x14,row%4==2?0:12);set(a::Space::x,0x53eb7,a::store(random()));set(a::Space::x,0x53eb8,a::store(random()));}
  std::map<unsigned,a::Word> expected;
  const auto remember=[&](a::Space s,unsigned at){expected[virion::ti2::wave_cache::key(s,at)]=get(s,at);};
  for(unsigned i=0;i<0xb10;++i){remember(a::Space::x,0x50+i);remember(a::Space::y,0x50+i);}
  for(unsigned i=0x90;i<0x131;++i){remember(a::Space::x,part+i);remember(a::Space::y,partY+i);}
  for(unsigned i=0;i<0x3f;++i){remember(a::Space::x,program+i);remember(a::Space::x,0x1f38+i);}
  for(unsigned at:{0u,0x4923bu,0x485a6u,0x54132u,0x54136u,0x54138u,0x548dbu,0x54145u})remember(a::Space::x,at);
  remember(a::Space::y,0);for(unsigned i=0;i<12;++i){remember(a::Space::x,0x49b3e + i);remember(a::Space::x,0x49b50+i);}
  if(test>=6){for(unsigned i=0;i<0x15;++i)remember(a::Space::x,0x1f77+i);for(unsigned i=0;i<160;++i)remember(a::Space::x,0x74000+i);for(unsigned i=0;i<80;++i)remember(a::Space::x,0x49a62+i);for(unsigned i=0;i<55;++i)remember(a::Space::x,0x45c80+i*0x3b+0x33);for(unsigned at:{0x53b06u,0x6ff00u,0x6ff01u,0x49235u,0x49236u,0x49237u,0x49238u,0x4923du,0x4923eu,0x4923fu,0x49240u,0x54133u,0x54134u,0x54135u,0x5412eu,0x54141u,0x548d8u,0x4c000u,0x49a61u,0x5cceau,0x547d8u,0x547d9u,0x73100u,1u,2u,3u})remember(a::Space::x,at);for(unsigned at:{1u,2u,3u,0xeu,0x34u,0x4848fu,0x46ac3u})remember(a::Space::y,at);}
  if(test==7||test==12||test==19){for(unsigned i=0;i<55*0x15;++i)remember(a::Space::x,0x77000+i);remember(a::Space::y,0x34);remember(a::Space::x,0x49239);}
  if(test>=8&&test<=10)for(unsigned i=0;i<0x101;++i)remember(a::Space::x,0x78000+i);
  for(unsigned at:{0x53c55u,0x53c5cu,0x53c5du,0x53c5fu,0x53c60u,0x4923cu,0x482c6u})remember(a::Space::x,at);
  std::vector<std::array<a::Word,14>> nativeCalls,originalCalls;
  if(test==15||test==16){remember(a::Space::x,0x29);for(unsigned i=0;i<640;++i)remember(a::Space::x,0x4c800+i);remember(a::Space::y,0x34);}
  SourceCut nested{&nativeCalls};
  if(test==17){for(unsigned i=0;i<8;++i)for(unsigned j=0;j<23;++j)remember(a::Space::x,0x78ffe + i*0x100+j);for(unsigned i=0;i<8;++i)for(unsigned j=0;j<64;++j)remember(a::Space::x,0x7b000+i*0x100+j);for(unsigned i=0;i<384;++i)remember(a::Space::x,0x53983+i);for(unsigned i=3;i<=13;++i)remember(a::Space::x,0x53b00+i);for(unsigned i=0x77;i<=0x8b;++i)remember(a::Space::x,0x1f00+i);for(unsigned at:{0x54135u,0x5412eu,0x54142u,0x548d9u,0x548dau,0x5413cu,0x34u,0x35u,0x36u,1u,0x49236u,0x49237u})remember(a::Space::x,at);remember(a::Space::y,1);}
  if(test==20||test==21){for(unsigned i=0;i<0xaa;++i)remember(a::Space::x,0x49ab2+i);for(unsigned i=3;i<=7;++i)remember(a::Space::x,0x485a0+i);}
  n::Dependencies<n::Reject> owners{n::Reject{},{}};owners.resourceManager.configured=test==17||test==25||test==26;owners.resourceManager.heap={reinterpret_cast<a::Word*>(memory.getMemAreaPtr(MemArea_X)+0x6f8bd),0x6f8bd,0xc0000-0x6f8bd};
  if(test==23||test==24){remember(a::Space::x,0x547d7);for(unsigned i=0;i<8;++i)for(unsigned j=0;j<0x15;++j)remember(a::Space::x,0x79000+i*0x100+j);}
  if(test==25||test==26){for(unsigned i=0;i<8;++i)for(unsigned j=0;j<0x15;++j)remember(a::Space::x,0x79000+i*0x100+j);for(unsigned i=0;i<384;++i)remember(a::Space::x,0x53983+i);for(unsigned i=3;i<=13;++i)remember(a::Space::x,0x53b00+i);for(unsigned i=0;i<0x15;++i)remember(a::Space::x,0x1f77+i);for(unsigned i=0;i<0x13;++i)remember(a::Space::x,0x7b000+i);for(unsigned i=0;i<4;++i)remember(a::Space::x,0x7d000+i);remember(a::Space::x,0x54135);}
  if(test==27){for(unsigned i=0;i<4;++i)remember(a::Space::x,0x74602+i);for(unsigned i=0;i<0x28;++i)remember(a::Space::x,part-0x28+i);remember(a::Space::x,0);remember(a::Space::y,0);}
  n::Dependencies<SourceCut> queueOwners{nested,{}};
  if(test==22){for(unsigned i=0;i<0x100;++i){remember(a::Space::x,0x4a004+i*0x20);remember(a::Space::y,0x4a014+i*0x20);}for(unsigned i=0;i<0x100;++i)remember(a::Space::x,0x7a000+i);remember(a::Space::x,0x53c56);remember(a::Space::x,0x53c5e);remember(a::Space::y,0x34);}
  a::Journal journal;a::Context outputContext;a::Registers outputRegisters;const auto status=(test==25||test==26)?n::processDirect(test==25,0x1f38,{part,partY,request.pitch,request.velocity,request.context},read,owners,journal,a::I(0x12345+row)*0x1000000+0x654321,&outputRegisters):(test==23||test==24)?n::processDirect(test==23,0x1f38,{part,partY,request.pitch,request.velocity,request.context},read,owners,journal):test==22?n::processQueue(0x7c000,{part,partY,request.pitch,request.velocity,request.context},read,queueOwners,journal):(test==20||test==21)?n::processKernel(test==20?n::Kernel::scaleOn:n::Kernel::scaleOff,{part,partY,request.pitch,request.velocity,request.context},read,nested,journal,&outputRegisters):test==17?n::processOwnedKernel(n::Kernel::selectSteal,{part,partY,request.pitch,request.velocity,request.context},read,owners,journal):(test==13||test==14)?n::processKernel(test==13?n::Kernel::sustainController:n::Kernel::holdEnable,{part,partY,request.pitch,request.velocity,request.context},read,nested,journal,nullptr,0,request.control):test==12?n::processKernel(n::Kernel::pendingRelease,{part,partY,request.pitch,request.velocity,request.context},read,nested,journal):n::process(request,read,nested,journal,&outputContext);
  if(status!=n::Status::applied){std::cerr<<"native status "<<test<<' '<<row<<' '<<unsigned(status)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){const auto e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0x300);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,(test==4||test==27)?program:(test>=23&&test<=26)?0x1f38:part);wr(Reg_R4,partY);wr(Reg_Y1,a::bits(request.pitch));wr(Reg_Y0,a::bits(request.velocity));wr(Reg_A0,0);wr(Reg_A1,a::bits(request.control));dsp.writeReg(Reg_A2,TReg8(request.control<0?255:0));
  wr(Reg_R3,0x45678);wr(Reg_R6,0x34567);wr(Reg_R5,0x12345);wr(Reg_N5,0x169);wr(Reg_B1,0x12345+row);wr(Reg_B0,0x654321);dsp.writeReg(Reg_B2,TReg8(0));wr(Reg_R0,0x7c000);if(test==22)wr(Reg_N0,0x20);dsp.setPC(test==25?0x547e5:test==26?0x5483f:test==23?0x547e5:test==24?0x5483f:test==22?0x53cdc:test==20?0x53292:test==21?0x532af:test==17?0x544ee:test==13?0x535a3:test==14?0x5359a:test==12?0x53632:unsigned(request.entry));bool done=false;
  for(unsigned steps=0;steps<100000;++steps){const auto pc=unsigned(dsp.getPC().var);if(test>=6&&pc==0x564cb){originalCalls.push_back({a::Word(reg(Reg_R0)),a::Word(reg(Reg_R1)),a::Word(reg(Reg_R4)),a::store(reg(Reg_Y1)),a::store(reg(Reg_Y0)),get(a::Space::x,0x49238),a::store(reg(Reg_N5)),a::store(reg(Reg_R5)),a::store(reg(Reg_M0)),a::store(reg(Reg_M6)),a::store(reg(Reg_M5)),a::store(reg(Reg_R6)),a::store(reg(Reg_M1)),a::store(reg(Reg_R3))});dsp.setPC(0x101);}const auto next=unsigned(dsp.getPC().var);if(memory.get(MemArea_P,next)==0xc&&reg(Reg_SP)==0){done=true;break;}dsp.execInterpreter();}
  if(!done){std::cerr<<"watchdog "<<test<<' '<<row<<'\n';return 1;}
  if((test==15||test==16)&&a::store(px.read(0xffffc2,Instruction(0)))!=outputContext.transmitControl){std::cerr<<"transmit context mismatch "<<test<<' '<<row<<'\n';return 1;}
  if((test==20||test==21)&&(outputRegisters.context.n5!=a::store(reg(Reg_N5))||outputRegisters.context.r5!=a::store(reg(Reg_R5))||outputRegisters.context.m5!=a::store(reg(Reg_M5)))){std::cerr<<"scale registers "<<test<<' '<<row<<'\n';return 1;}
  if(test==26&&(outputRegisters.pitch!=a::store(reg(Reg_Y1))||outputRegisters.velocity!=a::store(reg(Reg_Y0)))){std::cerr<<"direct free Y register mismatch "<<row<<'\n';return 1;}
  if(nativeCalls!=originalCalls){std::cerr<<"source call mismatch "<<test<<' '<<row<<" native "<<nativeCalls.size()<<" original "<<originalCalls.size()<<'\n';for(const auto& c:nativeCalls){for(auto v:c)std::cerr<<std::hex<<v<<' ';std::cerr<<'\n';}std::cerr<<"ORIGINAL\n";for(const auto& c:originalCalls){for(auto v:c)std::cerr<<std::hex<<v<<' ';std::cerr<<'\n';}return 1;}
  for(const auto&e:expected){const auto s=e.first>>24?a::Space::y:a::Space::x;const auto actual=get(s,e.first&0xffffff);if(actual!=e.second){std::cerr<<"mismatch "<<test<<' '<<row<<' '<<std::hex<<e.first<<" actual "<<actual<<" expected "<<e.second<<'\n';return 1;}++checks;}++scenarios;
 }
 std::cout<<"PASS checks="<<checks<<" scenarios="<<scenarios<<'\n';
}

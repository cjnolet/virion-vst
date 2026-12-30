#include "virion/ti2_analog_boost_word.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace ab=virion::ti2::analog_boost_word;
int main(int argc,char**argv){
 if(argc!=3)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 std::ifstream binary(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(binary),{}};
 auto parsed=ab::Resources::parse(bytes.data(),bytes.size());if(!parsed)return 2;const auto r=*parsed;
 auto wr=[&](EReg reg,unsigned w){dsp.writeReg(reg,TReg24(w));};auto put=[&](EMemArea a,unsigned at,int w){memory.set(a,at,unsigned(w)&0xffffff);};
 auto get=[&](EMemArea a,unsigned at){return int(dsp_lab::sign_extend(memory.get(a,at),24));};
 auto run=[&](unsigned pc){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R3,0x70000);dsp.setPC(pc);unsigned steps=0;while(dsp.getPC().var!=0x71000&&steps++<20000)dsp.execInterpreter();return steps<20000;};
 std::mt19937 rng(500050);unsigned count=0;
 for(unsigned rate=0;rate<2;++rate)for(unsigned n=0;n<151070;++n){
 int amount=n<16384?int((n/128)*65536):int(rng()%0x7f0001),tune=n<16384?int((n%128)*65536):int(rng()%0x7f0001);
 if(n>=20000){const auto high=int(0x7f0001+(n-20000)/2);if(n&1){amount=high;tune=int(rng()%0x800000);}else{amount=int(rng()%0x800000);tune=high;}}
 auto expected=ab::produce(r,amount,tune,r.filter.rateWords[rate]);if(!expected)return 2;
 put(MemArea_X,0x73000,tune);put(MemArea_X,0x73001,amount);
 const unsigned args[]={0x73000,0x57c7e,0x57c7f,0x73002,0x594a8,0x73002,0x1f16,0,0x57c8d,0x73001,0x73000,0x71000};
 for(unsigned i=0;i<12;++i)put(MemArea_X,0x70000+i,args[i]);put(MemArea_Y,0x43,r.filter.rateWords[rate]);if(!run(0x5ba12))return 2;
 const auto c=expected->filter;
 if(get(MemArea_X,0x73002)!=expected->cutoff||get(MemArea_Y,0x38)!=c.b0||get(MemArea_Y,0x39)!=c.b1||get(MemArea_Y,0x3a)!=c.feedback){std::cerr<<"case="<<n<<" amount="<<amount<<" tune="<<tune<<" got="<<get(MemArea_X,0x73002)<<','<<get(MemArea_Y,0x38)<<','<<get(MemArea_Y,0x39)<<','<<get(MemArea_Y,0x3a)<<" expected="<<expected->cutoff<<','<<c.b0<<','<<c.b1<<','<<c.feedback<<'\n';return 1;}++count;
 }
 unsigned receiverWords=0;
 for(unsigned ordinal:{225u,226u})for(unsigned n=0;n<66559;++n){
  const int raw=n<1024?(n<128?int(n*65536):int(rng()%0x800000)):int(0x7f0001+n-1024);
  put(MemArea_P,0x78000,0x0bf080);put(MemArea_P,0x78001,ordinal==225?0x57cce:0x57cd3);put(MemArea_P,0x78002,0x0af080);put(MemArea_P,0x78003,0x71000);
  put(MemArea_X,0x76000+0x126,0x77000);put(MemArea_X,0x77002,123);put(MemArea_X,0x77027,0);
  put(MemArea_X,0x54132,0);put(MemArea_X,0x54133,1);wr(Reg_R1,0x76000);wr(Reg_Y0,raw);
  if(!run(0x78000)||get(MemArea_X,ordinal==225?0x566a7:0x566a8)!=raw)return 1;++receiverWords;
 }
 unsigned vectorWords=0;
 for(unsigned rate=0;rate<2;++rate){
  ab::Owner owner;
  const unsigned args[]={0x73001,0,23,0x5ba12,0x73000,0x57c7e,0x57c7f,0x73002,0x594a8,0x73002,0x1f16,0,0x57c8d,0x73001,0x73000,0x59525,0x74000,0x74000,0,0,0x59525,0x75000,0x75000,0,0,0x71000};
  for(unsigned i=0;i<26;++i)put(MemArea_X,0x70000+i,args[i]);
  for(unsigned block=0;block<4096;++block){
   const int amount=block%7<3?0:block<2048?int(rng()%0x800000):int(0x7f0001+rng()%65535),tune=block<2048?int(rng()%0x800000):int(0x7f0001+rng()%65535);
   if(!owner.receive(225,amount)||!owner.receive(226,tune)||!owner.visit(r,r.filter.rateWords[rate]))return 2;
   put(MemArea_X,0x73001,amount);put(MemArea_X,0x73000,tune);put(MemArea_Y,0x43,r.filter.rateWords[rate]);
   put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);
   std::array<std::array<int,64>,2> expected;
   for(unsigned i=0;i<64;++i){std::array<int,2> input;for(unsigned lane=0;lane<2;++lane){input[lane]=int(dsp_lab::sign_extend(rng()&0xffffff,24));put(MemArea_X,0x74000+lane*0x1000+i,input[lane]);}auto out=owner.process(input);for(unsigned lane=0;lane<2;++lane)expected[lane][i]=out[lane];}
   if(!run(0x54e0b))return 2;
   for(unsigned lane=0;lane<2;++lane){for(unsigned i=0;i<64;++i){if(get(MemArea_X,0x74000+lane*0x1000+i)!=expected[lane][i]){std::cerr<<"vector mismatch block="<<block<<" lane="<<lane<<" i="<<i<<'\n';return 1;}++vectorWords;}
    const auto& h=owner.history()[lane];if(get(MemArea_X,0x70012+lane*5)!=h.previousInput||get(MemArea_X,0x70013+lane*5)!=h.previousOutput)return 1;vectorWords+=2;}
   if(get(MemArea_X,0x70001)!=owner.previousAmount())return 1;++vectorWords;
  }
 }
 std::cout<<"PASS original Analog Boost continuous coefficient cases="<<count<<" words="<<count*4<<" receiver_words="<<receiverWords<<" vector_words="<<vectorWords<<" max_word_error=0\n";
}

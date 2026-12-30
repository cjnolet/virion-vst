#include "virion/ti2_main_highpass.hpp"
#include "virion/ti2_output_highpass.hpp"
#include <memory>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <vector>
using namespace dsp56k;
namespace hp=virion::ti2::main_highpass;
int main(int argc,char** argv) {
 if(argc!=3)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;
 while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 if(!seed.eof()||memory.get(MemArea_P,0x594a8)!=0x60db00)return 2;
 std::ifstream binary(argv[2],std::ios::binary);std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(binary),{}};
 auto resource=hp::Resources::parse(bytes.data(),bytes.size());if(!resource)return 2;
 auto wr=[&](EReg reg,unsigned word){dsp.writeReg(reg,TReg24(word));};
 auto put=[&](EMemArea a,unsigned at,int v){memory.set(a,at,unsigned(v)&0xffffff);};
 auto get=[&](EMemArea a,unsigned at){return hp::Word(dsp_lab::sign_extend(memory.get(a,at),24));};
 auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 auto run=[&](){dsp.setPC(0x594a8);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x71000&&steps++<100)dsp.execInterpreter();return steps<100;};
 std::mt19937 random(400040);auto word=[&](){return hp::Word(dsp_lab::sign_extend(random()&0xffffff,24));};
 auto legacyTables=std::make_unique<virion::ti2::OscillatorTables>();
 legacyTables->outputHighpassProfile={{resource->curve[0],resource->curve[129]}};
 const auto legacy=virion::ti2::outputHighpassCoefficients(*legacyTables);
 for(unsigned rate:{44100u,48000u}) {
  const auto actual=hp::produce(*resource,*hp::loaderSources(*resource,rate));
  if(!actual||actual->tableIndex!=0||actual->fractionQ23!=0||legacy.first!=actual->coefficients.b0||
     legacy.previous!=actual->coefficients.b1||legacy.feedback!=actual->coefficients.feedback)return 1;
 }
 unsigned cases=0;std::uint64_t checked=0;
 for(unsigned cohort=0;cohort<9;++cohort) {
  auto tables=*resource;
  if(cohort)for(auto& w:tables.curve)w=cohort==1?8388607:cohort==2?-8388608:word();
  for(unsigned i=0;i<258;++i)put(MemArea_Y,0x5988e + i,tables.curve[i]);
  for(unsigned n=0;n<8192;++n) {
   hp::Sources source{word(),word(),word()};
   if(n%8==0)source={int((n*65536u+65535u)&0x7fffff),n%16?8388607:-8388608,0};
   if(n%13==0)source={n%2?8388607:-8388608,n%3?8388607:-8388608,n%2?8388607:-8388608};
   if(n<2)source=*hp::loaderSources(*resource,n?48000:44100);
   const auto expected=hp::produce(tables,source);if(!expected)return 1;
   reset();wr(Reg_R3,0x70000);
   put(MemArea_X,0x70000,0x4f0bc);put(MemArea_X,0x70001,0x1f04);put(MemArea_X,0x70002,0x4594cd);put(MemArea_X,0x70003,0x71000);
   put(MemArea_X,0x4f0bc,source.cutoff4F0BC);put(MemArea_X,0x1f04,source.unity1F04);put(MemArea_Y,0x43,source.rate43);
   if(!run())return 2;
   const auto& c=expected->coefficients;
   if(get(MemArea_Y,0x38)!=c.b0||get(MemArea_Y,0x39)!=c.b1||get(MemArea_Y,0x3a)!=c.feedback||get(MemArea_Y,0x34)!=expected->gain34) {
    std::cerr<<"cohort="<<cohort<<" n="<<n<<" source="<<source.cutoff4F0BC<<','<<source.unity1F04<<','<<source.rate43
     <<" got="<<get(MemArea_Y,0x38)<<','<<get(MemArea_Y,0x39)<<','<<get(MemArea_Y,0x3a)
     <<" expected="<<c.b0<<','<<c.b1<<','<<c.feedback<<" index="<<expected->tableIndex<<" fraction="<<expected->fractionQ23<<'\n';return 1;
   }
   ++cases;checked+=4;
  }
 }
 std::cout<<"PASS original MAIN HP producer cases="<<cases<<" compared="<<checked<<" max_word_error=0 legacy_actual_contexts=2\n";
}

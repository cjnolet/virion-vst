// Execute original fixed Character coefficient helpers with authenticated
// private loader/context inputs. This is an offline resource builder only.
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace dsp56k;
int main(int argc,char** argv) {
 try {
  if(argc!=3)throw std::runtime_error("usage: character-coefficients-capture memory.words nodes.plan");
  DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
  Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
  std::ifstream seeds(argv[1]);unsigned area=0,address=0,word=0;
  while(seeds>>std::hex>>area>>address>>word){if(area>2||address>=0x100000||word>0xffffff)throw std::runtime_error("bad seed");memory.set(EMemArea(area),address,word);}
  if(!seeds.eof())throw std::runtime_error("invalid memory seed");
  const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
  constexpr unsigned script=0x70000,stop=0x71000;
  std::ifstream plan(argv[2]);std::string kind;unsigned selector=0,stage=0;
  while(plan>>kind>>selector>>stage) {
   std::array<unsigned,7> args{};unsigned count=0,entry=0;
   if(kind=="curve"){count=7;entry=0x5aaad;}
   else if(kind=="biquad"){count=5;entry=0x595bd;}
   else if(kind=="first"){count=4;entry=0x594a8;}
   else if(kind=="gain"){unsigned pointer=0;if(!(plan>>std::hex>>pointer>>std::dec))throw std::runtime_error("gain plan");std::cout<<"GAIN "<<selector<<' '<<memory.get(MemArea_X,pointer)<<'\n';continue;}
   else throw std::runtime_error("unknown node");
   for(unsigned j=0;j+1<count;++j)if(!(plan>>std::hex>>args[j]>>std::dec))throw std::runtime_error("node plan");
   args[count-1]=stop;
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);
   wr(Reg_R3,script);for(unsigned j=0;j<count;++j)memory.set(MemArea_X,script+j,args[j]);
   dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop && steps++<2000)dsp.execInterpreter();
   if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("coefficient helper did not reach stop");
   std::cout<<"NODE "<<selector<<' '<<stage<<' '<<kind<<' '<<steps;
   const unsigned words=kind=="first"?3:kind=="biquad"?5:0;
   for(unsigned j=0;j<words;++j)std::cout<<' '<<memory.get(MemArea_Y,0x38+j);
   if(kind=="curve")std::cout<<' '<<memory.get(MemArea_X,args[4])<<' '<<memory.get(MemArea_X,args[5]);
   std::cout<<'\n';
  }
  if(!plan.eof())throw std::runtime_error("invalid plan tail");
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

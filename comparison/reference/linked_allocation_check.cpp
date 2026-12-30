#include "virion/ti2_linked_allocation.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace c=virion::ti2::canonical_startup;namespace b=virion::ti2::source_bindings;
int main(int argc,char**argv){if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!f.eof())return 2;}
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};const auto run=[&](unsigned entry){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();return unsigned(dsp.getPC().var)==0x1ef2;};
 if(!run(0x53c3b))return 1;std::vector<b::Word> x(0xc0000);for(unsigned at=0;at<x.size();++at)x[at]=b::stored(memory.get(MemArea_X,at));const auto read=[&](unsigned at)->std::optional<b::Word>{if(at>=x.size())return {};return x[at];};const auto writable=[&](unsigned at){return at<x.size();};std::mt19937 rng(950095);std::uint64_t checks=0;
 for(unsigned n=0;n<512;++n){const auto chain=0x1f4e + n%8,count=n%17==0?0:rng()%513;const auto previous=b::stored(rng());x[chain]=previous;memory.set(MemArea_X,chain,b::bits(previous));b::Journal journal;const auto payload=c::allocateLinked(b::Word(count),chain,read,writable,journal);if(!payload)return 1;wr(Reg_R6,chain);wr(Reg_Y0,count);if(!run(0x53b71))return 1;
  for(std::size_t i=0;i<journal.size();++i){const auto& value=*journal.at(i);const auto actual=b::stored(memory.get(MemArea_X,value.address));++checks;if(actual!=value.value){std::cerr<<"mismatch n="<<n<<" at="<<std::hex<<value.address<<std::dec<<'\n';return 1;}x[value.address]=value.value;}
  TReg24 y0,y1;dsp.readReg(Reg_Y0,y0);dsp.readReg(Reg_Y1,y1);checks+=2;if(b::stored(y1.var)!=*payload||unsigned(y0.var)!=count)return 1;
 }
 for(unsigned n=0;n<256;++n){const unsigned count=1+rng()%129;b::Journal journal;const auto first=c::allocateRaw(b::Word(count),read,writable,journal);if(!first)return 1;wr(Reg_Y0,count);if(!run(0x53b0f))return 1;
  for(std::size_t i=0;i<journal.size();++i){const auto& value=*journal.at(i);++checks;if(value.value!=b::stored(memory.get(MemArea_X,value.address)))return 1;x[value.address]=value.value;}TReg24 y0,y1;dsp.readReg(Reg_Y0,y0);dsp.readReg(Reg_Y1,y1);checks+=2;if(unsigned(y0.var)!=count||b::stored(y1.var)!=*first)return 1;
 }
 std::cout<<"PASS synchronous actual53B71 allocation count0/nonzero/header-chain/manager andreturnedY0/Y1 linked_scenarios=512 raw_scenarios=256 exact_checks="<<checks<<" max_error=0\n";
}

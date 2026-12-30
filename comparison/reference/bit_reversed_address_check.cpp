#include <dsp_lab/runtime_addressing.hpp>
#include "dsp56kEmu/dsp.h"
#include <array>
#include <random>
#include <iostream>
using namespace dsp56k;
int main(){DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);std::mt19937 rng(870087);std::uint64_t checks=0;
 const std::array<unsigned,12> edges{{0,1,2,0xff,0x100,0x1ff,0x200,0x600,0x7fffff,0x800000,0xfffffe,0xffffff}};
 for(unsigned trial=0;trial<16384;++trial)for(unsigned subtract=0;subtract<2;++subtract){unsigned address=trial<edges.size()?edges[trial]:rng()&0xffffffu;unsigned offset=trial<24?1u<<trial:rng()&0xffffffu;const auto signedOffset=offset<0x800000?int(offset):int(offset)-0x1000000;
  dsp.writeReg(Reg_M0,TReg24(0));dsp.writeReg(Reg_N0,TReg24(offset));dsp.writeReg(Reg_R0,TReg24(address));dsp.writeReg(Reg_SR,TReg24(0));memory.set(MemArea_P,0x1ff00,subtract?0x204000:0x204800);
  for(unsigned step=0;step<16;++step){dsp.setPC(0x1ff00);dsp.execInterpreter();const auto expected=dsp_lab::runtime::advanceBitReversedAddress24(address,signedOffset,subtract?dsp_lab::runtime::AddressDirection::subtract:dsp_lab::runtime::AddressDirection::add);if(!expected)return 2;TReg24 actual,n,m;dsp.readReg(Reg_R0,actual);dsp.readReg(Reg_N0,n);dsp.readReg(Reg_M0,m);if(unsigned(actual.var)!=*expected||unsigned(n.var)!=offset||m.var!=0){std::cerr<<"FAIL trial="<<trial<<" step="<<step<<" subtract="<<subtract<<" address="<<std::hex<<address<<" n="<<offset<<" actual="<<actual.var<<" expected="<<*expected<<'\n';return 1;}address=*expected;checks+=3;}}
 std::cout<<"PASS original reverse-carry AGU exactChecks="<<checks<<" contexts=32768 retainedSteps=16\n";
}

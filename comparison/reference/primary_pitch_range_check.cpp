#include "virion/ti2_primary_control_frontend.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace f=virion::ti2::primary_control;
int main(int argc,char** argv) {
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,bits;
 while(seed>>std::hex>>area>>at>>bits)memory.set(EMemArea(area),at,bits);
 if(!seed.eof()||memory.get(MemArea_P,0x8f5)!=0x44f400)return 2;
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value));};
 const auto read=[&](EReg r){TReg56 value;dsp.readReg(r,value);return std::int64_t(dsp_lab::sign_extend(value.var&0xffffffffffffffULL,56));};
 std::mt19937 rng(560056);unsigned checked=0,retained=0,lower=0;
 constexpr std::array<std::int64_t,12> edge{{-(std::int64_t{1}<<55),-1,0,0xbfff,0xc000,0xc001,0x4e2cf,0x4e2d0,0x4e2d1,0xb8000,0x7fffff,(std::int64_t{1}<<55)-1}};
 for(unsigned test=0;test<262144;++test) {
  std::int64_t pitch=dsp_lab::sign_extend(((std::uint64_t(rng())<<32)|rng())&0xffffffffffffffULL,56);
  if(test<65536) {
   const auto e=edge[test%edge.size()];
   pitch=(test%edge.size()==0||test%edge.size()==11)?e:f::arithmetic::wrap(e*f::Q+std::int64_t((test*257u)&0xffffffu));
  }
  if(test==65536)pitch=std::int64_t(0xb8000)*f::Q+3*(std::int64_t{1}<<49);
  auto expectedPitch=pitch;int threshold=int(rng()&0xffffffu)-8388608;const auto old=threshold;
  const auto amplitude=f::detail::boundPitch(expectedPitch,threshold);
  if(pitch<std::int64_t(0xc000)*f::Q)++lower;
  if(expectedPitch>std::int64_t(0x4e2d0)*f::Q){++retained;if(threshold!=old)return 2;}
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));
  for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(pitch)&0xffffffffffffffULL));
  memory.set(MemArea_Y,0x46a4f,unsigned(old)&0xffffffu);
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,0x8f5);dsp.setPC(0x1ef0);unsigned steps=0;
  while(dsp.getPC().var!=0x1ef2&&steps++<100)dsp.execInterpreter();
  const auto actualThreshold=int(dsp_lab::sign_extend(memory.get(MemArea_Y,0x46a4f),24));
  checked+=3;
  if(dsp.getPC().var!=0x1ef2||read(Reg_A)!=expectedPitch||read(Reg_B)!=amplitude||actualThreshold!=threshold) {
   std::cerr<<"P8F5 mismatch case="<<test<<" pitch="<<pitch<<" A="<<read(Reg_A)<<"/"<<expectedPitch<<" B="<<read(Reg_B)<<"/"<<amplitude<<" threshold="<<actualThreshold<<"/"<<threshold<<'\n';return 1;
  }
 }
 std::cout<<"PASS pitch_cases=262144 retained_high="<<retained<<" clamped_low="<<lower<<" compared_words="<<checked<<" max_error=0 seed=560056\n";
}

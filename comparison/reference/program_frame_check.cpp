#include "virion/ti2_program_frame.hpp"
#include "dsp56kEmu/dsp.h"
#include <iostream>
#include <random>
#include <vector>
#include <fstream>
using namespace dsp56k;namespace c=virion::ti2::program_frame;namespace pc=virion::ti2::program_context;
int main(int argc,char**argv){if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream file(argv[1]);unsigned area,at,value;while(file>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!file.eof())return 2;}
 std::vector<c::Word> x(0xc0000);std::mt19937 rng(950543);std::uint64_t checks=0;
 const auto put=[&](unsigned at,unsigned value){x[at]=c::Word(dsp_lab::sign_extend(value&0xffffffu,24));if(at>=0x20000)dsp.memWriteP(at,value&0xffffff);else memory.set(MemArea_X,at,value&0xffffff);};
 const auto read=[&](c::Space,unsigned at)->std::optional<c::Word>{if(at>=x.size())return {};return x[at];};
 for(unsigned n=0;n<2048;++n){
  for(const auto range:{std::array<unsigned,2>{{0x1f38,0x1f77}},{{0x70000,0x70100}},{{0x71000,0x71100}},{{0x72000,0x72100}},{{0x73000,0x73100}},{{0x74000,0x74100}},{{0x75000,0x75100}},{{0x76000,0x76100}}})for(unsigned at=range[0];at<range[1];++at)put(at,rng());
  put(0x1f5c,0x73000);put(0x1f5d,0x74000);put(0x1f5e,n%129);put(0x71024,0x75000);put(0x71025,0x76000);put(0x71026,(n*7)%129);put(0x72024,0x75000);put(0x72025,0x76000);put(0x72026,(n*11)%129);
  const unsigned loaded=n%4==0?0:0x71000,target=n%4==1?0x1f38:n%4==2?0x71000:0x72000;put(0x54132,0x70000);put(0x54133,loaded);
  c::Journal writes;unsigned returned=target;const bool flush=n%7==0;const auto status=flush?c::flush(read,writes,returned):c::load(target,read,writes,returned);if(status!=c::Status::applied)return 1;
  const unsigned entry=flush?0x54342:0x5430b;
  const auto wr=[&](EReg reg,unsigned value){if(reg==Reg_SC)dsp.writeReg(reg,TReg5(value));else dsp.writeReg(reg,TReg24(value));};
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,target);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<200000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)return 1;
  TReg24 actualR1;dsp.readReg(Reg_R1,actualR1);++checks;if(unsigned(actualR1.var)!=returned){std::cerr<<"R1 n="<<n<<'\n';return 1;}
  for(const auto range:{std::array<unsigned,2>{{0x1f38,0x1f77}},{{0x70000,0x70100}},{{0x71000,0x71100}},{{0x72000,0x72100}},{{0x73000,0x73100}},{{0x74000,0x74100}},{{0x75000,0x75100}},{{0x76000,0x76100}},{{0x54132,0x54134}}})for(unsigned at=range[0];at<range[1];++at){const auto expected=writes.latest(at).value_or(x[at]),actual=c::Word(dsp_lab::sign_extend(memory.get(MemArea_X,at),24));++checks;if(expected!=actual){std::cerr<<"n="<<n<<" at="<<std::hex<<at<<std::dec<<" expected="<<expected<<" actual="<<actual<<'\n';return 1;}}

 }
 std::cout<<"PASS actual54342/5430B frame/save/load/detached parameters andreturnedR1 contexts=2048 exact_checks="<<checks<<'\n';
}

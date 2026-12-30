#include "virion/ti2_program_context.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
namespace c=virion::ti2::program_context;using namespace dsp56k;
int main(int argc,char**argv){
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream input(argv[1]);unsigned area,address,value;while(input>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!input.eof())return 2;
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto set=[&](unsigned at,c::Word v){memory.set(MemArea_X,at,unsigned(v)&0xffffff);};
 const auto get=[&](unsigned at){return c::Word(dsp_lab::sign_extend(memory.get(MemArea_X,at),24));};
 const auto read=[&](c::Space s,unsigned at)->std::optional<c::Word>{if(s!=c::Space::x)return {};return get(at);};
 std::mt19937 random(0x113);std::uint64_t checks=0;
 for(unsigned op=0;op<3;++op)for(unsigned row=0;row<4096;++row){
  const unsigned choices[]{0,0x1f38,0x71000,0x72000};const unsigned raw=choices[row%4],loaded=choices[(row/4)%4],selected=choices[(row/16)%4],part=row&1?0xc40:0x10000;
  const auto identity=c::Word(random()&0x7fffff);const auto oldIdentity=c::Word(random()&0x7fffff);const auto offset=c::Word(random()&0xffffff);
  set(0x54132,selected);set(0x54133,loaded);set(0x54136,oldIdentity);set(part+0x126,raw);set(raw+0x27,offset);set(raw+2,identity);set(0x1f3a,identity);
  c::Journal journal;c::Selection out;unsigned outOffset=0;
  const auto status=op==0?c::select113(raw,read,journal,out):op==1?c::select24C(part,read,journal,out):c::offset124(raw,read,journal,outOffset);
  if(status!=c::Status::applied)return 3;
  const auto expect=[&](unsigned at){return journal.latest(at).value_or(get(at));};const auto expectedSelected=expect(0x54132),expectedIdentity=expect(0x54136);
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,op==1?part:raw);dsp.setPC(op==0?0x113:op==1?0x24c:0x124);bool done=false;
  for(unsigned steps=0;steps<100;++steps){const auto pc=unsigned(dsp.getPC().var);if(memory.get(MemArea_P,pc)==0xc&&reg(Reg_SP)==0){done=true;break;}dsp.execInterpreter();}
  if(!done||get(0x54132)!=expectedSelected||get(0x54136)!=expectedIdentity||(op<2&&reg(Reg_R1)!=out.r1)||(op==2&&reg(Reg_R2)!=outOffset)){std::cerr<<"selector mismatch "<<op<<' '<<row<<'\n';return 1;}checks+=3;
 }
 std::cout<<"PASS checks="<<checks<<" scenarios=12288\n";
}

// Original interpreter qualification of retained Single-part control owners.
#include "virion/ti2_control_smooth.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <tuple>
#include <vector>
using namespace dsp56k;
namespace sm=virion::ti2_control_smooth;
using Calls=std::vector<std::tuple<unsigned,unsigned,std::int32_t>>;
int main(int argc,char**argv){
 if(argc!=4)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto load=[&](const char*path,unsigned at){std::ifstream f(path);unsigned word;while(f>>std::hex>>word)memory.set(MemArea_P,at++,word);return f.eof();};
 if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0xc27)!=0x0a71cf)return 2;
 std::ifstream clocks(argv[3]);unsigned word;for(unsigned i=0;i<22;++i){if(!(clocks>>std::hex>>word))return 2;memory.set(MemArea_X,0x48575+i,word);}
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto s24=[](unsigned v){return std::int32_t(dsp_lab::sign_extend(v&0xffffff,24));};
 constexpr std::array<unsigned,3> owners{{0x72040,0x72440,0x72840}};
 std::array<unsigned,3> modes{};std::array<std::int32_t,3> countdown{};
 unsigned selected=0,comparisons=0;Calls actual,expected;sm::Controller model(owners[0]);
 const auto prepare=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,owners[selected]);wr(Reg_R4,owners[selected]+0x169);};
 const auto run=[&](unsigned start,unsigned stop=0u){dsp.setPC(start);for(unsigned n=0;n<100000;++n){const auto pc=unsigned(dsp.getPC().var);
  if(pc==0xcb4){actual.emplace_back(reg(Reg_R1),reg(Reg_R2),s24(reg(Reg_Y0)));return true;}
  if(pc==stop||(memory.get(MemArea_P,pc)==0xc&&reg(Reg_SP)==0))return true;dsp.execInterpreter();}return false;};
 const auto compare=[&](){
  if(actual!=expected){std::cerr<<"owner callback mismatch event="<<comparisons<<'\n';return false;}
  for(unsigned i=0;i<16;++i){const auto& r=model.records()[i];const std::int32_t values[]{r.active,r.sequence,r.owner,r.receiver,r.current,r.target,r.increment};
   for(unsigned n=0;n<7;++n)if(memory.get(MemArea_X,0x49951+7*i+n)!=(unsigned(values[n])&0xffffff)){std::cerr<<"queue mismatch event="<<comparisons<<" slot="<<i<<" cell="<<n<<'\n';return false;}}
  if(s24(memory.get(MemArea_Y,owners[selected]+0x21a))!=model.countdown())return false;
  ++comparisons;return true;
 };
 std::mt19937 rng(920092);
 for(unsigned cohort=0;cohort<21;++cohort){
  model=sm::Controller(owners[0]);selected=0;modes={};countdown={};
  for(unsigned n=0;n<112;++n)memory.set(MemArea_X,0x49951+n,0);
  memory.set(MemArea_Y,0x481a1,0);memory.set(MemArea_Y,0x481a5,0x10000);
  // Real ingress inspects this callback's first P word, but the observer stops
  // at CB4 before invoking its body. No generated code substitutes a receiver.
  memory.set(MemArea_X,0x47ba2,0x4fec3);
  for(unsigned i=0;i<3;++i){selected=i;modes[i]=(cohort+i)%21;prepare();wr(Reg_Y0,modes[i]<<16);dsp.writeReg(Reg_A,TReg56(std::uint64_t(modes[i])<<40));if(!run(0x51afc))return 3;memory.set(MemArea_Y,owners[i]+0x21a,0);memory.set(MemArea_Y,owners[i]+0x167,0);}
  for(unsigned event=0;event<1024;++event){
   selected=rng()%3;if(!model.selectOwner(owners[selected],modes[selected],countdown[selected]))return 2;
   actual.clear();expected.clear();prepare();const auto kind=event<64?0:rng()%7;
   const auto apply=[&](unsigned owner,unsigned receiver,std::int32_t value){expected.emplace_back(owner,receiver,value);};
   if(kind==0){const auto q=std::int32_t(rng()%0x7f0001u);const auto d=model.receive(0x47ba2,q,true);if(!d)return 2;apply(owners[selected],d->receiver,d->value);
    wr(Reg_R2,0x47ba1);wr(Reg_Y0,unsigned(q));if(!run(0x51a10))return 3;
   }else if(kind==1){const unsigned shift=rng()%9,gate=(rng()%3)?0:owners[selected];
    const auto mode=[&](unsigned owner)->std::optional<std::int32_t>{for(unsigned i=0;i<3;++i)if(owners[i]==owner){sm::Controller c;c.setMode(modes[i]);return c.modeWord();}return {};};
    if(!model.ordinaryTickOwned(shift,gate,mode,apply))return 2;
    memory.set(MemArea_Y,0x4856b,shift);memory.set(MemArea_Y,0x481a3,gate);
    for(unsigned slot=0;slot<16;++slot){prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);if(!run(0xc1e,0xc4b))return 3;}
   }else if(kind==2){model.noteOn([&](unsigned receiver,std::int32_t value){apply(owners[selected],receiver,value);});
    if(modes[selected]==3)for(unsigned slot=0;slot<16;++slot){prepare();memory.set(MemArea_X,0,owners[selected]);wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);if(!run(0x51ab0,0x51ac7))return 3;}
   }else if(kind==3){const bool pulse=rng()%2,primary=rng()%17==0,secondary=rng()%19==0;
    model.musicalTick(pulse,primary,secondary,[&](unsigned receiver,std::int32_t value){apply(owners[selected],receiver,value);});
    memory.set(MemArea_X,0xb54,pulse?1:0);memory.set(MemArea_X,0x46eaf,primary?1:0);memory.set(MemArea_X,0xb57,secondary?1:0);
    if(!run(0x51a8b,0x51aa9))return 3;
    if(unsigned(dsp.getPC().var)==0x51aa9)for(unsigned slot=0;slot<16;++slot){prepare();memory.set(MemArea_X,0,owners[selected]);wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);if(!run(0x51ab0,0x51ac7))return 3;}
   }else if(kind==4){modes[selected]=rng()%21;model.setMode(modes[selected]);wr(Reg_Y0,modes[selected]<<16);dsp.writeReg(Reg_A,TReg56(std::uint64_t(modes[selected])<<40));if(!run(0x51afc))return 3;
   }else if(kind==5){if(!model.clearOwner(owners[selected])||!run(0x51acd))return 3;
   }else{if(!model.clearReceiver(owners[selected],0x47ba2))return 2;wr(Reg_R2,0x47ba2);if(!run(0x51add))return 3;}
   countdown[selected]=model.countdown();if(!compare())return 1;
  }
 }
 std::cout<<"PASS retained Single owners=3 states="<<comparisons<<" all21 modes per-owner mode/countdown, global/gated primary, current-owner note/music flush, exact owner/receiver retirement; max_word_error=0\n";
}

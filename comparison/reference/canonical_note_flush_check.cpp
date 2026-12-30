#include "virion/ti2_canonical_note_flush.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace n=virion::ti2::note_flush;
int main(int argc,char** argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,v;while(f>>std::hex>>area>>at>>v)memory.set(EMemArea(area),at,v);if(!f.eof())return 2;}
 const auto get=[&](n::Space area,unsigned at){return n::Word(dsp_lab::sign_extend(memory.get(area==n::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto put=[&](n::Space area,unsigned at,n::Word value){memory.set(area==n::Space::x?MemArea_X:MemArea_Y,at,unsigned(value)&0xffffffu);};
 const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v&0xffffffu));};
 const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 std::mt19937 random(980051);std::uint64_t checks=0,scenarios=0;unsigned redirects=0,callbacks=0;
 const auto word=[&](){return n::Word(dsp_lab::sign_extend(random()&0xffffffu,24));};
 // CB4 is a declared observation cut. Its deterministic instruction body
 // changes only the same words/registers as the native continuation below.
 dsp.memWriteP(0xcb4,0xaf080);dsp.memWriteP(0xcb5,0x1e00);
 for(unsigned test=0;test<4096;++test){
  const unsigned part=std::array<unsigned,3>{{0xc40,0x10000,0x72040}}[test%3],other=part+0x300;
  const unsigned mode=test%4;const bool quiet=(test/4)%3==0;
  std::map<unsigned,n::Word> expected;
  const auto seed=[&](n::Space area,unsigned at,n::Word v){put(area,at,v);expected[virion::ti2::wave_cache::key(area,at)]=v;};
  for(unsigned i=0;i<1024;++i)seed(n::Space::x,0x49800+i,0);
  for(int row=-2;row<23;++row){const unsigned at=unsigned(0x49951+7*row);
   seed(n::Space::x,at,quiet?0:((row+int(test))%3?0x10000:0));
   seed(n::Space::x,at+2,row%4==0?n::Word(other):n::Word(part));seed(n::Space::x,at+3,n::Word(0x47b52+2*(unsigned(row+2)%10)));
   seed(n::Space::x,at+4,word());seed(n::Space::x,at+5,n::Word((unsigned(row+2)*32771+test)&0x7fffffu));seed(n::Space::x,at+6,word());
  }
  seed(n::Space::x,0,word());seed(n::Space::x,3,word());seed(n::Space::y,3,word());seed(n::Space::y,0x481a2,word());seed(n::Space::x,0x70000,0);seed(n::Space::x,0x70001,word());
  const unsigned modifier=std::array<unsigned,14>{{0xffffff,1,3,7,15,31,63,127,255,639,1023,0,0x8001,0x8003}}[(test/4)%14];
  n::Registers actual{part,part+7,0x1234,0x5678,0x65,word(),word(),modifier};
  actual.m4=std::array<unsigned,7>{{0xffffff,3,63,255,0,0x8001,0x8003}}[(test/56)%7];
  auto native=actual;n::Journal journal;
  const auto read=[&](n::Space area,unsigned at)->std::optional<n::Word>{auto i=expected.find(virion::ti2::wave_cache::key(area,at));return i==expected.end()?std::nullopt:std::optional<n::Word>(i->second);};
  const auto nativeCallback=[&](n::Registers& r,unsigned,const auto& current,n::Journal& writes){
   auto count=current(n::Space::x,0x70000);if(!count)return false;
   if(!writes.stage(0x70000,*count+1)||!writes.stage(0x70001,r.y0))return false;
   if(mode==1||mode==2){r.r5=mode==1?0x49959:0x4994b;if(!writes.stage(0x481a2,n::Word(r.r5)))return false;}
   if(mode==3){if(!writes.stage(0,n::Word(other))||!writes.stage(3,0x350000)||!writes.stage(0x1000003,0x250000))return false;}
   return true;
  };
  auto status=n::process(native,read,journal,nativeCallback);if(status!=n::Status::applied){std::cerr<<"native rejected test="<<test<<" status="<<unsigned(status)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){auto e=*journal.at(i);expected[e.address]=e.value;}
  unsigned pc=0x1e00;const auto emit=[&](unsigned v){dsp.memWriteP(pc++,v);};
  emit(0x56f000);emit(0x70000);emit(0x0140c0);emit(1);emit(0x567000);emit(0x70000);emit(0x467000);emit(0x70001);
  if(mode==1||mode==2){emit(0x65f400);emit(mode==1?0x49959:0x4994b);emit(0x6d7000);emit(0x481a2);}
  if(mode==3){emit(0x56f400);emit(other);emit(0x567000);emit(0);emit(0x56f400);emit(0x350000);emit(0x567000);emit(3);emit(0x56f400);emit(0x250000);emit(0x5e7000);emit(3);}
  emit(0xc);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_M5,actual.m5);wr(Reg_M4,*actual.m4);wr(Reg_R1,actual.r1);wr(Reg_R4,actual.r4);wr(Reg_R2,*actual.r2);wr(Reg_R5,actual.r5);wr(Reg_N5,actual.n5);wr(Reg_Y1,unsigned(actual.y1));wr(Reg_Y0,unsigned(actual.y0));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x51aa9);dsp.setPC(0x1ef0);
  unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<16384)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
  const std::array<unsigned,10> observed{{reg(Reg_R1),reg(Reg_R4),reg(Reg_R2),reg(Reg_R5),reg(Reg_N5),reg(Reg_Y1),reg(Reg_Y0),reg(Reg_M5),reg(Reg_M4),reg(Reg_N4)}};
  const std::array<unsigned,10> predicted{{native.r1,native.r4,*native.r2,native.r5,native.n5,unsigned(native.y1)&0xffffffu,unsigned(native.y0)&0xffffffu,native.m5,*native.m4,native.n4}};
  for(unsigned i=0;i<observed.size();++i){++checks;if(observed[i]!=predicted[i]){std::cerr<<"register test="<<test<<" index="<<i<<" native="<<std::hex<<predicted[i]<<" original="<<observed[i]<<'\n';return 1;}}
  for(auto e:expected){auto area=e.first>>24?n::Space::y:n::Space::x;auto at=e.first&0xffffffu;++checks;if(get(area,at)!=e.second){std::cerr<<"memory test="<<test<<" at="<<std::hex<<e.first<<" native="<<e.second<<" original="<<get(area,at)<<'\n';return 1;}}
  callbacks+=unsigned(get(n::Space::x,0x70000));if((mode==1||mode==2)&&get(n::Space::x,0x70000))++redirects;++scenarios;
 }
 std::cout<<"PASS actual51AA9 explicitM5 wrapper with explicit CB4 observation cut; fixed16iterations, redirected absolute cursors, retained X0/L3, null/matching rows scenarios="<<scenarios<<" checks="<<checks<<" callbacks="<<callbacks<<" redirected_positive="<<redirects<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

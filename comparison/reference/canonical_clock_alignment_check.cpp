#include "virion/ti2_canonical_source_init.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace a=virion::ti2::canonical_source_init;
int main(int argc,char** argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream stream(argv[1]);unsigned area,at,value;while(stream>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!stream.eof())return 2;
 const auto get=[&](a::Space space,unsigned address){return a::Word(dsp_lab::sign_extend(memory.get(space==a::Space::x?MemArea_X:MemArea_Y,address),24));};
 const auto put=[&](a::Space space,unsigned address,a::Word word){memory.set(space==a::Space::x?MemArea_X:MemArea_Y,address,unsigned(word)&0xffffffu);};
 const auto read=[&](a::Space space,unsigned address)->std::optional<a::Word>{if(address>0xbffff)return {};return get(space,address);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 std::mt19937 random(970097);const auto word=[&](){return a::wrap(random()&0xffffffu);};std::uint64_t checks=0,scenarios=0;
 std::array<a::Word,22> divisors{};for(unsigned row=0;row<22;++row)divisors[row]=get(a::Space::x,0x56148+3*row);
 for(unsigned test=0;test<4096;++test){
  const unsigned part=std::array<unsigned,4>{{0xc40,0x3ff8,0x10000,0x72040}}[test%4],partY=virion::ti2::program_context::partY(part),program=test%2?0x7a000:0x1f38;
  const a::Word y1=word(),y0=word();put(a::Space::x,program+0x3e,int(part));
  const unsigned loaded=test%3?0x78000:0x79000;put(a::Space::x,0x54133,int(loaded));put(a::Space::x,part+0x126,std::array<a::Word,4>{{0,0x1f38,0x78000,0x79000}}[(test/4)%4]);
  put(a::Space::x,0x1f3a,word());put(a::Space::x,0x78002,word());put(a::Space::x,0x79002,word());put(a::Space::x,0x54132,word());put(a::Space::x,0x54136,word());
  for(unsigned row=0;row<22;++row){put(a::Space::x,0x56149+3*row,word());put(a::Space::x,0x5614a+3*row,word());}
  put(a::Space::x,0x53eb7,word());put(a::Space::x,0x53eb8,word());
  std::map<unsigned,a::Word> expected;const auto remember=[&](a::Space space,unsigned address){expected[virion::ti2::wave_cache::key(space,address)]=get(space,address);};
  for(unsigned lane=0;lane<3;++lane){const unsigned base=part+8*lane,baseY=virion::ti2::program_context::partY(base);put(a::Space::y,baseY-0x24,(test&(1u<<lane))?divisors[(test/8+lane)%22]:0);put(a::Space::x,base-0x24,word());put(a::Space::x,base-0x21,word());}
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x40;++i)remember(space,i);for(unsigned i=part-0x30;i<=part+0x130;++i)remember(space,i);for(unsigned i=partY-0x30;i<=partY+0x130;++i)remember(space,i);}
  remember(a::Space::x,0x54132);remember(a::Space::x,0x54136);
  a::Journal journal;a::ClockResult result;if(a::alignClock(program,y1,y0,read,journal,result)!=a::Status::applied)throw std::runtime_error("native reject");
  for(std::size_t i=0;i<journal.size();++i){const auto* entry=journal.at(i);expected[entry->address]=entry->value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,program);wr(Reg_R0,0x765);wr(Reg_Y1,unsigned(y1));wr(Reg_Y0,unsigned(y0));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x56119);dsp.setPC(0x1ef0);unsigned instructions=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&instructions++<16384)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("watchdog");
  for(const auto& entry:expected){const auto space=entry.first>>24?a::Space::y:a::Space::x;const auto actual=get(space,entry.first&0xffffffu);++checks;if(actual!=entry.second){std::cerr<<"test="<<test<<" address="<<std::hex<<entry.first<<" native="<<entry.second<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}}
  for(const auto& entry:std::array<std::pair<EReg,unsigned>,9>{{{Reg_R1,result.r1},{Reg_R4,result.r4},{Reg_R2,result.r2},{Reg_N1,result.n1},{Reg_N2,result.n2},{Reg_R0,result.r0.value_or(0x765)},{Reg_Y1,a::bits(result.y1)},{Reg_Y0,a::bits(result.y0)},{Reg_N4,0x169}}}){++checks;if(reg(entry.first)!=entry.second){std::cerr<<"reg="<<int(entry.first)<<" test="<<test<<" native="<<std::hex<<entry.second<<" original="<<reg(entry.first)<<'\n';throw std::runtime_error("register mismatch");}}
  ++scenarios;
 }
 std::cout<<"PASS actual56119 clock alignment canonical mutable ratios, all three clock gates, loaded/detached/null programs scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

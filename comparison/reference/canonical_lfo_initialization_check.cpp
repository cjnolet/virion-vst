#include "virion/ti2_canonical_source_voice_init.hpp"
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
 std::mt19937 random(970098);const auto word=[&](){return a::wrap(random()&0xffffffu);};std::uint64_t checks=0,scenarios=0;
 constexpr unsigned physical=0x50,peer=0x82;
 for(unsigned test=0;test<12288;++test){
  const unsigned part=std::array<unsigned,3>{{0xc40,0x10000,0x72040}}[test%3],partY=virion::ti2::program_context::partY(part);const bool shared=test%5>=3;const unsigned lane=shared?test%2:test%3;
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x80;++i)put(space,physical+i,word());for(unsigned i=part-0x40;i<part+0x130;++i)put(space,i,word());for(unsigned i=partY-0x40;i<partY+0x130;++i)put(space,i,word());}
  if(test%2)for(unsigned i=0;i<110;++i)put(a::Space::y,0x4696d+i,word());
  const auto trigger=a::Word(int(test%3)-1)*65536;put(a::Space::x,0x49238,trigger);put(a::Space::x,physical+0x30,peer);put(a::Space::y,physical+0x30,a::Word(int((test/3)%3)-1)*65536);put(a::Space::x,part+0x118,a::Word((test/9)%5)*65536);
  put(a::Space::x,3,a::Word(random()&0x7fffff));put(a::Space::y,3,word());put(a::Space::x,0x4923a,word());put(a::Space::x,part-8,a::Word(random()&0x7fffff));
  const unsigned base=part-0x27+8*lane,baseY=partY-0x27+8*lane;
  const auto waveform=std::array<unsigned,7>{{0x4f51a,0x4f525,0x334,0x4f4eb,0x4f549,0x4f55c,0x4f579}}[(test/27)%7];
  put(a::Space::x,base+1,a::Word(waveform));put(a::Space::y,baseY,a::Word(random()&0x7fffff));put(a::Space::y,baseY+1,a::Word(((test/189)%8)*0x10000+(test%64)));put(a::Space::y,baseY+3,test%4?0:3);put(a::Space::y,baseY+4,a::Word(random()&0x3fffff));
  if(waveform==0x4f579)put(a::Space::y,partY+8*lane+1,a::Word(test%64));
  put(a::Space::x,0x4c000,word());put(a::Space::x,0xe,word());put(a::Space::y,0xe,word());put(a::Space::y,0x4847a,word());
  std::map<unsigned,a::Word> expected;const auto remember=[&](a::Space space,unsigned address){expected[virion::ti2::wave_cache::key(space,address)]=get(space,address);};
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x100;++i)remember(space,i);for(unsigned i=part-0x40;i<part+0x130;++i)remember(space,i);for(unsigned i=partY-0x40;i<partY+0x130;++i)remember(space,i);}remember(a::Space::y,0x4847a);
  a::I accumulator=a::I(word())*0x1000000+(random()&0xffffffu);const auto incomingAccumulator=accumulator;unsigned r5=0x71000,n5=0x123;
  a::Journal journal;a::detail::IO<decltype(read)> io{read,journal};if(!a::detail::initializeLfo(io,part,partY,physical,lane,shared,accumulator,r5,n5)||io.status!=a::Status::applied){std::cerr<<"native reject test="<<test<<" lane="<<lane<<" shared="<<shared<<'\n';throw std::runtime_error("native reject");}
  for(std::size_t i=0;i<journal.size();++i){const auto* entry=journal.at(i);expected[entry->address]=entry->value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,partY);wr(Reg_R5,0x71000);wr(Reg_N5,0x123);wr(Reg_N0,12+3*lane);dsp.writeReg(Reg_A,TReg56(std::uint64_t(incomingAccumulator)&0xffffffffffffffu));
  const auto entry=shared?(lane?0x4f7ca:0x4f7c2):std::array<unsigned,3>{{0x359,0x360,0x376}}[lane];dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned instructions=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&instructions++<16384)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("watchdog");
  for(const auto& e:expected){const auto space=e.first>>24?a::Space::y:a::Space::x;const auto actual=get(space,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"test="<<test<<" lane="<<lane<<" shared="<<shared<<" wave="<<std::hex<<waveform<<" address="<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}}
  TReg56 actual;dsp.readReg(Reg_A,actual);++checks;if(a::I(dsp_lab::sign_extend(actual.var,56))!=accumulator){std::cerr<<"test="<<test<<" lane="<<lane<<" shared="<<shared<<" wave="<<std::hex<<waveform<<" nativeA="<<accumulator<<" originalA="<<actual.var<<'\n';throw std::runtime_error("accumulator mismatch");}
  for(const auto& e:std::array<std::pair<EReg,unsigned>,2>{{{Reg_R5,r5},{Reg_N5,n5}}}){++checks;if(reg(e.first)!=e.second){std::cerr<<"reg="<<int(e.first)<<" test="<<test<<" lane="<<lane<<" shared="<<shared<<" wave="<<std::hex<<waveform<<" native="<<e.second<<" original="<<reg(e.first)<<'\n';throw std::runtime_error("register mismatch");}}
  ++scenarios;
 }
 std::cout<<"PASS actual physical/shared LFO initializers all7wave callbacks, clock/shared/trigger gates scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

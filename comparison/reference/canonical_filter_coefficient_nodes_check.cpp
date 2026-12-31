#include "virion/ti2_canonical_filter_coefficient_nodes.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace f=virion::ti2::canonical_filter_coefficient_nodes;namespace cm=virion::ti2::canonical_memory;namespace s=virion::ti2::canonical_startup;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);auto owner=std::make_unique<DSP>(memory,&px,&py);auto& dsp=*owner;
 s::Owner native;if(native.freshOsTirusAllocation()!=s::Status::applied)return 2;std::vector<cm::Seed> seeds;unsigned area,at,value;std::ifstream stream(argv[1]);
 while(stream>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});}if(!stream.eof()||native.load(seeds.data(),seeds.size())!=s::Status::applied)return 2;
 const auto put=[&](cm::Area bank,unsigned address,int v){memory.set(bank==cm::Area::x?MemArea_X:MemArea_Y,address,unsigned(v)&0xffffffu);dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> writes;if(!writes.stage(*cm::Owner::key(bank,address),v)||native.publish(writes)!=s::Status::applied)throw std::runtime_error("fixture publication");};
 const auto read=[&](f::Space bank,unsigned address){return native.read(bank,address);};const auto wr=[&](EReg r,unsigned v){if(!dsp.writeReg(r,TReg24(v)))throw std::runtime_error("register write");};
 std::mt19937 random(0x595bd0aa);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};std::uint64_t checks=0,visits=0;f::Journal writes;
 constexpr std::array<unsigned,8> firstCallbacks{{0,0x4594c8,0x4594cd,0x4594d2,0x4594d8,0x4594e3,0x4594ee,0x4594f5}};
 constexpr std::array<unsigned,9> biquadCallbacks{{0,0x4595f1,0x4595fb,0x459606,0x45960e,0x459617,0x45961f,0x459627,0x459635}};
 for(unsigned scene=0;scene<144;++scene)for(auto entry:{f::Entry::coordinate,f::Entry::firstOrder,f::Entry::biquad})for(unsigned visit=0;visit<4;++visit){
  constexpr unsigned record=0x75000;std::array<int,7> args{};unsigned arguments=0;
  put(cm::Area::x,0x73000,word());put(cm::Area::x,0x73001,scene%7?word():0x740000);put(cm::Area::x,0x73002,word());put(cm::Area::y,0x43,*native.read(f::Space::x,0x4f059+(scene%2?4:0)));
  if(entry==f::Entry::coordinate){arguments=6;args={{0x73000,0x73001,0x73002,word(),scene%3?0x73004:0x73000,scene%3?0x73005:0x73001,0x1ef2}};}
  else if(entry==f::Entry::firstOrder){arguments=3;args={{0x73000,0x73002,int(firstCallbacks[(scene+visit)%firstCallbacks.size()]),0x1ef2,0,0,0}};}
  else{arguments=4;args={{0x73000,0x73001,0x73002,int(biquadCallbacks[(scene+visit)%biquadCallbacks.size()]),0x1ef2,0,0}};}
  for(unsigned i=0;i<=arguments;++i)put(cm::Area::x,record+i,args[i]);
  f::Context context;context.r3=record;context.modifiers.fill(scene%2?0x80ffff:0xffffff);f::Result result;writes.clear();const auto status=f::process(entry,context,read,writes,result);
  if(status!=f::Status::applied){std::cerr<<"native scene="<<scene<<" visit="<<visit<<" entry="<<std::hex<<unsigned(entry)<<" status="<<unsigned(status)<<'\n';return 1;}if(native.publish(writes)!=s::Status::applied)throw std::runtime_error("native publication");
  wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("SC5 write");for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x70000+8*i);wr(EReg(Reg_N0+i),0);wr(EReg(Reg_M0+i),context.modifiers[i]);}wr(Reg_R3,record);
  for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(word()));dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(word())*0x1000000)));dsp.writeReg(Reg_B,TReg56(std::uint64_t(std::int64_t(word())*0x1000000)));
  dsp.setPC(unsigned(entry));unsigned instructions=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&instructions++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
  TReg24 r3;dsp.readReg(Reg_R3,r3);++checks;if(unsigned(r3.var)!=result.r3||result.nextEntry!=0x1ef2)throw std::runtime_error("continuation mismatch");
  const auto compare=[&](cm::Area bank,unsigned address){const auto expected=native.read(bank,address),actual=std::optional<int>(s::rc::pointer(memory.get(bank==cm::Area::x?MemArea_X:bank==cm::Area::y?MemArea_Y:MemArea_P,address)));++checks;if(expected!=actual){std::cerr<<"memory scene="<<scene<<" visit="<<visit<<" entry="<<std::hex<<unsigned(entry)<<" callback="<<unsigned(args[arguments-1])<<" bank="<<unsigned(bank)<<" at="<<address<<" native="<<expected.value_or(0)<<" original="<<actual.value_or(0)<<'\n';throw std::runtime_error("RAM mismatch");}};
  for(unsigned address=0;address<cm::Owner::end;++address)compare(cm::Area::x,address);for(unsigned address=0;address<cm::Owner::externalBegin;++address){compare(cm::Area::y,address);compare(cm::Area::p,address);}++visits;
 }
 std::cout<<"PASS native curve/first-order/biquad coefficient nodes independent retained RAM, live tables, eight first-order/nine biquad callback modes, raw controls/rates/aliases and whole physical P/X/Y visits="<<visits<<" exact_checks="<<checks<<" max_error=0; volatile registers/flags not outputs\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

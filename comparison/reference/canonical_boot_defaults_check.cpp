#include "virion/ti2_canonical_boot_defaults.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
using namespace dsp56k;namespace b=virion::ti2::canonical_boot_defaults;namespace cm=virion::ti2::canonical_memory;namespace startup=virion::ti2::canonical_startup;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);auto dspOwner=std::make_unique<DSP>(memory,&px,&py);auto& dsp=*dspOwner;
 startup::Owner native;if(native.freshOsTirusAllocation()!=startup::Status::applied)return 2;
 std::vector<cm::Seed> seeds;std::ifstream input(argv[1]);unsigned area,at,value;while(input>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,startup::rc::pointer(value)});}if(!input.eof()||native.load(seeds.data(),seeds.size())!=startup::Status::applied)return 2;
 const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
 const auto reg=[&](EReg which){TReg24 word;dsp.readReg(which,word);return unsigned(word.var);};
 const auto accumulator=[&](EReg which){TReg56 word;dsp.readReg(which,word);return dsp_lab::sign_extend(std::uint64_t(word.var)&0xffffffffffffffULL,56);};
 const auto execute=[&](unsigned entry,const b::Registers& initial,bool startOnly=false){
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));wr(Reg_LA,0x12345);
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
  for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.memWriteP(0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
  if(startOnly)return;
  unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<10000000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"watchdog entry="<<std::hex<<entry<<" pc="<<unsigned(dsp.getPC().var)<<'\n';throw std::runtime_error("original watchdog");}
 };
 b::Registers initial;initial.m.fill(0xffffff);initial.r[7]=0x4a800;
 if(native.initializeControlLeaves()!=startup::Status::applied)return 2;
 for(unsigned entry:{0x51b0bu,0x51dc1u,0x4f6f5u,0x536fbu,0x51983u,0x50c89u,0x50bacu,0x5147eu,0x4fe94u,0x5308du})execute(entry,initial);
 // The independent candidate starts with the same explicit fresh-MMU and
 // ordered loader/leaf fixture. It never reads post-entry reference RAM.
 // PeripheralsNop is an explicit reference fixture: reads are sampled before
 // entry and writes are commands with no retained peripheral RAM image.
 const auto vectorControl=startup::rc::pointer(dsp.getPeriph(MemArea_X)->read(0xffff8f,Nop));
 const auto read=[&](auto space,unsigned address)->std::optional<int>{
  if constexpr(std::is_same_v<decltype(space),b::Space>){if(space==b::Space::x&&address==0xffff8f)return vectorControl;}
  return native.read(space,address);
 };
 execute(0x52f34,initial,true);
 std::uint64_t boundaryChecks=0;
 b::Cursor cursor;auto candidate=initial;b::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 auto writes=std::make_unique<b::Journal>();b::Result result;unsigned stages=0;
 do{
  const auto previous=cursor.stage;
  const auto status=b::step(cursor,candidate,read,*writes,result,stack,0x12345);
  if(status!=b::Status::applied){std::cerr<<"native stage="<<unsigned(cursor.stage)<<" callbacks="<<cursor.callbacks<<" status="<<unsigned(status)<<" next_pair="<<std::hex<<native.read(b::Space::y,0x48479).value_or(0)<<'\n';return 1;}
  const unsigned stop=previous==b::Stage::firstPrototype?0x52f36:
   previous==b::Stage::firstSetup||previous==b::Stage::secondSetup?0x52f75:
   previous==b::Stage::firstCatalog?(cursor.stage==b::Stage::secondSetup?0x52f3f:0x52f88):
   previous==b::Stage::secondCatalog?(cursor.stage==b::Stage::lastPrototype?0x52f44:0x52f88):0x1ef2;
  unsigned vectorCommands=0;int actualVectorCommand=0;unsigned instructions=0;do{if(unsigned(dsp.getPC().var)==0x4f175){++vectorCommands;actualVectorCommand=startup::rc::pointer(dsp.getPeriph(MemArea_X)->read(0xffff8f,Nop)|2u);}dsp.execInterpreter();if(++instructions>1000000)throw std::runtime_error("boundary watchdog");}while(unsigned(dsp.getPC().var)!=stop);
  for(unsigned i=0;i<writes->size();++i){const auto&e=*writes->at(i);if(writes->latest(e.address)!=e.value)continue;if(e.address==0xffff8f){++boundaryChecks;if(vectorCommands!=1||e.value!=actualVectorCommand)throw std::runtime_error("vector command mismatch");continue;}const auto area=e.address>>24;const auto actual=startup::rc::pointer(memory.get(area==2?MemArea_P:area==1?MemArea_Y:MemArea_X,e.address&0xffffffu));++boundaryChecks;if(actual!=e.value){std::cerr<<"boundary phase="<<unsigned(previous)<<" callbacks="<<cursor.callbacks<<" callback="<<std::hex<<result.callback<<" key="<<e.address<<" native="<<e.value<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const auto expected=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++boundaryChecks;if(expected!=actual){std::cerr<<"boundary register phase="<<unsigned(previous)<<" callbacks="<<cursor.callbacks<<" callback="<<std::hex<<result.callback<<" bank="<<bank<<" index="<<i<<" native="<<expected<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<4;++i){const int expected=std::array<int,4>{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}}[i],actual=startup::rc::pointer(reg(EReg(Reg_X0+i)));++boundaryChecks;if(expected!=actual){std::cerr<<"boundary data phase="<<unsigned(previous)<<" callbacks="<<cursor.callbacks<<" callback="<<std::hex<<result.callback<<" index="<<i<<" native="<<expected<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto expected=i?candidate.b:candidate.a,actual=accumulator(i?Reg_B:Reg_A);++boundaryChecks;if(expected!=actual){std::cerr<<"boundary accumulator phase="<<unsigned(previous)<<" callbacks="<<cursor.callbacks<<" callback="<<std::hex<<result.callback<<" index="<<i<<" native="<<expected<<" original="<<actual<<'\n';return 1;}}
  auto ramWrites=std::make_unique<b::Journal>();for(unsigned i=0;i<writes->size();++i){const auto&e=*writes->at(i);if(e.address!=0xffff8f&&!ramWrites->stage(e.address,e.value))throw std::runtime_error("RAM journal capacity");}
  if(native.publish(*ramWrites)!=startup::Status::applied)throw std::runtime_error("native publication");writes->clear();if(++stages>1100)throw std::runtime_error("native watchdog");
 }while(!result.complete);
 std::uint64_t checks=0;
 for(unsigned area=0;area<3;++area)for(unsigned address=0;address<cm::Owner::end;++address){
  if(address>=0x1ef0&&address<=0x1ef2)continue;
  const auto wanted=native.read(area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,address);const auto actual=startup::rc::pointer(memory.get(EMemArea(area),address));++checks;
  if(!wanted||*wanted!=actual){std::cerr<<"memory area="<<area<<" at="<<std::hex<<address<<" native="<<(wanted?*wanted:0)<<" original="<<actual<<'\n';return 1;}
 }
 for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i],actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(wanted!=actual){std::cerr<<"register bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
 for(unsigned i=0;i<4;++i){const int wanted=std::array<int,4>{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}}[i],actual=startup::rc::pointer(reg(EReg(Reg_X0+i)));++checks;if(wanted!=actual){std::cerr<<"data index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
 for(unsigned i=0;i<2;++i){const auto wanted=i?candidate.b:candidate.a,actual=accumulator(i?Reg_B:Reg_A);++checks;if(wanted!=actual){std::cerr<<"accumulator index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
 std::cout<<"PASS uncut52F34 cold default catalogs/prototypes callbacks="<<cursor.callbacks<<" stages="<<stages<<" boundary_checks="<<boundaryChecks<<" exact_checks="<<checks<<" max_error=0; explicit loader/control-leaf fixture, paused original peripherals, no complete device boot claim\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

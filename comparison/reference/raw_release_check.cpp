#include "virion/ti2_canonical_startup.hpp"
#include "virion/ti2_canonical_cache_resources.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#include <stdexcept>
using namespace dsp56k;namespace s=virion::ti2::canonical_startup;namespace cm=virion::ti2::canonical_memory;namespace cr=virion::ti2::canonical_resources;namespace wc=virion::ti2::wave_cache;
int main(int argc,char**argv){try{if(argc!=3)return 2;std::vector<cm::Seed> seeds;{std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});if(!f.eof())return 2;}std::uint64_t checks=0;
 for(unsigned scenario=0;scenario<32;++scenario){DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);s::Owner owner;if(owner.freshOsTirusAllocation()!=s::Status::applied||owner.load(seeds.data(),seeds.size())!=s::Status::applied||owner.initializeHeap()!=s::Status::applied)throw std::runtime_error("load");for(const auto& seed:seeds){const auto area=seed.area==cm::Area::p?MemArea_P:seed.area==cm::Area::x?MemArea_X:MemArea_Y;if(area==MemArea_P||seed.address>=0x20000)dsp.memWriteP(seed.address,s::rc::address(seed.value));else memory.set(area,seed.address,s::rc::address(seed.value));}
  const auto wr=[&](EReg r,unsigned value){if(r==Reg_SC)dsp.writeReg(r,TReg5(value));else dsp.writeReg(r,TReg24(value));};const auto run=[&](unsigned entry){wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("timeout");};run(0x53c3b);
  const auto read=[&](wc::Space area,unsigned at){return owner.read(area,at);};const auto readX=[&](unsigned at){return owner.read(cm::Area::x,at);};const auto writable=[&](unsigned at){return owner.writable(at);};virion::ti2::source_bindings::Journal prior;
  const auto allocate=[&](unsigned count){const auto first=s::allocateRaw(s::Word(count),readX,writable,prior);if(!first||owner.publish(prior)!=s::Status::applied)throw std::runtime_error("allocate");prior.clear();wr(Reg_Y0,count);run(0x53b0f);return s::rc::address(*first);};
  const auto prefix=allocate(5),count=scenario<24?3u:40u+scenario,target=allocate(count),suffix=allocate(7);
  const auto release=[&](unsigned first,unsigned words){
   namespace literal=virion::ti2::canonical_release;
   auto plan=std::make_unique<wc::Plan>();cr::FreeRegisters projected;const unsigned r3=0x45678+scenario;
   wr(Reg_Y0,words);wr(Reg_Y1,first);wr(Reg_R3,r3);
   const auto reg=[&](EReg id){TReg24 value;if(!dsp.readReg(id,value))throw std::runtime_error("read register");return unsigned(value.var);};
   literal::Registers actual;actual.m.fill(0xffffff);
   for(unsigned i=0;i<8;++i){actual.r[i]=reg(EReg(Reg_R0+i));actual.n[i]=reg(EReg(Reg_N0+i));}
   actual.x0=s::rc::pointer(reg(Reg_X0));actual.x1=s::rc::pointer(reg(Reg_X1));actual.y0=s::rc::pointer(reg(Reg_Y0));actual.y1=s::rc::pointer(reg(Reg_Y1));
   for(unsigned i=0;i<2;++i){TReg56 value;if(!dsp.readReg(i?Reg_B:Reg_A,value))throw std::runtime_error("read accumulator");(i?actual.b:actual.a)=dsp_lab::sign_extend(value.var,56);}
   auto cpu=std::make_unique<literal::Journal>();
   if(cr::stageReleaseRange(read,*owner.resourceManager(),first,s::Word(words),r3,prior,*plan,projected)!=wc::Status::applied)throw std::runtime_error("release projection");
   if(virion::ti2::canonical_cache_resources::release(actual,read,*owner.resourceManager(),prior,*plan,*cpu)!=wc::Status::applied||owner.publish(*plan)!=s::Status::applied)throw std::runtime_error("canonical resource composition");
   for(unsigned i=0;i<cpu->size();++i){const auto& write=*cpu->at(i);if((write.address&0xffffffu)>=0xffff80)continue;const auto wanted=owner.read(cm::Area(write.address>>24),write.address&0xffffffu);++checks;if(!wanted||*wanted!=*cpu->latest(write.address))throw std::runtime_error("literal/resource RAM disagreement");}
   run(0x53bdc);
   for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){++checks;const auto wanted=bank==0?actual.r[i]:bank==1?actual.n[i]:actual.m[i];if(reg(EReg((bank==0?Reg_R0:bank==1?Reg_N0:Reg_M0)+i))!=wanted){std::cerr<<"full register scenario="<<scenario<<" count="<<words<<" bank="<<bank<<" index="<<i<<'\n';throw std::runtime_error("full registers");}}
   const std::array<s::Word,4> data{{actual.x0,actual.x1,actual.y0,actual.y1}};
   for(unsigned i=0;i<4;++i){++checks;if(data[i]!=s::rc::pointer(reg(EReg(Reg_X0+i))))throw std::runtime_error("full data registers");}
   for(unsigned i=0;i<2;++i){TReg56 value;if(!dsp.readReg(i?Reg_B:Reg_A,value))throw std::runtime_error("read returned accumulator");++checks;if(dsp_lab::sign_extend(value.var,56)!=(i?actual.b:actual.a))throw std::runtime_error("full accumulators");}
   checks+=4;if(actual.y0!=projected.y0||actual.y1!=projected.y1||actual.r[3]!=projected.r3||actual.r[6]!=projected.r6)throw std::runtime_error("register projection disagreement");
   const auto& manager=*owner.resourceManager();
   if(manager.dma.pendingBlock){checks+=4;if(manager.dma.source!=px.getDMA().getDSR(0)||manager.dma.destination!=px.getDMA().getDDR(0)||s::rc::address(manager.dma.counter)!=px.getDMA().getDCO(0)||(manager.dma.control&0x7fffffu)!=(px.getDMA().getDCR(0)&0x7fffffu))throw std::runtime_error("DMA register disagreement");if(!(px.getDMA().getDCR(0)&0x800000)&&!dsp.hasPendingInterrupt(0x18))throw std::runtime_error("DMA without genuine pending event");}
  };
  if(scenario&1)release(prefix,5);if(scenario&2)release(suffix,7);release(target,count);
  for(unsigned area=0;area<3;++area)for(unsigned at=0;at<cm::Owner::end;++at){if(at==0x1ef0||at==0x1ef1)continue;const auto value=owner.read(area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at);if(!value)throw std::runtime_error("absent");++checks;const auto actual=s::rc::pointer(memory.get(EMemArea(area),at));if(*value!=actual){std::cerr<<"scenario="<<scenario<<" area="<<area<<" at="<<std::hex<<at<<std::dec<<" native="<<*value<<" original="<<actual<<'\n';throw std::runtime_error("mismatch");}}
 }
 std::cout<<"PASS raw53BDC release CPU-fill/free/coalescing, full canonical/resource RAM agreement, all returned R/N/M/data/accumulators and genuine DMA registers/event contexts=32 exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

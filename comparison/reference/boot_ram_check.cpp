#include "virion/ti2_canonical_startup.hpp"
#include "virion/ti2_boot_ram.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#include <stdexcept>
using namespace dsp56k;namespace s=virion::ti2::canonical_startup;namespace cm=virion::ti2::canonical_memory;namespace b=virion::ti2::boot_ram;
int main(int argc,char**argv){try{
 if(argc!=3)return 2;std::vector<cm::Seed> seeds;{std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});if(!f.eof())return 2;}
 std::uint64_t checks=0;
 for(unsigned core=0;core<2;++core){DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);s::Owner owner;
  if(owner.freshOsTirusAllocation()!=s::Status::applied||owner.load(seeds.data(),seeds.size())!=s::Status::applied)throw std::runtime_error("load");for(const auto& seed:seeds){const auto area=seed.area==cm::Area::p?MemArea_P:seed.area==cm::Area::x?MemArea_X:MemArea_Y;if(area==MemArea_P||seed.address>=0x20000)dsp.memWriteP(seed.address,s::rc::address(seed.value));else memory.set(area,seed.address,s::rc::address(seed.value));}
  const auto wr=[&](EReg r,unsigned value){if(r==Reg_SC)dsp.writeReg(r,TReg5(value));else dsp.writeReg(r,TReg24(value));};wr(Reg_SR,0x880300);wr(Reg_SP,0);wr(Reg_SC,0);
  const auto segment=[&](unsigned first,unsigned end){dsp.setPC(first);unsigned steps=0;while(unsigned(dsp.getPC().var)!=end&&steps++<1000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=end)throw std::runtime_error("segment timeout");};
  const auto call=[&](unsigned entry){wr(Reg_SP,0);wr(Reg_SC,0);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);segment(0x1ef0,0x1ef2);};
  const auto read=[&](cm::Area area,unsigned at){return owner.read(area,at);};auto writes=std::make_unique<b::Journal>();if(b::initialize(core?b::Core::slave:b::Core::master,read,*writes)!=b::Status::applied||owner.publish(*writes)!=s::Status::applied)throw std::runtime_error("boot ram");
  segment(0x51f8f,0x51fa3);px.getHDI08().writeHDR(core?0x8000:0);segment(0x51fb6,0x51fbd);if(core)segment(0x51f54,0x51f67);segment(0x51ff8,0x51ffc);call(0x523c8);
  const auto compare=[&](const char* phase){for(unsigned area=0;area<3;++area)for(unsigned at=0;at<cm::Owner::end;++at){if(at==0x1ef0||at==0x1ef1)continue;const auto value=owner.read(area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at);if(!value)throw std::runtime_error("absent fresh allocation");++checks;if(*value!=s::rc::pointer(memory.get(EMemArea(area),at))){std::cerr<<phase<<" core="<<core<<" area="<<area<<" at="<<std::hex<<at<<std::dec<<" native="<<*value<<" original="<<s::rc::pointer(memory.get(EMemArea(area),at))<<'\n';throw std::runtime_error("mismatch");}}};compare("boot");
  writes->clear();if(b::initializeInputScratch(read,*writes)!=b::Status::applied||owner.publish(*writes)!=s::Status::applied)throw std::runtime_error("input scratch");call(0x505d6);call(0x5222b);compare("scratch");
  const s::Word r5=s::Word(0x12345+core);wr(Reg_R5,unsigned(r5));writes->clear();if(b::postDefaults(read,r5,*writes)!=b::Status::applied||owner.publish(*writes)!=s::Status::applied)throw std::runtime_error("post defaults");
  for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);call(0x52f29);call(0x4f8b3);call(0x4fe94);call(0x505d6);call(0x5222b);call(0x5308d);compare("post defaults");
  for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);writes->clear();if(b::randomizeSharedNoise(read,*writes)!=b::Status::applied||owner.publish(*writes)!=s::Status::applied)throw std::runtime_error("shared noise");call(0x922);compare("random seed");
 }
 std::cout<<"PASS actual master/slave cold RAM ring,role/patchedP/table stores,input scratch andcanonicalP922sharednoise checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

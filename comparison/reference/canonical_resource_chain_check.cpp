#include "virion/ti2_canonical_startup.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <memory>
using namespace dsp56k;namespace s=virion::ti2::canonical_startup;namespace cm=virion::ti2::canonical_memory;namespace wc=virion::ti2::wave_cache;
int main(int argc,char**argv){try{
 if(argc!=3)return 2;
 std::vector<cm::Seed> seeds;{std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});if(!f.eof())return 2;}
 std::uint64_t checks=0;
 for(unsigned scenario=0;scenario<32;++scenario){
 DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 s::Owner owner;if(owner.freshOsTirusAllocation()!=s::Status::applied)throw std::runtime_error("fresh");
 const auto wr=[&](EReg r,unsigned v){if(r==Reg_SC)dsp.writeReg(r,TReg5(v));else dsp.writeReg(r,TReg24(v));};
 const auto run=[&](unsigned entry){wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("timeout");};

  px.reset();py.reset();for(const auto& seed:seeds){const auto area=seed.area==cm::Area::p?MemArea_P:seed.area==cm::Area::x?MemArea_X:MemArea_Y;if(area==MemArea_P||seed.address>=0x20000)dsp.memWriteP(seed.address,s::rc::address(seed.value));else memory.set(area,seed.address,s::rc::address(seed.value));}
  if(owner.load(seeds.data(),seeds.size())!=s::Status::applied||owner.initializeHeap()!=s::Status::applied)throw std::runtime_error("heap");run(0x53c3b);
  const auto set=[&](unsigned at,s::Word value){virion::ti2::source_bindings::Journal writes;if(!writes.stage(at,value)||owner.publish(writes)!=s::Status::applied)throw std::runtime_error("fixture store");if(at>=0x20000)dsp.memWriteP(at,s::rc::address(value));else memory.set(MemArea_X,at,s::rc::address(value));};
  set(0x1f80,0);set(0x1f8a,0);
  const auto read=[&](unsigned at){return owner.read(cm::Area::x,at);};const auto writable=[&](unsigned at){return owner.writable(at);};virion::ti2::source_bindings::Journal prior;
  unsigned queued=0;
  if(scenario%3){const auto block=s::allocateLinked(33,0x1f80,read,writable,prior);if(!block||owner.publish(prior)!=s::Status::applied)throw std::runtime_error("queue allocation");prior.clear();wr(Reg_R6,0x1f80);wr(Reg_Y0,33);run(0x53b71);queued=s::rc::address(*block)-2;set(0x53b09,s::Word(queued));set(0x53b0a,s::Word(queued));set(0x53b0b,scenario%3==1?s::Word(queued):0);set(0x53b0c,0);}
  for(unsigned block=0;block<1+scenario%4;++block){const unsigned count=scenario%7==0?0:(scenario*17+block*13)%161;const auto payload=s::allocateLinked(s::Word(count),0x1f8a,read,writable,prior);if(!payload)throw std::runtime_error("incoming allocation");wr(Reg_R6,0x1f8a);wr(Reg_Y0,count);run(0x53b71);}
  auto pending=std::make_unique<wc::Plan>();const unsigned actualR3=0x34567+scenario;if(owner.stageDeferChain(0x1f8a,actualR3,prior,*pending)!=s::Status::applied)throw std::runtime_error("native stage");if(owner.publish(*pending)!=s::Status::applied)throw std::runtime_error("native publish");wr(Reg_R6,0x1f8a);wr(Reg_R3,actualR3);run(0x53beb);
  for(unsigned area=0;area<3;++area)for(unsigned at=0;at<cm::Owner::end;++at){if(at==0x1ef0||at==0x1ef1)continue;const auto value=owner.read(area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at);if(!value)continue;++checks;if(*value!=s::rc::pointer(memory.get(EMemArea(area),at))){std::cerr<<"scenario="<<scenario<<" area="<<area<<" at="<<std::hex<<at<<std::dec<<" native="<<*value<<" original="<<s::rc::pointer(memory.get(EMemArea(area),at))<<'\n';throw std::runtime_error("mismatch");}}
 }
 std::cout<<"PASS actual53BEB staged allocation forwarding, empty/pending/completed queue service, header reclamation, free-table merge, chain clear/append andgenuineDMAarm/fill scenarios=32 exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

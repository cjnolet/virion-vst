#include "virion/ti2_canonical_startup.hpp"
#include "virion/ti2_part_snapshot.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#include <stdexcept>
using namespace dsp56k;namespace s=virion::ti2::canonical_startup;namespace cm=virion::ti2::canonical_memory;namespace b=virion::ti2::part_snapshot;
int main(int argc,char**argv){try{
 if(argc!=8)return 2;std::vector<cm::Seed> seeds;{std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});if(!f.eof())return 2;}
 DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);s::Owner owner;if(owner.freshOsTirusAllocation()!=s::Status::applied)throw std::runtime_error("fresh");
 const auto wr=[&](EReg r,unsigned value){if(r==Reg_SC)dsp.writeReg(r,TReg5(value));else dsp.writeReg(r,TReg24(value));};const auto run=[&](unsigned entry){wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("timeout");};
 const auto bytes=[](const char* path){std::ifstream f(path,std::ios::binary);return std::vector<std::uint8_t>{std::istreambuf_iterator<char>(f),{}};};
 auto data=bytes(argv[3]);auto primary=virion::ti2::primary_receivers::Resources::parse(data.data(),data.size());data=bytes(argv[4]);auto metadata=virion::ti2_control_receivers::Metadata::parse(data.data(),data.size());data=bytes(argv[5]);auto lfo=virion::ti2::lfo_control::Resources::parse(data.data(),data.size());data=bytes(argv[6]);auto envelope=virion::ti2::part_control::Resources::parse(data.data(),data.size());data=bytes(argv[7]);auto noise=virion::ti2::noise_color::Resources::parse(data.data(),data.size());
 virion::ti2::canonical_control::Receiver receiver;if(!primary||!metadata||!lfo||!envelope||!noise||!receiver.initialize({{*primary,*lfo,*envelope},*noise},*metadata))throw std::runtime_error("resources");
 std::uint64_t checks=0;
 for(unsigned scenario=0;scenario<64;++scenario){for(const auto& seed:seeds){const auto area=seed.area==cm::Area::p?MemArea_P:seed.area==cm::Area::x?MemArea_X:MemArea_Y;if(area==MemArea_P||seed.address>=0x20000)dsp.memWriteP(seed.address,s::rc::address(seed.value));else memory.set(area,seed.address,s::rc::address(seed.value));}if(owner.load(seeds.data(),seeds.size())!=s::Status::applied||owner.initializeHeap()!=s::Status::applied)throw std::runtime_error("heap");run(0x53c3b);
  b::Journal fixture;const auto set=[&](b::Space space,unsigned at,s::Word value){if(!fixture.stage(virion::ti2::wave_cache::key(space,at),value))throw std::runtime_error("fixture capacity");if(at>=0x20000)dsp.memWriteP(at,s::rc::address(value));else memory.set(space==b::Space::x?MemArea_X:MemArea_Y,at,s::rc::address(value));};
  const unsigned part=0x60040,partY=part+0x169,descriptor=0x64000;
  for(unsigned i=0;i<0x2d2;++i)set(b::Space::x,part-0x40+i,s::rc::pointer((scenario*37+i*17)&0xffffff));
  for(unsigned i=0;i<0xe2;++i)set(b::Space::x,0x62000+i,s::Word(i+scenario));
  set(b::Space::x,descriptor+0x3e,part);set(b::Space::x,0x54132,0x66000);set(b::Space::x,0x1f3a,s::Word(0x100000+scenario%16));set(b::Space::x,0x1f4e,0);
  set(b::Space::y,0,partY);set(b::Space::y,partY+0x9e,0x62000);set(b::Space::x,part+0x95,scenario%3?0:0x10000);set(b::Space::y,partY+0x99,scenario%5?0x10000:0);set(b::Space::y,partY+0x118,scenario%2?0x50000:0x40000);set(b::Space::x,part+0x117,s::Word((int(scenario%3)-1)*65536));
  set(b::Space::x,0x48469+scenario%16,part);set(b::Space::y,0x48468,scenario%2?part:part+1);set(b::Space::x,0x4994e,scenario%3?part:part+1);set(b::Space::x,0x49236,1+scenario%55);
  for(unsigned row=0;row<16;++row){set(b::Space::x,0x49951+7*row,0);set(b::Space::x,0x49953+7*row,part);}
  if(scenario%5){const unsigned at=0x49951+7*(scenario%16);set(b::Space::x,at,1);set(b::Space::x,at+3,s::Word(metadata->binding((scenario/16)%2?64:163)->descriptor));set(b::Space::x,at+4,0);set(b::Space::x,at+5,s::Word(scenario%3?(scenario%128)*65536:0));}
  for(unsigned voice=0;voice<55;++voice){set(b::Space::x,0x50+50*voice+0x2c,voice%3?part:part+1);set(b::Space::y,0x50+50*voice+0x2c,s::Word((int((voice+scenario)%10)-4)*65536));}
  set(b::Space::x,part+0x119,scenario%3?0x40000:0);set(b::Space::y,0x481a6,scenario%11?0:0x10000);
  set(b::Space::x,part+0x95,scenario%4==0?0:scenario%4==1?0x51607:scenario%4==2?0x51600:0x51601);
  set(b::Space::y,partY+0x97,s::Word(part+0xa1+scenario%17));set(b::Space::x,part+0x9a,s::Word(scenario%17));
  for(unsigned key=0;key<16;++key){set(b::Space::x,part+0xa1+key,s::Word((40+key)*65536));set(b::Space::y,partY+0xa1+key,s::Word((60+key)*65536+(key%2)));}
  if(owner.publish(fixture)!=s::Status::applied)throw std::runtime_error("fixture publication");b::Journal writes;const auto read=[&](b::Space area,unsigned at){return owner.read(area,at);};const auto writable=[&](unsigned at){return owner.writable(at);};unsigned returned=descriptor;b::Context context;context.callback.m0=-1;context.callback.m1=-1;context.callback.m4=-1;context.callback.m5=-1;context.count=1;context.returnPCs[0]=0x1ef2;context.y1=s::Word(0x63000+scenario);context.y0=s::Word(0x2e + scenario);
  const auto status=b::process(descriptor,context,receiver,read,writable,writes,returned);if(status!=b::Status::applied)throw std::runtime_error("native snapshot "+std::to_string(unsigned(status)));if(owner.publish(writes)!=s::Status::applied)throw std::runtime_error("native publication");wr(Reg_R1,descriptor);wr(Reg_Y1,s::rc::address(context.y1));wr(Reg_Y0,s::rc::address(context.y0));run(0x561ec);
  TReg24 r1;dsp.readReg(Reg_R1,r1);++checks;if(unsigned(r1.var)!=returned)throw std::runtime_error("R1");
  for(unsigned area=0;area<3;++area)for(unsigned at=0;at<cm::Owner::end;++at){if(at==0x1ef0||at==0x1ef1)continue;const auto value=owner.read(area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at);if(!value)throw std::runtime_error("absent");++checks;const auto actual=s::rc::pointer(memory.get(EMemArea(area),at));if(*value!=actual){std::cerr<<"scenario="<<scenario<<" area="<<area<<" at="<<std::hex<<at<<std::dec<<" native="<<*value<<" original="<<actual<<'\n';throw std::runtime_error("mismatch");}}
 }
 std::cout<<"PASS actual561EC pending-control including sustain snapshot, both physical-control branches, pattern/part copies and retained owner replacement contexts=64 exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

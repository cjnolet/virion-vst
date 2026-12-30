#include "virion/ti2_canonical_source_voice_init.hpp"
#include "virion/ti2_canonical_control_receivers.hpp"
#include <vector>
#include <string>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace a=virion::ti2::canonical_source_init;
struct Context {std::optional<a::Word> m0,m1,m5,m6,r5,n5,r3,r6;};
struct Call {unsigned entry=0x564cb,physical=0,program=0; a::Word pitch=0,velocity=0;Context context;};
int main(int argc,char** argv){try{
 if(argc!=8&&argc!=9)return 2;
 const bool controllers=argc==9;
 if(controllers&&std::string(argv[8])!="controllers")return 2;
 const auto bytes=[](const char* p){std::ifstream f(p,std::ios::binary);return std::vector<std::uint8_t>{std::istreambuf_iterator<char>(f),{}};};
 auto b=bytes(argv[2]);auto primary=virion::ti2::primary_receivers::Resources::parse(b.data(),b.size());
 b=bytes(argv[3]);auto metadata=virion::ti2_control_receivers::Metadata::parse(b.data(),b.size());
 b=bytes(argv[4]);auto lfo=virion::ti2::lfo_control::Resources::parse(b.data(),b.size());
 b=bytes(argv[5]);auto envelope=virion::ti2::part_control::Resources::parse(b.data(),b.size());
 b=bytes(argv[6]);auto noise=virion::ti2::noise_color::Resources::parse(b.data(),b.size());
 b=bytes(argv[7]);auto matrix=virion::ti2::matrix_words::Resources::parse(b.data(),b.size());
 if(!primary||!metadata||!lfo||!envelope||!noise||!matrix)return 2;
 virion::ti2::canonical_control::Receiver receiver;if(!receiver.initialize({{*primary,*lfo,*envelope},*noise},*metadata))return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream stream(argv[1]);unsigned area,at,value;while(stream>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!stream.eof())return 2;
 const auto get=[&](a::Space space,unsigned address){return a::Word(dsp_lab::sign_extend(memory.get(space==a::Space::x?MemArea_X:MemArea_Y,address),24));};
 const auto put=[&](a::Space space,unsigned address,a::Word word){memory.set(space==a::Space::x?MemArea_X:MemArea_Y,address,unsigned(word)&0xffffffu);};
 const auto read=[&](a::Space space,unsigned address)->std::optional<a::Word>{if(address>0xbffff)return {};return get(space,address);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 std::mt19937 random(970099);const auto word=[&](){return a::wrap(random()&0xffffffu);};std::uint64_t checks=0,scenarios=0;
 constexpr unsigned physical=0x50,peer=0x82,expanded=0x45c80,peerExpanded=0x45cbb;
 for(unsigned test=0;test<4096;++test){
  const unsigned part=std::array<unsigned,3>{{0xc40,0x10000,0x72040}}[test%3],partY=virion::ti2::program_context::partY(part);
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x80;++i)put(space,physical+i,word());for(unsigned i=part-0x40;i<part+0x130;++i)put(space,i,word());for(unsigned i=partY-0x40;i<partY+0x130;++i)put(space,i,word());}
  for(unsigned i=0;i<0x3b;++i){put(a::Space::x,expanded+i,word());put(a::Space::x,peerExpanded+i,word());}
  put(a::Space::x,0,part);put(a::Space::y,0,partY);put(a::Space::x,2,physical);put(a::Space::y,2,expanded);put(a::Space::x,physical+0x2b,expanded);put(a::Space::x,peer+0x2b,peerExpanded);
  const auto pitch=a::Word((24+random()%73)*65536+random()%65536),velocity=a::Word((1+random()%127)*66052);
  put(a::Space::x,3,pitch);put(a::Space::y,3,velocity);put(a::Space::x,0x49238,a::Word(int(test%3)-1)*65536);put(a::Space::x,0x49239,test%2?-0x20000:0);
  put(a::Space::x,physical+0x30,peer);put(a::Space::y,physical+0x30,a::Word(int((test/3)%3)-1)*65536);put(a::Space::x,part+0x118,a::Word((test/9)%5)*65536);put(a::Space::y,partY+0x118,test%2?0x10000:0);
  put(a::Space::x,part-8,a::Word(int(test%13)-6)*65536);put(a::Space::x,part-0xa,a::Word(int(test%7)-3)*65536);put(a::Space::x,part+0x111,a::Word((test/45)%3)*65536);put(a::Space::x,part+0xf,test%4?a::Word((test%128)*65536):0);put(a::Space::x,part+0x20,test%5?0xa92:0x50201);
  put(a::Space::x,part+0xb2,test%2);put(a::Space::y,partY+0xb2,0);put(a::Space::x,part+0xca,test%2?1:0);put(a::Space::x,part+0xcb,test%3?1:0);
  for(unsigned lane=0;lane<3;++lane){const auto base=part-0x27+8*lane,baseY=partY-0x27+8*lane;const auto waveform=std::array<unsigned,7>{{0x4f51a,0x4f525,0x334,0x4f4eb,0x4f549,0x4f55c,0x4f579}}[(test/15+lane)%7];
   put(a::Space::x,base+1,a::Word(waveform));put(a::Space::y,baseY,a::Word(random()&0x7fffff));put(a::Space::y,baseY+1,a::Word(((test/105+lane)%8)*0x10000+test%64));put(a::Space::y,baseY+3,test%4?0:3);put(a::Space::y,baseY+4,a::Word(random()&0x3fffff));
   if(controllers||waveform==0x4f579)put(a::Space::y,partY+8*lane+1,controllers?0:a::Word(test%64));
  }
  if(test%2)for(unsigned i=0;i<110;++i)put(a::Space::y,0x4696d+i,word());
  put(a::Space::x,0x484b7,a::Word(int(test%3)-1)*65536);for(unsigned address:{0x48159u,0x4815du,0x48165u})put(a::Space::x,address,a::Word(random()&0x3fffff));put(a::Space::x,0x48161,test%2);
  for(unsigned i=0;i<4;++i)put(a::Space::x,0x4c000+i,word());put(a::Space::x,0xe,word());put(a::Space::y,0xe,word());put(a::Space::y,0x4847a,word());put(a::Space::y,0x46ac1,a::Word(test%4));put(a::Space::y,0x46ac2,word());put(a::Space::y,0x46ac3,word());
  // Explicit current custom-selector0 makes the fourteen-target cohort a
  // legal controlled intervention even when a route changes the LFO type.
  const unsigned destination=controllers?std::array<unsigned,14>{{1,10,68,80,136,67,79,135,71,83,69,81,72,84}}[(test/2)%14]:10;
  // Actual dynamic source caches and twenty ordinary target records.
  for(unsigned at:{0x481a9u,0xb4fu,0xb50u,0x55fe4u})put(a::Space::x,at,0);
  put(a::Space::y,0x481a6,0);
  for(unsigned i=0;i<20;++i){
   put(a::Space::x,0x481ab+i,0);put(a::Space::y,partY+0xc1+i,int(3*i));
   put(a::Space::x,part+0xc1+i,int(i%2?0x10000:-0x10000));
   put(a::Space::x,part+0xd5+3*i,int(metadata->binding(destination)->descriptor));
   virion::ti2::MatrixTarget target(0x400000);put(a::Space::x,part+0xd6+3*i,target.high());put(a::Space::x,part+0xd7+3*i,a::wrap(target.low()));
  }
  const std::array<unsigned,6> offsets{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
  for(unsigned i=0;i<offsets.size();++i){put(a::Space::x,part+offsets[i],int(matrix->sources[19+(test+i)%21].callback));put(a::Space::y,partY+offsets[i]-1,0);}
  put(a::Space::x,part+0xca,0);put(a::Space::x,part+0xcb,0);
  std::map<unsigned,a::Word> expected;const auto remember=[&](a::Space space,unsigned address){expected[virion::ti2::wave_cache::key(space,address)]=get(space,address);};
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x100;++i)remember(space,i);for(unsigned i=part-0x40;i<part+0x130;++i)remember(space,i);for(unsigned i=partY-0x40;i<partY+0x130;++i)remember(space,i);for(unsigned i=0;i<0x76;++i)remember(space,expanded+i);}
  for(unsigned i=0;i<4;++i)remember(a::Space::x,0x4c000+i);for(unsigned i=0;i<3;++i)remember(a::Space::y,0x46ac1+i);remember(a::Space::y,0x4847a);remember(a::Space::x,0x4923a);
  Call invocation;invocation.physical=physical;invocation.program=0x75000;invocation.pitch=pitch;invocation.velocity=velocity;invocation.context={-1,-1,-1,a::Word(test%2?-1:0x3f),a::Word(0x71000),a::Word(0x123),a::Word(0x65432),a::Word(0x76543)};
  a::Journal journal;a::VoiceOwner<> owner;if(!owner.initialize(receiver,*matrix))return 2;if(!owner(invocation,read,journal)){std::cerr<<"native reject test="<<test<<'\n';throw std::runtime_error("native reject");}
  for(std::size_t i=0;i<journal.size();++i){const auto* entry=journal.at(i);expected[entry->address]=entry->value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_M6,test%2?0xffffff:0x3f);wr(Reg_R0,physical);wr(Reg_R1,0x75000);wr(Reg_R4,partY);wr(Reg_R5,0x71000);wr(Reg_R3,0x65432);wr(Reg_R6,0x76543);wr(Reg_N5,0x123);wr(Reg_Y1,unsigned(pitch));wr(Reg_Y0,unsigned(velocity));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x564cb);dsp.setPC(0x1ef0);unsigned instructions=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&instructions++<32768){dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"PC="<<std::hex<<unsigned(dsp.getPC().var)<<'\n';throw std::runtime_error("watchdog");}
  for(const auto& e:expected){const auto space=e.first>>24?a::Space::y:a::Space::x;const auto actual=get(space,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"test="<<test<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}}
  for(const auto& e:std::array<std::pair<EReg,unsigned>,9>{{{Reg_R0,physical},{Reg_R1,part},{Reg_R4,partY},{Reg_R5,a::bits(*invocation.context.r5)},{Reg_N5,a::bits(*invocation.context.n5)},{Reg_R3,a::bits(*invocation.context.r3)},{Reg_R6,a::bits(*invocation.context.r6)},{Reg_Y1,a::bits(invocation.pitch)},{Reg_Y0,a::bits(invocation.velocity)}}}){++checks;if(reg(e.first)!=e.second){std::cerr<<"reg="<<int(e.first)<<" test="<<test<<" native="<<std::hex<<e.second<<" original="<<reg(e.first)<<'\n';throw std::runtime_error("register mismatch");}}
  ++scenarios;
 }
 std::cout<<"PASS actual uncut564CB with enabled/null C79 destinations="<<(controllers?14:1)<<" custom_selector="<<(controllers?"0":"declared_pan_fixture")<<" physical/shared seven-wave source initialization scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

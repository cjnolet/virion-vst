#include "virion/ti2_canonical_voice_controls.hpp"
#include "virion/ti2_canonical_control_receivers.hpp"
#include <vector>
#include <string>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace a=virion::ti2::canonical_source_init;namespace vc=virion::ti2::canonical_voice_controls;
struct Context {std::optional<a::Word> m0,m1,m5,m6,r5,n5,r3,r6;};
struct Call {unsigned entry=0x564cb,physical=0,program=0; a::Word pitch=0,velocity=0;Context context;};
int main(int argc,char** argv){try{
 if(argc!=8)return 2;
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
 // Independent native bank starts from the genuine MMU fresh-allocation
 // zero image and the same ordered loader stores. It never borrows updated
 // reference words after a control visit. This is an explicit fixture image.
 std::map<unsigned,a::Word> nativeBank;
 nativeBank[0x1ffff]=0x111111;nativeBank[0x101ffff]=0x222222;
 nativeBank[0x20000]=0x444444;nativeBank[0x20001]=0x555555;nativeBank[0x20002]=0x666666;
 std::ifstream stream(argv[1]);unsigned area,at,value;while(stream>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);if(area||at>=0x20000)nativeBank[virion::ti2::wave_cache::key(area==2?a::Space::y:a::Space::x,at)]=a::wrap(value);}if(!stream.eof())return 2;
 const auto get=[&](a::Space space,unsigned address){return a::Word(dsp_lab::sign_extend(memory.get(space==a::Space::x?MemArea_X:MemArea_Y,address),24));};
 const auto put=[&](a::Space space,unsigned address,a::Word word){memory.set(space==a::Space::x?MemArea_X:MemArea_Y,address,unsigned(word)&0xffffffu);nativeBank[virion::ti2::wave_cache::key(space,address)]=word;};
 const auto read=[&](a::Space space,unsigned address)->std::optional<a::Word>{if(address>0xbffff)return {};const auto p=nativeBank.find(virion::ti2::wave_cache::key(space,address));return p==nativeBank.end()?0:p->second;};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 vc::Owner owner;if(!owner.initialize(receiver,*matrix))return 2;
 std::mt19937 random(100011);const auto word=[&](){return a::wrap(random()&0xffffffu);};std::uint64_t checks=0,scenarios=0;
 for(unsigned test=0;test<1024;++test){
  const unsigned frameCount=4u<<(test%8);
  const unsigned physical=0x50+(test%55)*0x32,expanded=0x45c80+(test%55)*59,part=test%2?0x72040:0x2000,partY=a::bits(virion::ti2::program_context::partY(part));
  for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i){put(a::Space::x,0x50+row*50+i,0);put(a::Space::y,0x50+row*50+i,0);}
  for(a::Space space:{a::Space::x,a::Space::y}){
   for(unsigned i=0;i<0x100;++i)put(space,i,word());
   for(unsigned i=part-0x40;i<part+0x130;++i)put(space,i,0);
   for(unsigned i=partY-0x40;i<partY+0x130;++i)put(space,i,0);
   for(unsigned i=physical;i<physical+0x32;++i)put(space,i,word());
  }
  for(unsigned i=0;i<59;++i)put(a::Space::x,expanded+i,word());
  for(unsigned lane=0;lane<4;++lane){const unsigned cell=physical+3*lane,stage=part-0x40+2*lane;
   put(a::Space::x,cell,int(random()&0x3fffff));put(a::Space::y,cell,word());put(a::Space::x,cell+1,stage);put(a::Space::y,cell+1,0);
   put(a::Space::x,stage,test%2?0x1000:-0x1000);put(a::Space::y,virion::ti2::program_context::partY(stage),test%2?0x7fffff:0);
  }
  put(a::Space::x,0,part);put(a::Space::y,0,partY);put(a::Space::x,2,physical);put(a::Space::y,2,expanded);
  put(a::Space::y,0x4856b,test%8);put(a::Space::y,0x48571,0);
  put(a::Space::y,0x55fd9,512);put(a::Space::y,0x55fda,int(test%8+2));put(a::Space::y,0x56267,9);
  put(a::Space::y,0x4856c,frameCount);put(a::Space::y,0x4856d,frameCount-1);put(a::Space::y,0x4856e,frameCount/2);put(a::Space::y,0x4856f,int(test%8+2));put(a::Space::y,0x48570,512/frameCount-1);put(a::Space::x,0x1f74,0x10000);
  put(a::Space::x,physical+0x2e,(24+test%73)*65536);put(a::Space::x,physical+0x2f,word());put(a::Space::y,physical+0x2f,word());
  put(a::Space::y,partY+0x32,0);put(a::Space::x,part-0x28,0x1000);put(a::Space::y,physical+0x12,0x400000);
  for(unsigned lane=0;lane<3;++lane){const unsigned base=part-0x27+8*lane,baseY=virion::ti2::program_context::partY(base),state=physical+12+3*lane;
   put(a::Space::x,state,word());put(a::Space::y,state,word());put(a::Space::x,state+1,word());put(a::Space::y,state+1,word());put(a::Space::x,state+2,word());put(a::Space::y,state+2,word());
   put(a::Space::x,base,int(random()&0x7fffff));put(a::Space::x,base+1,std::array<unsigned,7>{{0x4f51a,0x4f525,0x334,0x4f4eb,0x4f549,0x4f55c,0x4f579}}[(test/3+lane)%7]);
   put(a::Space::x,base+3,test%3?2:0);put(a::Space::x,base+4,0x100000);
   put(a::Space::y,baseY,int(random()&0x7fffff));put(a::Space::y,baseY+1,int(((test/21+lane)%4)*0x10000+test%64));put(a::Space::y,baseY+2,word());put(a::Space::y,baseY+3,test%4?0:3);
  }
  for(unsigned i=0;i<130;++i)put(a::Space::x,0x4c000+i,word());put(a::Space::x,0x484b7,0);put(a::Space::x,0x4923a,0x20000);
  put(a::Space::x,part+0xb2,test%3?1:0);put(a::Space::y,partY+0xb2,test%5?1:0);put(a::Space::x,part+0xca,test%2);put(a::Space::x,part+0xcb,(test/2)%2);
  put(a::Space::x,0x49236,55);put(a::Space::x,0x49238,0);put(a::Space::x,0x49239,0);put(a::Space::x,0x484b5,0x3e8000);
  put(a::Space::x,physical+0x2c,part);put(a::Space::x,physical+0x2b,expanded);put(a::Space::x,physical+0x30,0x50+((test%55+1)%55)*0x32);put(a::Space::y,physical+0x30,test%2?0x400000:-0x400000);put(a::Space::x,part+0x118,0x10000);
  put(a::Space::y,partY+0x32,test%11?0:int(0x4c000|((test%8)<<20)));
  const unsigned destination=std::array<unsigned,14>{{1,10,68,80,136,67,79,135,71,83,69,81,72,84}}[(test/7)%14];
  for(unsigned i=0;i<20;++i){put(a::Space::x,0x481ab+i,0);put(a::Space::y,partY+0xc1+i,int(3*i));put(a::Space::x,part+0xc1+i,i%2?0x10000:-0x10000);
   put(a::Space::x,part+0xd5+3*i,int(metadata->binding(destination)->descriptor));virion::ti2::MatrixTarget target(0x400000);put(a::Space::x,part+0xd6+3*i,target.high());put(a::Space::x,part+0xd7+3*i,a::wrap(target.low()));
  }
  for(unsigned i=0;i<6;++i)put(a::Space::x,part+std::array<unsigned,6>{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}}[i],int(matrix->sources[19+(test+i)%21].callback));
  for(unsigned at:{0x481a9u,0xb4fu,0xb50u,0x55fe4u})put(a::Space::x,at,0);
  std::map<unsigned,a::Word> expected;const auto remember=[&](a::Space space,unsigned at){expected[virion::ti2::wave_cache::key(space,at)]=*read(space,at);};
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x100;++i)remember(space,i);for(unsigned i=physical;i<physical+0x32;++i)remember(space,i);for(unsigned i=part-0x40;i<part+0x130;++i)remember(space,i);for(unsigned i=partY-0x40;i<partY+0x130;++i)remember(space,i);}
  for(a::Space area:{a::Space::x,a::Space::y})for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i)remember(area,0x50+50*row+i);
  for(unsigned i=0;i<59;++i)remember(a::Space::x,expanded+i);for(unsigned i=0;i<20;++i)remember(a::Space::x,0x481ab+i);remember(a::Space::y,0x4847a);
  vc::Registers input;input.m.fill(0xffffff);input.r[6]=test%8?0xc00:0xc40;input.m[6]=frameCount-1;input.n[6]=2;
  const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
  for(unsigned visit=0;visit<std::min(4u,512/frameCount);++visit){
  input.r[6]=0xc00+frameCount*visit;put(a::Space::y,0x48571,frameCount*visit);remember(a::Space::y,0x48571);
  vc::Journal journal;vc::Result output;const auto applied=owner.process(input,read,journal,output,advance);if(applied!=vc::Status::applied){std::cerr<<"native reject test="<<test<<" status="<<int(applied)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_M0+i),input.m[i]);wr(EReg(Reg_N0+i),input.n[i]);}
  wr(Reg_X0,0);wr(Reg_X1,0);wr(Reg_Y0,0);wr(Reg_Y1,0);dsp.writeReg(Reg_A,TReg56(0));dsp.writeReg(Reg_B,TReg56(0));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x5648d);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<200000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"watchdog test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?a::Space::y:a::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word test="<<test<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<7;++i){++checks;if(output.sources[i]!=get(a::Space::y,7+i)){std::cerr<<"source test="<<test<<" index="<<i<<'\n';return 1;}}
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);nativeBank[e.address]=e.value;}
  ++scenarios;
  }
 }
 std::cout<<"PASS actual uncut5648D complete envelope/LFO/matrix source-word producer with independent retained native memory scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0; volatile registers not outputs\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

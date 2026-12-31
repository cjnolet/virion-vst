#include "virion/ti2_canonical_voice_controls.hpp"
#include "virion/ti2_canonical_source_cache.hpp"
#include "virion/engine.hpp"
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
 if(argc!=9)return 2;constexpr bool primary=true;const unsigned options=unsigned(std::stoul(argv[8]));
 const auto bytes=[](const char* p){std::ifstream f(p,std::ios::binary);return std::vector<std::uint8_t>{std::istreambuf_iterator<char>(f),{}};};
 auto b=bytes(argv[2]);auto primaryResource=virion::ti2::primary_receivers::Resources::parse(b.data(),b.size());
 b=bytes(argv[3]);auto metadata=virion::ti2_control_receivers::Metadata::parse(b.data(),b.size());
 b=bytes(argv[4]);auto lfo=virion::ti2::lfo_control::Resources::parse(b.data(),b.size());
 b=bytes(argv[5]);auto envelope=virion::ti2::part_control::Resources::parse(b.data(),b.size());
 b=bytes(argv[6]);auto noise=virion::ti2::noise_color::Resources::parse(b.data(),b.size());
 b=bytes(argv[7]);auto matrix=virion::ti2::matrix_words::Resources::parse(b.data(),b.size());
 if(!primaryResource||!metadata||!lfo||!envelope||!noise||!matrix)return 2;
 virion::ti2::canonical_control::Receiver receiver;if(!receiver.initialize({{*primaryResource,*lfo,*envelope},*noise},*metadata))return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 // Independent native bank starts from the genuine MMU fresh-allocation
 // zero image and the same ordered loader stores. It never borrows updated
 // reference words after a control visit. This is an explicit fixture image.
 virion::ti2::canonical_memory::Owner nativeBank;std::map<unsigned,a::Word> nativeCode;
 namespace cm=virion::ti2::canonical_memory;
 if(nativeBank.prepare(nullptr,0)!=cm::Status::applied)return 2;
 // Identical explicit fresh-MMU fixture image, held in the production
 // canonical RAM owner instead of implicit zeros in a sparse std::map.
 for(auto space:{cm::Area::x,cm::Area::y})for(unsigned i=0;i<cm::Owner::externalBegin;++i)nativeBank.write(space,i,0);
 for(unsigned i=cm::Owner::externalBegin;i<cm::Owner::end;++i)nativeBank.write(cm::Area::x,i,0);
 const auto nativeStore=[&](unsigned key,a::Word value){if(nativeBank.write(cm::Area(key>>24),key&0xffffffu,value)!=cm::Status::applied)throw std::runtime_error("native store");};
 nativeStore(0x1ffff,0x111111);nativeStore(0x101ffff,0x222222);
 nativeStore(0x20000,0x444444);nativeStore(0x20001,0x555555);nativeStore(0x20002,0x666666);
 std::ifstream stream(argv[1]);unsigned area,at,value;while(stream>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);if(!area&&at<0x20000)nativeCode[at]=a::wrap(value);if(area||at>=0x20000)nativeStore(virion::ti2::wave_cache::key(area==2?a::Space::y:a::Space::x,at),a::wrap(value));}if(!stream.eof())return 2;
 const auto get=[&](a::Space space,unsigned address){return a::Word(dsp_lab::sign_extend(memory.get(space==a::Space::x?MemArea_X:MemArea_Y,address),24));};
 const auto put=[&](a::Space space,unsigned address,a::Word word){memory.set(space==a::Space::x?MemArea_X:MemArea_Y,address,unsigned(word)&0xffffffu);nativeStore(virion::ti2::wave_cache::key(space,address),word);};
 const auto read=[&](a::Space space,unsigned address)->std::optional<a::Word>{return nativeBank.read(space,address);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 vc::Owner owner;if(!owner.initialize(receiver,*matrix))return 2;
 auto engine=std::make_unique<virion::Engine>();virion::VirusSingle carrier;carrier.parameters[0]=12;
 std::mt19937 random(100022);const auto word=[&](){return a::wrap(random()&0xffffffu);};std::uint64_t checks=0,scenarios=0,nonzeroSamples=0,replayCallbacks=0,packedVisits=0;
 for(unsigned test=0;test<1024;++test){
  const unsigned frameCount=4u<<(test%8);
  const unsigned physical=0x50+(test%55)*0x32,expanded=0x45c80+(test%55)*59,part=primary?(test%2?0x72040:0x74040):(test%2?0x72040:0x2000),partY=a::bits(virion::ti2::program_context::partY(part));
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
  if(primary){
   if(!engine->configureFreshTI2CanonicalControls({{*primaryResource,*lfo,*envelope},*noise},*metadata,part,expanded,carrier,&*matrix))throw std::runtime_error("Engine setup");
   put(a::Space::y,0x55fda,9);put(a::Space::y,0x56267,int(test%8+2));put(a::Space::y,0x16,1);put(a::Space::x,0x4816d,0);put(a::Space::x,0x485a3,0);
   put(a::Space::y,0x46a5c,64);put(a::Space::y,0x46a5d,1);put(a::Space::y,0x46a5e,0);
   put(a::Space::x,part,0x200000);put(a::Space::y,partY,0x200000);put(a::Space::y,partY-1,-0x800000);
   put(a::Space::x,part+9,std::array<int,4>{{0x685,0x6a0,0x6aa,0x6bc}}[test%4]);put(a::Space::x,part+0xd,test&4?0x100000:0);
   put(a::Space::x,part+1,int(test%128)*65536);put(a::Space::y,partY+1,int((test*7)%128)*65536);
   const unsigned firstWave=test%64,secondWave=(test*17)%64;
   put(a::Space::x,part+4,get(a::Space::y,0x40002+2*firstWave)+0x400000);put(a::Space::x,part+5,get(a::Space::y,0x40003+2*firstWave));
   put(a::Space::y,partY+4,get(a::Space::y,0x40002+2*secondWave)+0x400000);put(a::Space::y,partY+5,get(a::Space::y,0x40003+2*secondWave));
   put(a::Space::y,partY+0x13,int((test/4)%4)*0x200000);put(a::Space::y,partY+0xd,test%3?int(test%3==1?-1:1):0);
   put(a::Space::x,physical+0x26,0x430000);put(a::Space::x,physical+0x27,0x36000);put(a::Space::y,physical+0x27,0x600);
   put(a::Space::x,physical+0x28,0xf0000);put(a::Space::y,physical+0x28,0x100000);put(a::Space::y,physical+0x29,0x100000);
  }
  put(a::Space::x,0x1f8b,int(physical));put(a::Space::x,0x1f84,test%2);put(a::Space::y,0x545fd,0);
  put(a::Space::y,0x22,512);put(a::Space::y,0x20,9);put(a::Space::x,0x76000,0x56421);put(a::Space::x,0x76001,0xf60);put(a::Space::x,0x75fff,0x563dd);put(a::Space::x,0x1f8a,0x73500);put(a::Space::x,0x1f02,0x74500);
  put(a::Space::x,0x1f86,0x7fffff);put(a::Space::x,0x1f50,0x80000);put(a::Space::x,0x1f51,0x82000);
  put(a::Space::x,0x46d02,0xbe8);put(a::Space::x,0x46d04,0xbf7);put(a::Space::x,0x54139,int(std::array<unsigned,4>{{0,0x5ff,0x540,0x300}}[test%4]));
  put(a::Space::y,0x55247,0x4a000);put(a::Space::x,0x5524a,0);put(a::Space::x,0x55249,0);put(a::Space::y,0x48295,test%5?0:127);put(a::Space::y,0x481a4,0);
  put(a::Space::x,part+0x93,test%17?0:1);put(a::Space::x,part+0x23,test%3?0x200000:-0x200000);
  put(a::Space::x,part+0x1f,std::array<int,4>{{0xa58,0xa6b,0xa7f,0x50238}}[test%4]);
  put(a::Space::x,part+0x20,std::array<int,3>{{0xa92,0xac5,0x50201}}[(test/4)%3]);
  put(a::Space::x,part+0x21,std::array<int,4>{{0xa58,0xa6b,0xa7f,0x50238}}[(test/12)%4]);
  put(a::Space::x,part+0x22,std::array<int,3>{{0xaf1,0xb2b,0x5021d}}[(test/4)%3]);
  put(a::Space::y,partY+0x1f,std::array<int,4>{{0x46af4,0x46afd,0x46b06,0x46b0f}}[(test/12)%4]);
  put(a::Space::y,partY+0x21,std::array<int,4>{{0x46af4,0x46afd,0x46b06,0x46b0f}}[(test/36)%4]);
  put(a::Space::y,partY+0x20,std::array<int,3>{{0xb3a,0xb3d,0xb40}}[(test/4)%3]);
  const unsigned saturation=std::array<unsigned,12>{{0x101,0xb62,0x50297,0x502cd,0x50305,0x50328,0x50339,0x5036d,0x50376,0x5037f,0x50388,0x502e6}}[(test/3)%12];
  put(a::Space::x,part+0x24,int(saturation));put(a::Space::x,part+0x25,saturation==0x50297?64:256);put(a::Space::y,partY+0x25,saturation==0x50297?0x400c2:0x45b61);
  put(a::Space::x,part+0x26,0x40000);put(a::Space::x,part+0x27,0x200000);put(a::Space::y,partY+0x26,int(test%128)*65536);
  put(a::Space::y,partY+0x111,0x10000);put(a::Space::x,0x48163,1);
  for(unsigned i=0;i<3;++i){put(a::Space::x,0xb43+i,i?i==1?0x400000:-0x400000:0x400000);put(a::Space::y,0xb43+i,i?i==1?-0x400000:0x400000:0x400000);}
  for(unsigned i=0;i<0x600;++i){put(a::Space::y,0x80000+i,0);put(a::Space::y,0x82000+i,0);}
  const unsigned thirdMode=(test/7)%68;put(a::Space::x,part-0xf,int(thirdMode)*65536);put(a::Space::y,partY-0xf,0x200000);put(a::Space::x,part-1,0x200000);
  put(a::Space::x,part-0xd,get(a::Space::y,0x40002+2*(test%64))+0x400000);put(a::Space::y,partY-0xd,get(a::Space::y,0x40003+2*(test%64)));
  const bool activeReplay=(options&1u)!=0,packed=(options&2u)&&test%3==0;
  if(activeReplay){
   for(unsigned i=0;i<112;++i)put(a::Space::x,0x49951+i,0);
   put(a::Space::y,0x481a4,1);put(a::Space::x,part+0xb1,int((test/8)%6)*65536);
   for(unsigned i=0;i<16;++i){const unsigned row=0x49951+7*i;
    put(a::Space::x,row,i%3?0x10000:0);put(a::Space::x,row+1,0x23456+int(i));
    put(a::Space::x,row+2,int(i%4?part:part==0x72040?0x74040:0x72040));
    put(a::Space::x,row+3,int(metadata->binding(i%2?10:39)->descriptor));
    put(a::Space::x,row+4,i%2?0x3f0000:0x410000);put(a::Space::x,row+5,0x400000);
    put(a::Space::x,row+6,i%2?0x1000:-0x1000);
   }
  }
  if(packed){
   for(unsigned i=0;i<50;++i){const auto x=*read(a::Space::x,physical+i),y=*read(a::Space::y,physical+i);put(a::Space::x,0x78000+2*i,x);put(a::Space::x,0x78000+2*i+1,y);}
   put(a::Space::x,0x1f8b,0x78000);put(a::Space::y,0x545fd,1);
  }
  std::map<unsigned,a::Word> expected;const auto remember=[&](a::Space space,unsigned at){expected[virion::ti2::wave_cache::key(space,at)]=*read(space,at);};
  for(a::Space space:{a::Space::x,a::Space::y}){for(unsigned i=0;i<0x100;++i)remember(space,i);for(unsigned i=physical;i<physical+0x32;++i)remember(space,i);for(unsigned i=part-0x40;i<part+0x130;++i)remember(space,i);for(unsigned i=partY-0x40;i<partY+0x130;++i)remember(space,i);}
  for(a::Space area:{a::Space::x,a::Space::y})for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i)remember(area,0x50+50*row+i);
  for(unsigned i=0;i<59;++i)remember(a::Space::x,expanded+i);for(unsigned i=0;i<20;++i)remember(a::Space::x,0x481ab+i);remember(a::Space::y,0x4847a);
  for(auto area:{a::Space::x,a::Space::y})for(unsigned i=0xb1c;i<0xb90;++i)remember(area,i);
  for(unsigned i=0;i<516;++i){remember(a::Space::x,0xc00+i);remember(a::Space::y,0xc00+i);remember(a::Space::x,0x4c000+i);}
  for(unsigned i=0;i<0x600;++i){remember(a::Space::y,0x80000+i);remember(a::Space::y,0x82000+i);}
  for(unsigned i=0;i<224;++i)remember(a::Space::x,0x49951+i);
  if(packed)for(unsigned i=0;i<100;++i)remember(a::Space::x,0x78000+i);
  for(auto area:{a::Space::x,a::Space::y}){for(unsigned i=0x48560;i<0x48573;++i)remember(area,i);for(unsigned i=0x55fd9;i<0x55fe0;++i)remember(area,i);}
  vc::Registers input;input.r[1]=part;input.r[4]=partY;input.m.fill(0xffffff);input.r[6]=test%8?0xc00:0xc40;input.m[6]=frameCount-1;input.n[6]=2;
  const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
  for(unsigned address:{0x1f02u,0x1f8au,0x55249u,0x75fffu,0x76000u,0x76001u})remember(a::Space::x,address);
  for(unsigned visit=0;visit<(primary?4u:std::min(4u,512/frameCount));++visit){
  input.r[3]=0x75fff;input.r[7]=0x4a800+(test%256)*8;input.r[6]=0xc00+(primary?0:frameCount*visit);if(primary)input.m[6]=511;put(a::Space::y,0x48571,primary?0:frameCount*visit);remember(a::Space::y,0x48571);
  vc::Journal journal;vc::Result output;virion::ti2::canonical_source_cache::Result restored;
  const bool joined=primary||(test&1);
  if(primary){
   const auto readCode=[&](unsigned at)->std::optional<int>{if(at>=0x20000)return read(a::Space::x,at);const auto p=nativeCode.find(at);return p==nativeCode.end()?std::nullopt:std::optional<int>{p->second};};
   namespace graph=virion::ti2::canonical_work_voice_graph;auto running=input;graph::Cursor cursor;graph::Result next;unsigned steps=0;
   while(!next.complete&&steps++<512){
    journal.clear();const auto applied=engine->stepTI2CanonicalWorkVoiceGraph(cursor,virion::ti2::quality_owner::OscillatorCode::ordinary,running,read,readCode,journal,next,advance);
    if(applied!=graph::Status::applied){std::cerr<<"graph reject test="<<test<<" turn="<<visit<<" phase="<<std::hex<<cursor.nextEntry<<" status="<<int(applied)<<'\n';return 1;}
    replayCallbacks+=next.callbacks;
    for(unsigned i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;nativeStore(e.address,e.value);if(e.address>>24==2)nativeCode[e.address&0xffffffu]=e.value;}
   }
   if(!next.complete||cursor.stage!=graph::Stage::complete)throw std::runtime_error("native graph watchdog");
   journal.clear();for(unsigned i=0;i<7;++i)output.sources[i]=*read(a::Space::y,7+i);
  }else{
   const auto cached=virion::ti2::canonical_source_cache::process(receiver,*matrix,read,journal,restored);
   if(cached!=virion::ti2::canonical_source_cache::Status::applied){std::cerr<<"cache reject test="<<test<<" status="<<int(cached)<<'\n';return 1;}
   const auto applied=joined?owner.process(input,read,journal,output,advance):vc::Status::applied;
   if(applied!=vc::Status::applied){std::cerr<<"native reject test="<<test<<" status="<<int(applied)<<'\n';return 1;}
  }
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("SC5 initialization");for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),input.r[i]);wr(EReg(Reg_M0+i),input.m[i]);wr(EReg(Reg_N0+i),input.n[i]);}
  wr(Reg_X0,0);wr(Reg_X1,0);wr(Reg_Y0,0);wr(Reg_Y1,0);dsp.writeReg(Reg_A,TReg56(0));dsp.writeReg(Reg_B,TReg56(0));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0xf59);dsp.setPC(0x1ef0);dsp.execInterpreter();{TReg5 sc;TReg24 sp;if(!dsp.readReg(Reg_SC,sc)||!dsp.readReg(Reg_SP,sp)||sc.var!=1||sp.var!=1)throw std::runtime_error("work JSR SC5/SP mismatch");}unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();
  if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"watchdog test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 1;}
  {TReg5 sc;TReg24 sp;if(!dsp.readReg(Reg_SC,sc)||!dsp.readReg(Reg_SP,sp)||sc.var!=0||sp.var!=0)throw std::runtime_error("work RTS SC5/SP mismatch");}
  for(const auto&e:expected){const auto actual=e.first>>24==2?a::wrap(memory.get(MemArea_P,e.first&0xffffffu)):get(e.first>>24?a::Space::y:a::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word test="<<test<<" turn="<<visit<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  if(joined)for(unsigned i=0;i<7;++i){++checks;if(output.sources[i]!=get(a::Space::y,7+i)){std::cerr<<"source test="<<test<<" index="<<i<<'\n';return 1;}}
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);nativeStore(e.address,e.value);if(e.address>>24==2)nativeCode[e.address&0xffffffu]=e.value;}
  if(primary)for(unsigned i=0;i<512;++i)if(*read(a::Space::y,0xc00+i))++nonzeroSamples;
  ++scenarios;if(packed)++packedVisits;
  if(scenarios%256==0)std::cout<<"progress visits="<<scenarios<<" exact_checks="<<checks<<std::endl;
  }
 }
 if((options&1u)&&!replayCallbacks)throw std::runtime_error("missing active secondary replay");
 if((options&2u)&&!packedVisits)throw std::runtime_error("missing packed state");
 if(primary&&!nonzeroSamples)throw std::runtime_error("missing nonzero source output");
 std::cout<<"replay_callbacks="<<replayCallbacks<<" packed_visits="<<packedVisits<<" nonzero_source_words="<<nonzeroSamples<<" voice_graph="<<primary<<" PASS native supervisor-work/voice-graph join uncut 563DD primary/OSC3/control/filter/output graph and actual return, independent retained native memory scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0; volatile registers not outputs\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

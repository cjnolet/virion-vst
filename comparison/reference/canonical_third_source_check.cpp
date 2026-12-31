#include "virion/ti2_canonical_third_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace t=virion::ti2::canonical_third;namespace pc=virion::ti2::program_context;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream seed(argv[1]);unsigned bank,at,value;while(seed>>std::hex>>bank>>at>>value)memory.set(EMemArea(bank),at,value);if(!seed.eof())return 2;}
 const auto get=[&](t::Area area,unsigned at){return t::Word(dsp_lab::sign_extend(memory.get(area==t::Area::x?MemArea_X:area==t::Area::y?MemArea_Y:MemArea_P,at),24));};
 const auto put=[&](t::Area area,unsigned at,t::Word value){if(area==t::Area::p)dsp.memWriteP(at,unsigned(value)&0xffffffu);else memory.set(area==t::Area::x?MemArea_X:MemArea_Y,at,unsigned(value)&0xffffffu);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 const auto key=[](t::Area area,unsigned at){return *virion::ti2::canonical_memory::Owner::key(area,at);};
 std::mt19937 rng(100021);const auto word=[&](){return t::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0,visits=0,active=0,crossings=0,refreshes=0,changed=0;
 for(unsigned test=0;test<2048;++test){
  const unsigned physical=0x50+(test%55)*0x32,expanded=0x45c80+(test%55)*59,part=test%2?0x72040:0x2000,partY=pc::partY(part),exponent=6+test%4,frames=1u<<exponent;
  for(auto area:{t::Area::x,t::Area::y}){
   for(unsigned i=0;i<0x40;++i)put(area,i,word());
   for(unsigned i=0;i<0x170;++i)put(area,part-0x40+i,0);
   for(unsigned i=0;i<0x170;++i)put(area,partY-0x40+i,0);
   for(unsigned i=0;i<50;++i)put(area,physical+i,word());
   for(unsigned i=0;i<14;++i)put(area,0xb1c+i,word());
  }
  for(unsigned i=0;i<59;++i)put(t::Area::x,expanded+i,word());
  const auto x=[&](int offset,t::Word v){put(t::Area::x,unsigned(int(part)+offset),v);};const auto y=[&](int offset,t::Word v){put(t::Area::y,unsigned(int(partY)+offset),v);};
  x(0x111,test%17?0:0x10000);const unsigned mode=test%71;x(-0xf,int(mode*65536));
  y(0,0x200000);y(1,int((test*7)%128)*65536);y(-0xf,0x180000);x(-1,0x200000);
  for(int offset:{-3,-0xe,2,7})x(offset,word()/128);for(int offset:{-0xa,-0xe,-6,-5,2,-3,6,8})y(offset,word()/128);
  const unsigned wave=test%64,second=(test*17)%64;
  x(-0xd,get(t::Area::y,0x40002+2*wave)+0x400000);y(-0xd,get(t::Area::y,0x40003+2*wave));
  y(4,get(t::Area::y,0x40002+2*second)+0x400000);y(5,get(t::Area::y,0x40003+2*second));
  put(t::Area::x,0,int(part));put(t::Area::y,0,int(partY));put(t::Area::x,2,int(physical));put(t::Area::y,2,int(expanded));
  put(t::Area::x,physical+0x28,0xf0000);put(t::Area::y,physical+0x28,0x100000);put(t::Area::y,physical+0x29,0x100000);
  put(t::Area::x,physical+0x2e,0x3c0000);put(t::Area::y,physical+0x2c,test%3?0:0x20000);
  put(t::Area::y,0x55fd9,int(frames));put(t::Area::y,0x55fda,int(exponent));put(t::Area::y,0x46a6e,0x30000+int(rng()%0x60000));
  put(t::Area::y,0x46a4e,word()/128);put(t::Area::y,0x46a5a,0);put(t::Area::y,0x46a5b,test%3?0x10000:0);put(t::Area::y,0x46a70,test%2?0:1);put(t::Area::x,0x4815f,word()/128);
  for(unsigned i=0;i<frames;++i)put(t::Area::y,0xc00+i,word()/16);
  t::Result result;virion::ti2::canonical_primary::WordContext context;context.modifiers.fill(0xffffff);context.modifiers[6]=frames-1;context.alternateN6=2;
  for(unsigned turn=0;turn<4;++turn){
   std::map<unsigned,t::Word> expected;
   const auto remember=[&](t::Area area,unsigned at){expected[key(area,at)]=get(area,at);};
   for(auto area:{t::Area::x,t::Area::y}){for(unsigned i=0;i<0x40;++i)remember(area,i);for(unsigned i=0;i<50;++i)remember(area,physical+i);for(unsigned i=0;i<14;++i)remember(area,0xb1c+i);}
   for(unsigned i=0;i<59;++i)remember(t::Area::x,expanded+i);for(unsigned i=0;i<0x32;++i)remember(t::Area::y,0x46a45+i);
   for(unsigned i=0;i<frames;++i)remember(t::Area::y,0xc00+i);remember(t::Area::p,0x4fa2b);remember(t::Area::p,0x4fa50);
   const auto read=[&](t::Space area,unsigned at)->std::optional<t::Word>{return at<=0xbffff?std::optional<t::Word>{get(area==t::Space::x?t::Area::x:t::Area::y,at)}:std::nullopt;};
   const auto code=[&](unsigned at)->std::optional<t::Word>{return at<=0xbffff?std::optional<t::Word>{get(t::Area::p,at)}:std::nullopt;};
   const bool cold=get(t::Area::y,0x46a70)!=0;auto prefixExpected=expected;
   t::Journal journal;const auto status=t::process(context,read,code,journal,result);
   if(status!=t::Status::applied){std::cerr<<"native reject test="<<test<<" turn="<<turn<<" mode="<<mode<<" status="<<int(status)<<'\n';return 1;}
   unsigned prefix=0;while(prefix<journal.size()&&journal.at(prefix)->address!=key(t::Area::p,0x4fa2b)&&journal.at(prefix)->address!=key(t::Area::p,0x4fa50))++prefix;
   if(result.executed&&cold){if(prefix<2)throw std::runtime_error("missing cold prefix");prefix-=2;}
   for(unsigned i=0;i<prefix;++i){const auto&e=*journal.at(i);prefixExpected[e.address]=e.value;}
   for(unsigned i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;}
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0);wr(EReg(Reg_M0+i),context.modifiers[i]);wr(EReg(Reg_N0+i),0);}
   wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,partY);wr(Reg_R6,0xc00);wr(Reg_N6,2);
   dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x4f946);dsp.setPC(0x1ef0);unsigned steps=0;
   if(result.executed){
    while(unsigned(dsp.getPC().var)!=0x4fa05&&steps++<200000)dsp.execInterpreter();
    if(unsigned(dsp.getPC().var)!=0x4fa05)throw std::runtime_error("frontend watchdog");
    for(auto e:prefixExpected){const auto area=e.first>>24==2?t::Area::p:e.first>>24==1?t::Area::y:t::Area::x;const auto actual=get(area,e.first&0xffffffu);++checks;
     if(actual!=e.second){std::cerr<<"frontend test="<<test<<" turn="<<turn<<" mode="<<mode<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
   }
   while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<200000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
   for(auto e:expected){const auto area=e.first>>24==2?t::Area::p:e.first>>24==1?t::Area::y:t::Area::x;const auto actual=get(area,e.first&0xffffffu);++checks;
    if(actual!=e.second){std::cerr<<"word test="<<test<<" turn="<<turn<<" mode="<<mode<<" address="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
   ++visits;active+=result.executed;crossings+=result.crossings;refreshes+=result.refreshes;for(unsigned i=0;i<frames;++i)if(journal.latest(key(t::Area::y,0xc00+i)))++changed;
  }
 }
 std::cout<<"PASS original4F946 third-source slave/saw/spectral source-add words visits="<<visits<<" active="<<active<<" checks="<<checks<<" crossings="<<crossings<<" refreshes="<<refreshes<<" stored_source_words="<<changed<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

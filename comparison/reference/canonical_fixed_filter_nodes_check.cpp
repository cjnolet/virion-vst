#include "virion/ti2_canonical_fixed_filter_nodes.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace f=virion::ti2::canonical_fixed_filter_nodes;namespace cm=virion::ti2::canonical_memory;namespace s=virion::ti2::canonical_startup;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);auto cpu=std::make_unique<DSP>(memory,&px,&py);auto& dsp=*cpu;
 s::Owner native;if(native.freshOsTirusAllocation()!=s::Status::applied)return 2;
 std::ifstream stream(argv[1]);unsigned area,at,value;std::vector<cm::Seed> seeds;
 while(stream>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});}if(!stream.eof()||native.load(seeds.data(),seeds.size())!=s::Status::applied)return 2;
 const auto put=[&](cm::Area bank,unsigned address,int v){memory.set(bank==cm::Area::x?MemArea_X:MemArea_Y,address,unsigned(v)&0xffffffu);dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> writes;if(!writes.stage(*cm::Owner::key(bank,address),v))throw std::runtime_error("fixture staging");if(native.publish(writes)!=s::Status::applied)throw std::runtime_error("fixture publication");};
 const auto read=[&](f::Space bank,unsigned address){return native.read(bank,address);};
 const auto wr=[&](EReg reg,unsigned v){if(!dsp.writeReg(reg,TReg24(v)))throw std::runtime_error("register write");};
 std::mt19937 random(0x59525971);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};std::uint64_t checks=0,visits=0;
 f::Journal writes;
 for(unsigned scene=0;scene<96;++scene)for(auto entry:{f::Entry::firstOrder,f::Entry::firstOrderAdd,f::Entry::biquad,f::Entry::scaledBiquad}){
  const unsigned histories=(entry==f::Entry::firstOrder||entry==f::Entry::firstOrderAdd)?2:entry==f::Entry::biquad?4:6;
  const unsigned record=0x75000,source=scene%2?0xc20:0x76020,destination=scene%4==0?0x77020:scene%4==1?source:scene%4==2?source+1:source-2;
  put(cm::Area::x,record,int(source));put(cm::Area::x,record+1,int(destination));
  for(unsigned i=0;i<histories;++i)put(cm::Area::x,record+2+i,word());put(cm::Area::x,record+2+histories,0x1ef2);
  for(unsigned visit=0;visit<8;++visit){
   const unsigned frames=2u<<((scene+visit)%9);const int offset=int((scene+visit)%31)-15;
   put(cm::Area::y,0x26,int(frames/2-1));put(cm::Area::y,0x27,offset);
   for(unsigned i=0;i<5;++i)put(cm::Area::y,0x38+i,scene%4?word():i?0:0x400000);
   for(unsigned i=0;i<frames+64;++i){put(cm::Area::x,source-16+i,word());if(destination!=source)put(cm::Area::x,destination-16+i,word());}
   f::Context context;context.r3=record;context.modifiers.fill(scene%2?0x80ffff:0xffffff);f::Result result;
   writes.clear();const auto status=f::process(entry,context,read,writes,result);
   if(status!=f::Status::applied){std::cerr<<"native scene="<<scene<<" entry="<<std::hex<<unsigned(entry)<<" status="<<unsigned(status)<<'\n';return 1;}
   if(native.publish(writes)!=s::Status::applied)throw std::runtime_error("native publication");
   wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("SC5 write");
   for(unsigned i=0;i<8;++i){wr(EReg(Reg_M0+i),i<4?context.modifiers[i]:0xffffff);wr(EReg(Reg_R0+i),0x70000);wr(EReg(Reg_N0+i),0);}
   wr(Reg_R3,record);dsp.setPC(unsigned(entry));unsigned instructions=0;
   while(unsigned(dsp.getPC().var)!=0x1ef2&&instructions++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
   TReg24 r3;dsp.readReg(Reg_R3,r3);++checks;if(unsigned(r3.var)!=result.r3||result.nextEntry!=0x1ef2)throw std::runtime_error("continuation mismatch");
   const auto compare=[&](cm::Area bank,unsigned address){const auto actual=s::rc::pointer(memory.get(bank==cm::Area::x?MemArea_X:bank==cm::Area::y?MemArea_Y:MemArea_P,address));const auto expected=native.read(bank,address);++checks;if(!expected||*expected!=actual){std::cerr<<"memory scene="<<scene<<" visit="<<visit<<" entry="<<std::hex<<unsigned(entry)<<" bank="<<unsigned(bank)<<" at="<<address<<" native="<<(expected?*expected:0)<<" original="<<actual<<'\n';throw std::runtime_error("RAM mismatch");}};
   for(unsigned address=0;address<cm::Owner::end;++address)compare(cm::Area::x,address);
   for(unsigned address=0;address<cm::Owner::externalBegin;++address){compare(cm::Area::y,address);compare(cm::Area::p,address);}++visits;
  }
 }
 std::cout<<"PASS canonical first/first-add/ordinary/scaled filter nodes independent retained RAM, coefficients/history edits, signed offsets, overlap/in-place/on-chip/external vectors2..512, continuation and whole physical P/X/Y visits="<<visits<<" exact_checks="<<checks<<" max_error=0; volatile registers/flags not outputs\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

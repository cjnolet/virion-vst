#include "virion/ti2_canonical_fixed_character.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "virion/ti2_program_code_relocation.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace g=virion::ti2::canonical_fixed_character;namespace c=g::compiler;namespace cm=virion::ti2::canonical_memory;namespace s=virion::ti2::canonical_startup;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);auto cpu=std::make_unique<DSP>(memory,&px,&py);auto& dsp=*cpu;
 s::Owner native;if(native.freshOsTirusAllocation()!=s::Status::applied)return 2;
 std::ifstream stream(argv[1]);unsigned area,at,value;std::vector<cm::Seed> seeds;
 while(stream>>std::hex>>area>>at>>value){memory.set(EMemArea(area),at,value);seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,s::rc::pointer(value)});}if(!stream.eof()||native.load(seeds.data(),seeds.size())!=s::Status::applied)return 2;
 const auto bank=[](cm::Area a){return a==cm::Area::x?MemArea_X:a==cm::Area::y?MemArea_Y:MemArea_P;};
 const auto put=[&](cm::Area a,unsigned address,int v){memory.set(bank(a),address,unsigned(v)&0xffffffu);dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> j;if(!j.stage(*cm::Owner::key(a,address),v)||native.publish(j)!=s::Status::applied)throw std::runtime_error("fixture publication");};
 const auto x=[&](unsigned address,unsigned v){put(cm::Area::x,address,s::rc::pointer(v));};const auto y=[&](unsigned address,int v){put(cm::Area::y,address,v);};
 const auto read=[&](g::Space space,unsigned address){return native.read(space,address);};
 const auto readX=[&](unsigned address){return native.read(g::Space::x,address);};const auto writable=[](unsigned address){return address<cm::Owner::end;};
 const auto wr=[&](EReg reg,unsigned v){if(!dsp.writeReg(reg,TReg24(v)))throw std::runtime_error("register write");};
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("SC5 write");for(unsigned i=0;i<8;++i){wr(EReg(Reg_M0+i),0xffffff);wr(EReg(Reg_R0+i),0x70000);wr(EReg(Reg_N0+i),0);}};
 const auto run=[&](unsigned entry,unsigned stop){dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("original watchdog");};
 put(cm::Area::p,0x1ef0,0xbf080);
 const auto call=[&](unsigned entry,unsigned r3,unsigned r4){reset();wr(Reg_R3,r3);wr(Reg_R4,r4);put(cm::Area::p,0x1ef1,int(entry));run(0x1ef0,0x1ef2);};
 constexpr std::array<unsigned,8> descriptors{{0x5aaa7,0x595b7,0x594a2,0x5971f,0x5969b,0x5951f,0x5af59,c::terminator}};
 std::array<unsigned,8> originalEntries{};for(unsigned i=0;i<descriptors.size();++i)originalEntries[i]=memory.get(MemArea_X,descriptors[i]);
 std::mt19937 random(0x5de27597);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};std::uint64_t checks=0,visits=0,constructions=0;g::Journal writes;
 const auto compare=[&](unsigned wrapper,unsigned scene,unsigned visit){
  const auto check=[&](cm::Area a,unsigned address){const auto original=s::rc::pointer(memory.get(bank(a),address));const auto actual=native.read(a,address);++checks;if(!actual||*actual!=original){std::cerr<<"RAM wrapper="<<std::hex<<wrapper<<" scene="<<scene<<" visit="<<visit<<" bank="<<unsigned(a)<<" at="<<address<<" native="<<(actual?*actual:0)<<" original="<<original<<'\n';throw std::runtime_error("RAM mismatch");}};
  for(unsigned address=0;address<cm::Owner::end;++address)check(cm::Area::x,address);for(unsigned address=0;address<cm::Owner::externalBegin;++address){check(cm::Area::y,address);check(cm::Area::p,address);}
 };
 c::Addressing addressing;addressing.actual=true;addressing.m.fill(0xffffff);g::Context context;context.modifiers.fill(0xffffff);
 for(auto wrapper:{0x5de27u,0x5ddfbu,0x5de59u,0x5dea3u,0x5dee7u})for(unsigned scene=0;scene<18;++scene){
  const unsigned shift=1+scene%9,frames=1u<<shift;
  for(unsigned address=0x70000;address<0x7b000;++address)x(address,unsigned(word()));
  for(unsigned i=0;i<descriptors.size();++i)x(descriptors[i],originalEntries[i]);
  x(0x57d05,0x77900);x(0x57d06,0x77902);x(0x77900,scene%2?0x7b000:0x2000);x(0x77901,0x4000);x(0x53b06,0x20000);
  for(auto pair:std::array<std::array<unsigned,2>,16>{{{{0x1f8c,0x72000}},{{0x1f8d,0x72000}},{{0x1f8e,0x72800}},{{0x1f97,0x73000}},{{0x1f98,0x73000}},{{0x1f99,0x73800}},{{0x1f9a,0x78000}},{{0x1f9b,0}},{{0x1f9c,0}},{{0x54d04,0x74000}},{{0x54d05,0x74000}},{{0x54d06,0x74800}},{{0x54d07,0x7a000}},{{0x54d08,0}},{{0x57da3,0x75000}},{{0x71000,0x400000|wrapper}}}})x(pair[0],pair[1]);
  x(0x71001,0x76020);x(0x71002,scene%2?0x76020:0x76420);x(0x71003,0xa80711);x(0x71004,0xa80712);x(0x71005,c::terminator);
  y(0x16,1);y(0x2c,int(shift));y(0x20,int(shift));y(0x24,int(frames-1));y(0x26,int(frames/2-1));y(0x27,0);y(0x43,scene%3==0?0:scene%3==1?-12345:34567);
  c::Journal compiled;c::b::Registers registers{0,0,0x70000,0x71000};c::Emission emission;c::b::Resources resources;
  namespace pc=virion::ti2::program_code;pc::Programs programs;pc::Registers loader;
  const auto relocation=[&](unsigned descriptor,const auto& input,const auto& target,auto& ordered)noexcept{
   const auto status=pc::relocate(descriptor,input,target,writable,{0x20000,true},ordered,programs,loader);
   return status==pc::Status::applied?c::Status::applied:status==pc::Status::capacity?c::Status::capacity:status==pc::Status::invalidInput?c::Status::invalidInput:c::Status::missingMemory;
  };
  if(c::emit(resources,readX,writable,compiled,registers,relocation,addressing,&emission)!=c::Status::applied||native.publish(compiled)!=s::Status::applied)throw std::runtime_error("native construction");
  g::Journal programWrites;for(unsigned i=0;i<programs.writes.size();++i){const auto& w=*programs.writes.at(i);if(!programWrites.stage(*cm::Owner::key(cm::Area::p,w.address),w.value))throw std::runtime_error("program journal");}if(native.publish(programWrites)!=s::Status::applied)throw std::runtime_error("native program publication");
  call(0x54c07,0x70000,0x71000);compare(wrapper,scene,99);
  compiled.clear();c::Registers r{0x70000,0};if(c::census(readX,writable,compiled,r,1,addressing)!=c::Status::applied||native.publish(compiled)!=s::Status::applied)throw std::runtime_error("native census");call(0x54c2a,0,0x70000);compare(wrapper,scene,100);
  compiled.clear();r={0x70000,0};if(c::physical(readX,writable,compiled,r,1,int(shift),addressing)!=c::Status::applied||native.publish(compiled)!=s::Status::applied)throw std::runtime_error("native physical allocation");call(0x54c72,0,0x70000);compare(wrapper,scene,101);++constructions;
  for(unsigned visit=0;visit<8;++visit){
   y(0x27,int(visit*2));
   for(unsigned i=0;i<frames+32;++i){x(0x76020+i,unsigned(word()));x(0x76420+i,unsigned(word()));}
   writes.clear();g::Result output;const auto status=g::process(emission,0,context,read,writes,output);
   if(status!=g::Status::applied){std::cerr<<"native wrapper="<<std::hex<<wrapper<<" scene="<<scene<<" visit="<<visit<<" status="<<unsigned(status)<<'\n';return 1;}
   if(native.publish(writes)!=s::Status::applied)throw std::runtime_error("native audio publication");
   const unsigned stop=unsigned(*native.read(g::Space::x,emission.sources[0].endRecord));
   reset();wr(Reg_R3,emission.nodes[0].arguments);run(unsigned(emission.nodes[0].runtime),stop);TReg24 r3;dsp.readReg(Reg_R3,r3);++checks;if(output.r3!=unsigned(r3.var)||output.nextEntry!=stop||output.nodes!=emission.sources[0].nodeCount)throw std::runtime_error("native continuation");
   compare(wrapper,scene,visit);++visits;
  }
 }
 std::cout<<"PASS native fixed Character real code relocation/emission/binding/census/physical allocation and joined live coefficient/filter/gain chain; on-chip/external code pools, independently retained whole physical P/X/Y; constructions="<<constructions<<" visits="<<visits<<" exact_checks="<<checks<<" max_error=0; RAM/continuation outputs, not volatile flags or production render activation\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

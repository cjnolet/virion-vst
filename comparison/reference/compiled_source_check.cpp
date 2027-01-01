#include "virion/ti2_compiled_source.hpp"
#include "virion/ti2_program_code_relocation.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <unordered_map>
using namespace dsp56k;namespace v=virion::ti2;namespace s=v::compiled_source;namespace c=v::descriptor_compiler;namespace b=v::source_bindings;
int main(int argc,char** argv){try{
 if(argc!=3)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,value;while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!seed.eof())return 2;
 std::ifstream file(argv[2],std::ios::binary);std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file),{}};const auto resources=b::Resources::parse(bytes.data(),bytes.size());if(!resources)return 2;
 const auto put=[&](EMemArea m,unsigned a,s::I val){memory.set(m,a,unsigned(val)&0xffffffu);};const auto get=[&](EMemArea m,unsigned a){return s::Word(dsp_lab::sign_extend(memory.get(m,a),24));};const auto wr=[&](EReg r,unsigned val){dsp.writeReg(r,TReg24(val&0xffffffu));};
 const auto read=[&](unsigned address)->std::optional<s::Word>{if(address>0xbffff)return {};return get(MemArea_X,address);};const auto writable=[](unsigned address){return address<=0xbffff;};
 const auto readBank=[&](s::Space bank,unsigned address)->std::optional<s::Word>{if(address>0xbffff)return {};return get(bank==s::Space::x?MemArea_X:MemArea_Y,address);};
 std::mt19937 rng(910092);const auto word=[&](){return s::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 auto compilerWrites=std::make_unique<c::Journal>();auto sourceWrites=std::make_unique<s::Journal>();auto emission=std::make_unique<c::Emission>();c::Addressing addressing;addressing.actual=true;addressing.m.fill(0xffffff);
 std::vector<std::array<unsigned,2>> originalEntries;
 for(unsigned at=0x567d3;at<0x56b39;++at){const unsigned descriptor=memory.get(MemArea_X,at);if(descriptor<0x80000&&memory.get(MemArea_X,descriptor)==descriptor+6&&memory.get(MemArea_X,descriptor+5)==0x200){bool found=false;for(const auto& entry:originalEntries)found=found||entry[0]==descriptor;if(!found)originalEntries.push_back({descriptor,memory.get(MemArea_X,descriptor)});}}
 std::uint64_t checks=0;unsigned visits=0,loaderMisses=0,loaderAllocations=0;
 for(unsigned test=0;test<2304;++test){
  const unsigned model=(test/9)%8,exponent=6+test%4,frames=1u<<exponent,offset=frames==512?0:test/9%3*7;
  for(unsigned i=0;i<0x1100;++i){put(MemArea_X,0xc00+i,word());put(MemArea_Y,0xc00+i,word());}
  for(auto pair:std::array<std::array<unsigned,2>,21>{{{{0x1f8c,0x72000}},{{0x1f8d,0x72000}},{{0x1f8e,0x72800}},{{0x1f97,0x73000}},{{0x1f98,0x73000}},{{0x1f99,0x73800}},{{0x1f9a,0xe00}},{{0x1f9b,0}},{{0x1f9c,0}},{{0x54d04,0x74000}},{{0x54d05,0x74000}},{{0x54d06,0x74800}},{{0x54d07,0x77000}},{{0x54d08,0}},{{0x57da3,0xc00}},{{0x54dba,0x76400}},{{0x54dbb,0x76400}},{{0x54dbc,0x76800}},{{0x57d05,0x77900}},{{0x57d06,0x77902}},{{0x53b06,0x20000}}}})put(MemArea_X,pair[0],pair[1]);
  for(const auto& entry:originalEntries)put(MemArea_X,entry[0],entry[1]);put(MemArea_X,0x77900,test%2?0x124c:0x78000);put(MemArea_X,0x77901,test%3?(test%2?0x9b4:16384):0); // actual relocated on-chip/external code and authentic misses
  put(MemArea_X,0x71000,0x400000|resources->source(model)->wrapper);
  for(unsigned i=0;i<13;++i){put(MemArea_X,0x71001+i,0x60000+64*i);put(MemArea_X,0x60000+64*i,word());}
  put(MemArea_X,0x7100d,0xa80111);put(MemArea_X,0x7100e,c::terminator);
  put(MemArea_X,0x60000,int(rng()%0x900000)-0x300000);put(MemArea_X,0x60040,rng()&0x7fffffu);put(MemArea_X,0x600c0,test%2?65536:0);put(MemArea_X,0x60200,rng()&0x7fffffu);put(MemArea_X,0x60240,test%7?word():0);put(MemArea_X,0x60280,0x1a00);put(MemArea_X,0x602c0,test%5?word():0);put(MemArea_X,0x566c3,std::array<int,5>{{0,1,2,65536,131072}}[test%5]);
  put(MemArea_X,0x5ff2d,0x68000);put(MemArea_X,0x5ff2e,0x5fb90);
  for(unsigned i=0;i<frames+offset+4;++i)put(MemArea_X,0x1a00+i,word());
  put(MemArea_X,0x54146,0x10000);put(MemArea_X,0x566c0,rng()&0x7fffffu);put(MemArea_Y,0x1a,6);put(MemArea_Y,0x1b,1280);put(MemArea_Y,0x1e,0x200000);put(MemArea_Y,0x23,frames*128);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,0x7fffff);put(MemArea_Y,0x20,exponent);put(MemArea_Y,0x22,frames);put(MemArea_Y,0x24,frames-1);put(MemArea_Y,0x25,frames/2);put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,offset);put(MemArea_Y,0x43,0x18b4ec);put(MemArea_Y,0x59219,65536);put(MemArea_Y,0x545fd,test%2);put(MemArea_Y,0x4a,word());put(MemArea_Y,0x4b,word());
  compilerWrites->clear();v::program_code::Programs programs;v::program_code::Registers loaderRegisters;
  const auto relocate=[&](unsigned descriptor,const auto& input,const auto& writableX,auto& ordered){bool allocated=false;const auto value=v::program_code::relocate(descriptor,input,writableX,writable,{0x20000,true},ordered,programs,loaderRegisters,&allocated);if(!allocated)++loaderMisses;else ++loaderAllocations;return value==v::program_code::Status::applied?c::Status::applied:c::Status::missingMemory;};
  b::Registers registers{0,0,0x70000,0x71000};const auto emitted=c::emit(*resources,read,writable,*compilerWrites,registers,relocate,addressing,emission.get());if(emitted!=c::Status::applied)throw std::runtime_error("compiler emit rejected");
  c::Registers pass{0x70000,0};const auto census=c::census(read,writable,*compilerWrites,pass,1,addressing);if(census!=c::Status::applied){std::cerr<<"census status="<<unsigned(census)<<" test="<<test<<" end="<<std::hex<<registers.r3<<std::dec<<"\n";throw std::runtime_error("compiler census rejected");}pass.r4=0x70000;if(c::physical(read,writable,*compilerWrites,pass,1,9,addressing)!=c::Status::applied)throw std::runtime_error("compiler physical rejected");
  for(std::size_t i=0;i<compilerWrites->size();++i){const auto& e=*compilerWrites->at(i);if(e.address>=0x20000)dsp.memWriteP(e.address,unsigned(e.value)&0xffffffu);else put(MemArea_X,e.address,e.value);}
  v::program_code::publishPrograms(programs,[&](unsigned at,int value)noexcept{dsp.memWriteP(at,unsigned(value)&0xffffffu);});
  // The enclosing dispatcher owns the final return address. The source
  // invocation range excludes the enclosing terminator record.
  const unsigned end=emission->sources[0].endRecord;put(MemArea_X,end,0x1ff00);
  for(unsigned turn=0;turn<3;++turn){
  // Retain original-produced constructor state, RNG and buffer payloads across
  // visits, including control automation and shrinking/growing density.
  if(turn){put(MemArea_X,0x60040,turn%2?0:0x7fffff);put(MemArea_X,0x60240,turn%2?0:word());}
  std::vector<int> expectedX(0x2000),expectedY(0x100);for(unsigned i=0;i<expectedX.size();++i)expectedX[i]=get(MemArea_X,i);for(unsigned i=0;i<expectedY.size();++i)expectedY[i]=get(MemArea_Y,i);
  std::vector<int> expectedRecords(end-0x70000);for(unsigned i=0;i<expectedRecords.size();++i)expectedRecords[i]=get(MemArea_X,0x70000+i);
  sourceWrites->clear();s::Result result;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto rendered=s::process(*emission,0,readBank,*sourceWrites,result);allocation_probe::trackAllocations=false;if(allocation_probe::allocations)throw std::runtime_error("source processing allocated");if(rendered!=s::Status::applied){std::cerr<<"native status="<<unsigned(rendered)<<" model="<<model<<" test="<<test<<" turn="<<turn<<'\n';throw std::runtime_error("source rejected");}
  std::unordered_map<unsigned,int> final;for(std::size_t i=0;i<sourceWrites->size();++i){const auto& e=*sourceWrites->at(i);final[e.address]=e.value;}
  for(const auto& e:final){if(e.first<expectedX.size())expectedX[e.first]=e.second;else if(e.first>=0x1000000&&e.first-0x1000000<expectedY.size())expectedY[e.first-0x1000000]=e.second;if(e.first>=0x70000&&e.first<end)expectedRecords[e.first-0x70000]=e.second;}
  wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);wr(Reg_R3,0x70001);dsp.setPC(unsigned(get(MemArea_X,0x70000))&0xffffffu);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ff00&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ff00)throw std::runtime_error("source original timeout");
  // The final threaded dispatch advances to the argument cursor of the
  // actual next record. The sentinel is authored by this source-only fixture.
  TReg24 actualR3,actualR5;
  if(!dsp.readReg(Reg_R3,actualR3)||!dsp.readReg(Reg_R5,actualR5)||
     unsigned(actualR3.var)!=end+1||unsigned(actualR5.var)!=(unsigned(get(MemArea_X,end))&0xffffffu)){
   std::cerr<<"source continuation test="<<test<<" turn="<<turn
            <<" expected R3="<<std::hex<<end+1<<" actual R3="<<actualR3.var
            <<" actual R5="<<actualR5.var<<std::dec<<'\n';
   throw std::runtime_error("source continuation mismatch");
  }
  checks+=2;
  const auto check=[&](unsigned key,int expected){const auto actual=get(key>>24?MemArea_Y:MemArea_X,key&0xffffffu);++checks;if(actual!=expected){std::cerr<<"source test="<<test<<" turn="<<turn<<" at="<<std::hex<<key<<std::dec<<" native="<<expected<<" original="<<actual<<'\n';throw std::runtime_error("mismatch");}};
  for(const auto& e:final)check(e.first,e.second);for(unsigned i=0;i<expectedX.size();++i)check(i,expectedX[i]);for(unsigned i=0;i<expectedY.size();++i)check(0x1000000+i,expectedY[i]);for(unsigned i=0;i<expectedRecords.size();++i)check(0x70000+i,expectedRecords[i]);
  ++visits;
  }
 }
 std::cout<<"PASS actual compiler/census/physical→canonical source models0–7 static/pending repeated visits/full memory, live records/buffers/RNG/next-record R3/R5 visits="<<visits<<" codeLoaderAllocations="<<loaderAllocations<<" codeLoaderMisses="<<loaderMisses<<" exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

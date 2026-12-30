#include "virion/ti2_canonical_wave_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <unordered_map>
using namespace dsp56k;namespace s=virion::ti2::canonical_wave;namespace c=virion::ti2::wave_cache;
int main(int argc,char** argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,value;while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!seed.eof())return 2;
 const auto put=[&](EMemArea m,unsigned a,s::I v){memory.set(m,a,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea m,unsigned a){return s::Word(dsp_lab::sign_extend(memory.get(m,a),24));};const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};
 const auto read=[&](s::Space bank,unsigned address)->std::optional<s::Word>{if(address>0xbffff)return {};return get(bank==s::Space::x?MemArea_X:MemArea_Y,address);};
 const auto run=[&](unsigned entry){wr(Reg_SR,0x300);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ff00&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ff00)throw std::runtime_error("original timeout");};
 std::mt19937 rng(910091);const auto word=[&](){return s::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 auto writes=std::make_unique<s::Journal>();unsigned visits=0;std::uint64_t checks=0;
 const auto check=[&](unsigned n,const char* stage){std::unordered_map<unsigned,int> final;for(std::size_t i=0;i<writes->size();++i){const auto& e=*writes->at(i);final[e.address]=e.value;}for(const auto& e:final){const auto actual=get(e.first>>24?MemArea_Y:MemArea_X,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<e.first<<std::dec<<" expected="<<e.second<<" actual="<<actual<<'\n';throw std::runtime_error("mismatch");}}};
 for(unsigned n=0;n<4608;++n){
  const unsigned frames=2u<<(n%9),offset=(n/9)%3*17,phase=0x1000,out=n%6==5?0x1800:phase+n%6;
  for(unsigned i=0;i<frames+offset+8;++i){put(MemArea_X,phase+i,word());put(MemArea_X,0x1800+i,word());}
  for(unsigned i=0;i<16;++i){put(MemArea_Y,0x34+i,word());put(MemArea_X,0x0e + i,word());}
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,0x7fffff);put(MemArea_Y,0x22,frames);put(MemArea_Y,0x25,frames/2);put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,offset);put(MemArea_Y,0x59219,65536);put(MemArea_Y,0x545fd,n%2);
  const unsigned kind=n%3;const unsigned definition=kind==0?0x5fb87:kind==1?0x5fb90:0x80000;
  put(MemArea_X,0x5ff2d,0x68000);put(MemArea_X,0x5ff2e,definition);
  if(kind==2){put(MemArea_X,definition,word());put(MemArea_X,definition+2,3);put(MemArea_X,definition+3,n%2);put(MemArea_X,definition+4,1024);put(MemArea_X,definition+5,0x90000+512);put(MemArea_X,definition+6,512);put(MemArea_X,definition+7,n%2);put(MemArea_X,definition+8,0x7fffff);for(unsigned i=0;i<4096;++i)put(MemArea_X,0x90000+i,word());}
  const std::array<int,4> control{{65536,int(rng()&0x7fffffu),int(rng()&0x7fffffu),n%5?int(rng()&0x7fffffu):-32768}};
  for(unsigned i=0;i<4;++i){put(MemArea_X,0x71000+i,0x71100+i);put(MemArea_X,0x71100+i,control[i]);}put(MemArea_X,0x71004,0x1ff00);
  writes->clear();s::Selection selection;if(s::select(read,*writes,control[0],control[1],control[2],control[3],selection)!=s::Status::applied)throw std::runtime_error("native selector rejected");wr(Reg_R3,0x71000);run(0x590d3);check(n,"select");
  // Canonical metadata is live, including the original pending definition.
  writes->clear();const auto status=s::render(read,*writes,phase,out);if(status!=s::Status::applied){std::cerr<<"render native status="<<unsigned(status)<<" case="<<n<<'\n';throw std::runtime_error("native render rejected");}
  put(MemArea_X,0x71000,phase);put(MemArea_X,0x71001,out);put(MemArea_X,0x71002,0x1ff00);wr(Reg_R3,0x71000);run(0x59121);check(n,"sample");++visits;
 }
 std::cout<<"PASS canonical wave static/pending/live allocated selector and sampler, phase/output aliases, offsets visits="<<visits<<" exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

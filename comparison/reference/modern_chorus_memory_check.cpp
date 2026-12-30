#include "virion/ti2_tape_delay_memory.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace t=virion::ti2::tape_delay;
int main(int argc,char**argv){try{if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,w;while(seed>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!seed.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffffu);};const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x&0xffffffu));};
 const auto node=[&](unsigned entry,const std::vector<int>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x60000+i,args[i]);put(MemArea_X,0x60000+unsigned(args.size()),0x1ee4);wr(Reg_R3,0x60000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x1ee4&&steps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ee4)throw std::runtime_error("node timeout");};
 std::mt19937 rng(780079);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};std::uint64_t checked=0;const auto check=[&](const char* what,int a,int b,unsigned n,unsigned i){if(a!=b){std::cerr<<what<<" n="<<n<<" i="<<i<<" original="<<a<<" native="<<b<<'\n';throw std::runtime_error("mismatch");}++checked;};
 constexpr unsigned base=0x70000,size=0x30000;std::vector<int> heap(size);std::array<int,128> source{},destination{};using J=dsp_lab::runtime::FixedWriteJournal<int,unsigned,1024>;
 for(unsigned n=0;n<768;++n){const bool signal=n%2,second=n%3==0,alias=n%4<2;const unsigned exponent=1+(n/4)%6,frames=1u<<exponent,prefix=n%7,count=second||n%5==0?32766:1022;
  for(unsigned i=0;i<size;++i){heap[i]=word();put(MemArea_X,base+i,heap[i]);}
  t::Allocation allocation;allocation.identity=n%17==0?0:0x76000;const unsigned cursor=0x80000+rng()%count;allocation.descriptor={int(cursor),int(count-1),0x80000,int(count),second?0x90000+int(rng()%1022):0,1021,0x90000,1022};if(allocation.identity)for(unsigned i=0;i<8;++i){heap[allocation.identity-base+i]=allocation.descriptor[i];put(MemArea_X,allocation.identity+i,allocation.descriptor[i]);}
  const unsigned in=alias?cursor+unsigned(n%5):0x62000,out=alias?cursor+unsigned(n%9):0x62400;
  for(unsigned i=0;i<128;++i){source[i]=word();destination[i]=word();if(!alias){put(MemArea_X,in+i,source[i]);put(MemArea_X,out+i,destination[i]);}}
  put(MemArea_X,0x65000,int(allocation.identity));const int target=int(rng()%0x3f7f00)+128;put(MemArea_X,0x65001,target);int activity=word();put(MemArea_X,0x1f48,activity);t::Reader history{target+int(n%401)-200,word()};const auto initial=history;
  for(unsigned i=0;i<7;++i)put(MemArea_Y,0x20+i,get(MemArea_Y,0x4f000+8*exponent+i));put(MemArea_Y,0x27,int(prefix));if(get(MemArea_Y,0x22)!=int(frames))throw std::runtime_error("unqualified geometry row");
  J writes;const auto external=[&](unsigned address)->std::optional<int>{if(const auto w=writes.latest(address))return w;if(address>=base&&address-base<size)return heap[address-base];if(!alias&&address>=in&&address-in<source.size())return source[address-in];if(!alias&&address>=out&&address-out<destination.size())return destination[address-out];return {};};
  t::MemoryVisit writer;if(!writer.restore(allocation)||!writer.begin({heap.data(),base,heap.size()},external))throw std::runtime_error("writer restore");
  const auto input=[&](unsigned i){return writer.at(in+prefix+i,external);};const bool written=signal?writer.writeSignalFrom(input,external,frames):writer.writeFrom(input,external,frames);if(!written)throw std::runtime_error("writer rejected");for(std::size_t i=0;i<writer.writes().size();++i){const auto* e=writer.writes().at(i);if(!writes.stage(e->address,e->value))return 2;}
  node(signal?0x5c34a:0x5c30d,{0x65000,int(in)});
  for(unsigned i=0;i<size;++i)check("writer heap",get(MemArea_X,base+i),external(base+i).value(),n,i);
  t::MemoryVisit reader;if(!reader.restore(writer.allocation())||!reader.begin({heap.data(),base,heap.size()},external))throw std::runtime_error("reader restore");std::array<int,64> audio{};
  t::ReadEffects effects;if(!reader.readTo(history,target,activity,audio,external,frames,get(MemArea_Y,0x21),[&](unsigned i,int sample){return bool(external(out+prefix+i))&&writes.stage(out+prefix+i,sample);},&effects))throw std::runtime_error("reader rejected");
  node(0x5c1d3,{0x65000,0x65001,initial.previousDelay,int(out),initial.previousOutput});
  if(effects.retuned){check("reader X0E",get(MemArea_X,0xe),effects.x0E,n,0);check("reader Y34",get(MemArea_Y,0x34),effects.y34,n,0);check("reader Y35",get(MemArea_Y,0x35),effects.y35,n,0);}
  check("history delay",get(MemArea_X,0x60002),history.previousDelay,n,0);check("history output",get(MemArea_X,0x60004),history.previousOutput,n,0);check("activity",get(MemArea_X,0x1f48),activity,n,0);
  if(allocation.identity)for(unsigned i=0;i<8;++i)check("descriptor",get(MemArea_X,allocation.identity+i),writer.allocation().descriptor[i],n,i);
  for(std::size_t i=0;i<writes.size();++i){const auto* e=writes.at(i);if(e->address>=base&&e->address-base<size)heap[e->address-base]=e->value;else if(!alias&&e->address>=out&&e->address-out<destination.size())destination[e->address-out]=e->value;}
  for(unsigned i=0;i<size;++i)check("canonical heap",get(MemArea_X,base+i),heap[i],n,i);if(!alias)for(unsigned i=0;i<128;++i)check("output footprint",get(MemArea_X,out+i),destination[i],n,i);
 }
 std::cout<<"PASS Modern Chorus variable-span memory words="<<checked<<" max_error=0\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

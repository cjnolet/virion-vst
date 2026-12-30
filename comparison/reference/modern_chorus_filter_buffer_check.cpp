#include "virion/ti2_chorus_filter_buffer.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace t=virion::ti2::modern_chorus;
int main(int argc,char**argv){try{if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,w;while(seed>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!seed.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffffu);};const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x&0xffffffu));};
 const auto node=[&](unsigned entry,unsigned record){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R3,record);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x1ee4&&steps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ee4)throw std::runtime_error("node timeout");};
 std::mt19937 rng(780083);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};std::uint64_t checked=0;
 constexpr unsigned base=0x70000,size=8192;std::vector<int> heap(size);using J=dsp_lab::runtime::FixedWriteJournal<int,unsigned,512>;
 for(unsigned n=0;n<32768;++n){const unsigned descriptor=std::array<unsigned,4>{{0x5951f,0x59581,0x5969b,0x5971f}}[n%4],frames=2u<<((n/4)%7),prefix=(n/28)%9;const unsigned record=base+0x1800,count=descriptor==0x5971f?8:(descriptor==0x5969b?6:4);unsigned source=base+0x400,destination=n%5?unsigned(int(source)+int(n%129)-64):base+0x800;if(n%11==0){source=unsigned(int(record)+2-int(prefix)-int(frames-2));destination=base+0x800;}else if(n%13==0&&frames+2<=count)destination=record+2-prefix;
  for(unsigned i=0;i<size;++i){heap[i]=word();put(MemArea_X,base+i,heap[i]);}heap[record-base]=int(source);heap[record-base+1]=int(destination);heap[record-base+count]=0x1ee4;for(unsigned i=0;i<=count;++i)put(MemArea_X,record+i,heap[record-base+i]);
  std::array<int,5> coefficients;for(unsigned i=0;i<5;++i){coefficients[i]=word();put(MemArea_Y,0x38+i,coefficients[i]);}put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x27,int(prefix));J writes;
  const auto read=[&](unsigned at)->std::optional<int>{if(const auto w=writes.latest(at))return w;if(at<base||at-base>=size)return {};return heap[at-base];};const auto store=[&](unsigned at,int value){return at>=base&&at-base<size&&writes.stage(at,value);};t::filter_buffer::Result result;
  if(!t::filter_buffer::run(descriptor,record,frames,int(prefix),coefficients,read,store,result))throw std::runtime_error("native filter rejected");node(descriptor+6,record);
  for(std::size_t i=0;i<writes.size();++i){const auto* e=writes.at(i);heap[e->address-base]=e->value;}for(unsigned i=0;i<size;++i){const auto actual=get(MemArea_X,base+i);if(actual!=heap[i]){std::cerr<<"filter n="<<n<<" descriptor="<<std::hex<<descriptor<<" offset="<<i<<std::dec<<" frames="<<frames<<" destination="<<int(destination)-int(source)<<" actual="<<actual<<" native="<<heap[i]<<'\n';throw std::runtime_error("filter mismatch");}++checked;}
 }
 std::cout<<"PASS Chorus filter buffer aliases exact_words="<<checked<<" max_error=0\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

#include "virion/ti2_raw511_late_delay.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace n=virion::ti2::raw511_late_delay;
int main(int argc,char**argv){try{if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffff);};const auto get=[&](EMemArea a,unsigned p){const auto x=memory.get(a,p);return x&0x800000?int(x)-0x1000000:int(x);};const auto wr=[&](EReg reg,unsigned x){dsp.writeReg(reg,TReg24(x));};
 const auto node=[&](unsigned entry,const std::vector<int>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x70000+i,args[i]);put(MemArea_X,0x70000+unsigned(args.size()),0x71000);wr(Reg_R3,0x70000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x71000&&steps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x71000)throw std::runtime_error("node timeout");};
 std::mt19937 rng(730073);const auto word=[&](){return int(rng()&0xffffff)-8388608;};unsigned checks=0;
 const auto check=[&](const char*label,int a,int b,unsigned t,unsigned i){if(a!=b){std::cerr<<label<<" test="<<t<<" i="<<i<<" original="<<a<<" native="<<b<<'\n';throw std::runtime_error(label);}++checks;};
 for(unsigned t=0;t<131200;++t){const int rate=t%2?1849688:2013265;const int raw=t<131072?int(t/2)*128:word();const auto p=n::produce(rate,raw);if(!p)throw std::runtime_error("produce");put(MemArea_Y,0x45,rate);wr(Reg_Y0,unsigned(raw));wr(Reg_R2,0);put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,0x565ac);wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);dsp.setPC(0x1ef0);unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<100)dsp.execInterpreter();if(dsp.getPC().var!=0x1ef2)throw std::runtime_error("producer timeout");check("capacity",get(MemArea_X,0x565a7),p->capacity,t,0);check("delay",get(MemArea_X,0x566b1),p->delay,t,0);}
 std::vector<int> heap(0x20000);unsigned audio=0,heapChecks=0;
 for(unsigned t=0;t<4096;++t){for(unsigned i=0;i<heap.size();++i){heap[i]=word();put(MemArea_Y,0x80000+i,heap[i]);}
  n::State state;const bool second=t%3==0;const unsigned count=t%2&&!second?1022:32766;const int delay=t%11==0?-1000:t%7==0?0x3fffff:int(rng()&0x3f7fff);n::Stereo samples{};
  for(unsigned ch=0;ch<2;++ch){auto& a=state.channels[ch];a.identity=t%19==0?0:(t%2?0x9f000:0x74000)+ch*16;const unsigned base=ch&&t%4==0?0x80000:0x80000+ch*0x8000;a.descriptor={int(base+rng()%count),int(count-1),int(base),int(count),second?int(0x90000+rng()%1022):0,1021,0x90000,1022};put(MemArea_X,0x73000+ch,int(a.identity));for(unsigned i=0;i<8;++i){const int actual=i==0&&a.identity>=0x80000?int(base+(unsigned(a.descriptor[0])-base+128)%count):a.descriptor[i];if(a.identity)put(MemArea_X,a.identity+i,actual);if(a.identity>=0x80000)heap[a.identity-0x80000+i]=actual;}for(unsigned i=0;i<66;++i){const int v=word();put(MemArea_X,0x72000+ch*128+i,v);if(i<64)samples[ch][i]=v;}}
  n::Transaction owner,next;if(!owner.restore(state))throw std::runtime_error("restore");n::Context context;context.memory={heap.data(),0x80000,heap.size()};context.activity1F48=word();put(MemArea_X,0x1f48,context.activity1F48);put(MemArea_X,0x73004,delay);put(MemArea_Y,0x22,64);put(MemArea_Y,0x25,32);put(MemArea_Y,0x26,31);put(MemArea_Y,0x27,0);
  const auto status=owner.process(next,context,delay,samples);if(status!=n::Status::applied){std::cerr<<"native status="<<unsigned(status)<<" t="<<t<<'\n';throw std::runtime_error("native process");}next.commit();
  for(unsigned ch=0;ch<2;++ch){node(0x5c34a,{int(0x73000+ch),int(0x72000+ch*128)});node(0x5c273,{0x73004,int(0x73000+ch),0,int(0x72000+ch*128)});for(unsigned i=0;i<64;++i){check("audio",get(MemArea_X,0x72000+ch*128+i),samples[ch][i],t,i);++audio;}if(state.channels[ch].identity)for(unsigned i=0;i<8;++i)check("descriptor",get(MemArea_X,state.channels[ch].identity+i),next.state().channels[ch].descriptor[i],t,i);}
  check("activity",get(MemArea_X,0x1f48),context.activity1F48,t,0);for(unsigned i=0;i<heap.size();++i){check("heap",get(MemArea_Y,0x80000+i),heap[i],t,i);++heapChecks;}
 }
 std::cout<<"PASS checks="<<checks<<" audio="<<audio<<" canonical_heap="<<heapChecks<<" max_error=0\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

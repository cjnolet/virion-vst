#include "virion/ti2_canonical_receiver_services.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <vector>
using namespace dsp56k;namespace p=virion::ti2::canonical_cb4;namespace registry=virion::ti2::canonical_receiver_services;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!f.eof())return 2;}
 std::map<unsigned,p::Word> expected;
 const auto put=[&](EMemArea s,unsigned at,p::Word value){memory.set(s,at,unsigned(value)&0xffffffu);if(s!=MemArea_P)expected[*virion::ti2::canonical_bus::key(s==MemArea_X?p::Space::x:p::Space::y,at)]=value;};
 const auto get=[&](p::Space s,unsigned at){return p::Word(dsp_lab::sign_extend(memory.get(s==p::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};const auto accumulator=[&](EReg r){TReg56 v;dsp.readReg(r,v);return dsp_lab::sign_extend(std::uint64_t(v.var)&0xffffffffffffffULL,56);};
 const auto read=[&](p::Space area,unsigned at)->std::optional<p::Word>{return at<=0xbffff?std::optional<p::Word>(get(area,at)):std::nullopt;};
 std::mt19937 rng(100017);const auto word=[&](){return p::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};std::uint64_t scenarios=0,checks=0;
 std::vector<unsigned> aliases;for(unsigned raw=0;raw<512;++raw)if(registry::supports(unsigned(get(p::Space::x,0x47b52+2*raw))))aliases.push_back(raw);std::vector<unsigned> reachedBytes(aliases.size()*128);unsigned originalCallbacks=0;
 for(unsigned raw:aliases)if(!registry::supports(unsigned(get(p::Space::x,0x47b52+2*raw)))){std::cerr<<"missing registry raw="<<raw<<'\n';return 1;}
 for(unsigned group=0;group<aliases.size();++group)for(unsigned test=0;test<256;++test){
  const unsigned raw=aliases[group],byte=test%128,batch=test/128,entry=0xcb4,target=unsigned(get(p::Space::x,0x47b52+2*raw));expected.clear();
  p::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=0x70000;initial.m[i]=0xffffff;initial.n[i]=rng()&0xffffffu;}initial.r[1]=0x72040;initial.r[4]=0x721a9;initial.r[2]=0x47b52+2*raw;initial.x0=word();initial.x1=word();initial.y0=int(byte*0x10000);initial.y1=word();initial.a=p::I(word())*0x1000000+(rng()&0xffffffu);initial.b=p::I(word())*0x1000000+(rng()&0xffffffu);
  for(unsigned at=0x71f00;at<0x72600;++at)put(MemArea_X,at,0);for(unsigned at=0x481ab;at<0x481bf;++at)put(MemArea_X,at,word());for(unsigned at:{0u,3u,4u,5u,0xb4fu}){put(MemArea_X,at,0);put(MemArea_Y,at,0);}for(unsigned at=0x1f38;at<0x1f77;++at)put(MemArea_X,at,0);for(unsigned at=0x56684;at<=0x566b0;++at)put(MemArea_X,at,0);
  for(unsigned at:{0x54131u,0x54132u,0x54133u,0x54134u,0x54135u,0x54137u,0x54138u,0x4994eu,0x485a4u})put(MemArea_X,at,0);for(unsigned at=0x49951;at<0x499c1;++at)put(MemArea_X,at,0);
  put(MemArea_Y,0x481a6,batch?0x10000:0);put(MemArea_Y,0x48467,0);put(MemArea_X,0x484b5,0x1000);put(MemArea_X,0x484b6,0x1000);put(MemArea_X,0x484b7,0);put(MemArea_X,0x4923a,0x3c0000);put(MemArea_X,0x49238,1);put(MemArea_X,0x55fe4,word());put(MemArea_X,0x48101,1);put(MemArea_X,initial.r[1]-8,0x100000);put(MemArea_X,initial.r[1]+0x9f,batch?0x10000:0);
  for(unsigned lane=0;lane<3;++lane){const int off=int(lane*8)-0x27;put(MemArea_X,initial.r[1]+off+1,0x334);put(MemArea_X,initial.r[1]+off+2,0x300000);put(MemArea_Y,initial.r[4]+off,0x400000);put(MemArea_Y,initial.r[4]+off+1,int(batch<<16));put(MemArea_Y,initial.r[4]+off+4,0x100000);}
  const unsigned count=1+batch;put(MemArea_X,0x49236,int(count));for(unsigned at=0x50;at<0x50+50*4;++at){put(MemArea_X,at,0);put(MemArea_Y,at,0);}for(unsigned row=0;row<4;++row){const unsigned at=0x50+50*row;put(MemArea_X,at+0x2c,int(initial.r[1]));put(MemArea_X,at+0x2e,int((48+row)*0x10000));}
  for(unsigned off:{0x28u,0x29u,0x2au}){put(MemArea_X,initial.r[1]+off,0x400000);put(MemArea_Y,initial.r[4]+off,0x400000);}put(MemArea_Y,initial.r[4]+0x2a,1);put(MemArea_X,initial.r[1]+0x2e,batch?0x400000:0);put(MemArea_Y,initial.r[4]+0x2b,batch?1:0);put(MemArea_X,initial.r[1]+0x119,1);put(MemArea_Y,initial.r[4]+0x97,int(initial.r[1]+0xa1));put(MemArea_X,initial.r[1]+0x17,0x500000);put(MemArea_Y,initial.r[4]+0x17,0x300000);put(MemArea_Y,initial.r[4]+0x22,0x3c0000);put(MemArea_Y,initial.r[4]+0x70,0x4696d);put(MemArea_Y,initial.r[4]+0x8b,0x4696d);
  // Authentic none target (X481C0=51DC0/RTS), with all twenty route rows valid.
  for(unsigned row=0;row<20;++row){put(MemArea_X,initial.r[1]+0xd5+3*row,0x481c0);put(MemArea_Y,initial.r[4]+0xc1+row,int(3*row));}
  const unsigned previousLA=std::array<unsigned,3>{{0,0x12345,0xffffff}}[test%3];
  const unsigned callerDepth=test%4;p::Journal journal;auto candidate=initial;registry::ReturnStack actualStack;actualStack.size=callerDepth+1;for(unsigned i=0;i<callerDepth;++i)actualStack.top[i]=0x1e82+4*(callerDepth-1-i);actualStack.top[callerDepth]=0x1ef2;const auto result=registry::receiveFromEntry(candidate,read,journal,&actualStack,previousLA);if(result!=registry::Status::applied){std::cerr<<"rejection raw="<<raw<<" target="<<std::hex<<target<<" test="<<std::dec<<test<<" status="<<unsigned(result)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_LA,previousLA);wr(Reg_SP,0);dsp.writeReg(Reg_SC,dsp56k::TReg5(0));for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}wr(Reg_X0,unsigned(initial.x0));wr(Reg_X1,unsigned(initial.x1));wr(Reg_Y0,unsigned(initial.y0));wr(Reg_Y1,unsigned(initial.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,callerDepth?0x1e80:unsigned(entry));for(unsigned i=0;i<callerDepth;++i){const unsigned pc=0x1e80+4*i;dsp.memWriteP(pc,0xbf080);dsp.memWriteP(pc+1,i+1<callerDepth?pc+4:unsigned(entry));dsp.memWriteP(pc+2,0xc);}dsp.setPC(0x1ef0);unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<30000){if(unsigned(dsp.getPC().var)==target){++reachedBytes[128*group+byte];++originalCallbacks;}dsp.execInterpreter();}if(dsp.getPC().var!=0x1ef2){std::cerr<<"watchdog raw="<<raw<<" pc="<<std::hex<<dsp.getPC().var;return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?p::Space::y:p::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word entry="<<std::hex<<unsigned(entry)<<" test="<<std::dec<<test<<" key="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<" R1="<<candidate.r[1]<<"/"<<reg(Reg_R1)<<" R4="<<candidate.r[4]<<"/"<<reg(Reg_R4)<<" stack="<<get(p::Space::x,0x52032)<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i],actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(wanted!=actual){std::cerr<<"register entry="<<std::hex<<unsigned(entry)<<" test="<<std::dec<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<4;++i){const auto wanted=std::array<p::Word,4>{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}}[i],actual=p::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(wanted!=actual){std::cerr<<"data entry="<<std::hex<<unsigned(entry)<<" test="<<std::dec<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto wanted=i?candidate.b:candidate.a,actual=accumulator(i?Reg_B:Reg_A);++checks;if(wanted!=actual){std::cerr<<"accumulator entry="<<std::hex<<unsigned(entry)<<" test="<<std::dec<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  ++scenarios;
 }
 for(unsigned value:reachedBytes)if(!value)throw std::runtime_error("missing actual registry alias/byte cell");std::cout<<"PASS receiver registry original aliases="<<aliases.size()<<" actual_pc_byte_cells="<<reachedBytes.size()<<" original_callback_visits="<<originalCallbacks<<" scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

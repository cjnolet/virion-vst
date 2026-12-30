#include "virion/ti2_modern_chorus_word.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;namespace c=virion::ti2::modern_chorus;
int main(int argc,char**argv){try{
 if(argc!=2&&argc!=3)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;
 const auto put=[&](EMemArea a,unsigned p,int x){memory.set(a,p,unsigned(x)&0xffffffu);};const auto get=[&](EMemArea a,unsigned p){return int(dsp_lab::sign_extend(memory.get(a,p),24));};const auto wr=[&](EReg r,unsigned x){dsp.writeReg(r,TReg24(x&0xffffffu));};
 const auto node=[&](unsigned entry,const std::vector<int>& args){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);for(unsigned i=0;i<args.size();++i)put(MemArea_X,0x60000+i,args[i]);put(MemArea_X,0x60000+unsigned(args.size()),0x1ee4);wr(Reg_R3,0x60000);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0x1ee4&&steps++<2000){if(argc==3&&entry==0x5c5d0){TReg24 ah,al,bh,bl,x0,x1,y0,y1,r6;TReg8 ae,be;dsp.readReg(Reg_A1,ah);dsp.readReg(Reg_A0,al);dsp.readReg(Reg_A2,ae);dsp.readReg(Reg_B1,bh);dsp.readReg(Reg_B0,bl);dsp.readReg(Reg_B2,be);dsp.readReg(Reg_X0,x0);dsp.readReg(Reg_X1,x1);dsp.readReg(Reg_Y0,y0);dsp.readReg(Reg_Y1,y1);dsp.readReg(Reg_R6,r6);std::cout<<std::hex<<dsp.getPC().var<<" A="<<unsigned(ae.var)<<":"<<ah.var<<":"<<al.var<<" B="<<unsigned(be.var)<<":"<<bh.var<<":"<<bl.var<<" x0="<<x0.var<<" x1="<<x1.var<<" y0="<<y0.var<<" y1="<<y1.var<<" r6="<<r6.var<<"\n";}dsp.execInterpreter();}if(dsp.getPC().var!=0x1ee4)throw std::runtime_error("node timeout");};
 c::HyperTables tables;for(unsigned i=0;i<9;++i)tables.spread[i]=get(MemArea_Y,0x5c574+i);for(unsigned i=0;i<10;++i)tables.mix[i]=get(MemArea_Y,0x5c5b2+i);
 std::uint64_t checks=0;const auto check=[&](const char*label,int a,int b,unsigned n){if(a!=b){std::cerr<<label<<" n="<<n<<" original="<<a<<" native="<<b<<'\n';throw std::runtime_error("mismatch");}++checks;};
 std::mt19937 rng(780078);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};constexpr std::array<int,12> edges{{-8388608,-8388607,-4194304,-1,0,1,65536,4194303,4194304,4194305,8388606,8388607}};
 for(unsigned n=0;n<65536;++n){const int a=n<144?edges[n%12]:word(),b=n<144?edges[n/12]:word(),minimum=word(),rate=word();put(MemArea_X,0x62000,a);put(MemArea_X,0x62001,b);put(MemArea_X,0x62002,minimum);put(MemArea_Y,0x16,1);put(MemArea_Y,0x43,rate);
  const auto spread=c::spread(tables,a,b);if(!spread)throw std::runtime_error("spread rejected");node(0x5c590,{0x62000,0x62001,0x62100,0x62101,0x62102});for(unsigned i=0;i<3;++i)check("spread",get(MemArea_X,0x62100+i),(*spread)[i],n);
  if(argc==3){std::cout<<"native input="<<std::hex<<unsigned(a)<<","<<unsigned(b)<<" tables=";for(unsigned i=0;i<4;++i)std::cout<<tables.mix[i]<<",";std::cout<<"\n";}const auto mix=c::hyperMix(tables,a,b,1);if(!mix)throw std::runtime_error("mix rejected");node(0x5c5d0,{0x62000,0x62001,0x62100,0x62101,0x62102,0x62103});for(unsigned i=0;i<4;++i)check("hyper mix",get(MemArea_X,0x62100+i),(*mix)[i],n);
  const auto frequency=c::frequencyLimit(a,b,minimum,rate,1);if(!frequency)throw std::runtime_error("frequency rejected");node(0x5c618,{0x62000,0x62001,0x62002,0x62100});check("frequency",get(MemArea_X,0x62100),*frequency,n);
  const auto shape=c::rotaryShape(a,b);if(!shape)throw std::runtime_error("shape rejected");node(0x5ba2d,{0x62000,0x62001,0x62100});check("rotary shape",get(MemArea_X,0x62100),*shape,n);
  const auto attenuation=c::rotaryAttenuation(a,b);if(!attenuation)throw std::runtime_error("attenuation rejected");node(0x5ee65,{0x62000,0x62001,0x62100});check("rotary attenuation",get(MemArea_X,0x62100),*attenuation,n);
  put(MemArea_X,0x5cfb0,b);const auto fade=c::rotaryCrossfade(a,b);if(!fade)throw std::runtime_error("crossfade rejected");node(0x5d00e,{0x62000,0x62100,0x62101});for(unsigned i=0;i<2;++i)check("rotary fade",get(MemArea_X,0x62100+i),(*fade)[i],n);
  const auto offset=c::rotaryPhaseOffset(a,b,minimum);if(!offset)throw std::runtime_error("phase offset rejected");node(0x5b818,{0x62000,0x62001,0x62002,0x62100});check("rotary phase offset",get(MemArea_X,0x62100),*offset,n);
  put(MemArea_Y,0x45,rate);const auto time=c::rotaryTime(a,rate);if(!time)throw std::runtime_error("time rejected");node(0x5c3c1,{0x62000,0x62100});check("rotary time",get(MemArea_X,0x62100),*time,n);
  const auto panCoordinate=int(unsigned(a)&0x7fffff);put(MemArea_X,0x62000,panCoordinate);const auto pan=c::rotaryPan(panCoordinate,b,[&](c::I at)->std::optional<int>{if(at<0x5bb36||at>=0x5bb58)return {};return get(MemArea_Y,unsigned(at));});if(!pan)throw std::runtime_error("pan rejected");node(0x5bb68,{0x62000,0x62001,0x62100,0x62101});for(unsigned i=0;i<2;++i)check("rotary pan",get(MemArea_X,0x62100+i),(*pan)[i],n);

 }
 std::cout<<"PASS Modern Chorus scalar controls exact words="<<checks<<" max_error=0\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

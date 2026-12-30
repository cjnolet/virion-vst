#include "virion/ti2_primary_control_frontend.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace f=virion::ti2::primary_control;namespace p=virion::ti2::primary_word;
static int sw(unsigned v){return int(dsp_lab::sign_extend(v&0xffffffu,24));}
int main(int argc,char** argv){
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56367 ioY;Peripherals56362 ioX(&ioY);
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&ioX,&ioY);
 std::ifstream seed(argv[1]);unsigned space,at,bits;
 while(seed>>std::hex>>space>>at>>bits)memory.set(EMemArea(space),at,bits);
 if(!seed.eof()||memory.get(MemArea_P,0x72f)!=0x0a71ce)return 2;
 const auto put=[&](EMemArea a,unsigned x,int v){if(a==MemArea_P)dsp.memWriteP(x,unsigned(v)&0xffffffu);else memory.set(a,x,unsigned(v)&0xffffffu);};
 const auto get=[&](EMemArea a,unsigned x){return sw(memory.get(a,x));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 virion::ti2::OscillatorTables tables;tables.hasClassic=tables.hasClassicPitch=true;
 for(unsigned i=0;i<36;++i)tables.classicPitchPowers[i]=get(MemArea_Y,0x469e0+i);
 for(unsigned i=0;i<65;++i)tables.classicPitchShape[i]=get(MemArea_Y,0x46a04+i);
 for(unsigned i=0;i<64;++i)tables.classic[i]={get(MemArea_Y,0x40002+2*i)-0x820,get(MemArea_Y,0x40003+2*i)};
 for(unsigned x=0x40082;x<0x453be;++x)tables.classicSamples.push_back(get(MemArea_X,x));
 std::array<int,6> descriptor;for(unsigned i=0;i<6;++i)descriptor[i]=get(MemArea_Y,0x469da+i);
 const auto resources=p::Resources::bind(tables,descriptor);if(!resources)return 2;
 std::mt19937 random(470047);unsigned vectors=0,words=0;
 const auto word=[&](){return sw(random());};const auto depth=[&](){return int(random()%0x2001)-0x1000;};
 for(unsigned n=0;n<4096;++n){
  const bool enteredAlternate=n%4!=0;
  auto currentCode=enteredAlternate?virion::ti2::quality_owner::OscillatorCode::alternate:virion::ti2::quality_owner::OscillatorCode::ordinary;
  const std::array<unsigned,3> sites{{0x4a3,0x4a9,0x4aa}};
  const std::array<unsigned,3> ordinaryWords{{0x4f925,0x4f927,0x4f928}},alternateWords{{0x4f926,0x4f929,0x4f92a}};
  for(unsigned i=0;i<3;++i)dsp.memWriteP(sites[i],memory.get(MemArea_P,(enteredAlternate?alternateWords:ordinaryWords)[i]));
  const unsigned base=0x50+(n%55)*0x32,partBase=0x70040,target=partBase+0x169;
  virion::ti2::part_control::PartSnapshot part;part.originalR1=partBase;
  const auto px=[&](int o)->int&{return part.x[unsigned(o+0x40)];};const auto py=[&](int o)->int&{return part.y[unsigned(o+0x40)];};
  px(0x20)=(n&8)?0x50201:0;px(9)=n%3==0?0x685:n%3==1?0x6a0:0x6aa;py(-1)=-0x800000;px(0xd)=n%5==0?0x10000:0;px(0)=0x200000;py(0)=0x200000;
  px(1)=int(n%128)*0x10000;py(1)=int(n%128)*0x10000;
  px(4)=tables.classic[n%64].center+0x400820;px(5)=tables.classic[n%64].scale;
  py(4)=tables.classic[(n*7)%64].center+0x400820;py(5)=tables.classic[(n*7)%64].scale;
  for(int offset:{-0xa,-8,-6,-5,-4,-3,-2,2,3,6,7,8,0xa,0xb,0xf,0x10})px(offset)=depth();
  for(int offset:{-0xa,-8,-6,-5,-4,-3,2,3,6,7,8,0xa,0xb,0x10})py(offset)=depth();
  // Spectral shape0 stays negative even with modulation, unless this is a
  // declared admitted boundary. Shape63 leaves generous modulation headroom.
  px(3)=0;px(2)=0;py(3)=0;
  py(0xd)=n%3?int(n%3==1?-1:1):0;py(-0xc)=depth();px(-0xc)=int(random()%0x40000);
  virion::ti2::part_control::PhysicalWorkingCopy physical;
  for(auto& v:physical.x)v=word();for(auto& v:physical.y)v=word();
  physical.x[0x26]=0x30000|(n%2?0x400000:0);physical.y[0x26]=word();physical.x[0x27]=0x36000;physical.y[0x27]=0x600;
  physical.x[0x28]=0xf0000;physical.y[0x28]=0x100000;physical.x[0x2e]=0x3c0000;
  physical.x[0x2a]=n%4==0?0x7fffff:n%4==1?-0x7fffff:word()/64;physical.y[0x2a]=n%4==0?0x7fffff:n%4==1?-0x7fffff:word()/64;physical.y[0x30]=word()/64;
  p::Cache cache;for(auto& v:cache.x)v=word();for(auto& v:cache.y)v=word();
  p::Globals globals;for(auto& v:globals.y46A45)v=word();globals.y46A45[0x46a5a - 0x46a45]=0;globals.y46A45[0x46a5b - 0x46a45]=0;globals.y46A45[0x46a5c - 0x46a45]=enteredAlternate?2:64;globals.y46A45[0x46a5d - 0x46a45]=enteredAlternate?64:1;globals.y46A45[0x46a5e - 0x46a45]=enteredAlternate?0xc000:0;globals.rateX48167=std::array<int,4>{{0,0x400000,0x7fffff,-0x800000}}[n%4];
  f::Scratch scratch;for(auto& v:scratch.x566B2)v=word();scratch.yB1B=word();
  f::Inputs input;input.exponent55FDA=6+(n/64)%4;input.frames55FD9=1u<<input.exponent55FDA;
  input.qualityX4816D=(n/4)%2;input.randomX4C000=word();input.modX4815B=depth();input.modX4815F=depth();input.pitchY46A75=depth();
  for(unsigned turn=0;turn<4;++turn){
   // Live raw-part control production, not capturedB1C cache replay.
   px(1)=int((n+turn*13)%128)*0x10000;
   py(1)=int((n+turn*21)%128)*0x10000;
   px(4)=tables.classic[(n+turn*11)%64].center+0x400820;px(5)=tables.classic[(n+turn*11)%64].scale;
   py(4)=tables.classic[(n*7+turn*17)%64].center+0x400820;py(5)=tables.classic[(n*7+turn*17)%64].scale;
   px(6)=depth();py(6)=depth();physical.x[0x2e]=int((n+turn)%128)*0x10000;
   if(n%7==0){py(-2)=1;px(0xa)=-0x10000;py(0xa)=px(0xb)=py(0xb)=0;}

   virion::ti2::source_owner::Sources source;for(auto& v:source.words)v=word();
   for(unsigned i=0;i<part.x.size();++i){put(MemArea_X,partBase-0x40+i,part.x[i]);put(MemArea_Y,target-0x40+i,part.y[i]);}
   for(unsigned i=0;i<50;++i){put(MemArea_X,base+i,physical.x[i]);put(MemArea_Y,base+i,physical.y[i]);}
   for(unsigned i=0;i<12;++i){put(MemArea_X,0xb1c+i,cache.x[i]);put(MemArea_Y,0xb1c+i,cache.y[i]);}
   for(unsigned i=0;i<28;++i)put(MemArea_Y,0x46a45+i,globals.y46A45[i]);
   for(unsigned i=0;i<20;++i)put(MemArea_X,0x566b2+i,scratch.x566B2[i]);
   put(MemArea_X,0xb1a,scratch.xB1A);put(MemArea_X,0xb1b,scratch.xB1B);put(MemArea_Y,0xb1a,scratch.yB1A);put(MemArea_Y,0xb1b,scratch.yB1B);
   put(MemArea_Y,0x566c2,scratch.x566B2[0x10]);put(MemArea_Y,0x34,scratch.y34);put(MemArea_Y,0x46a6e,scratch.y46A6E);put(MemArea_Y,0x46a70,scratch.y46A70);
   for(unsigned i=0;i<7;++i)put(MemArea_Y,7+i,source.words[i]);
   put(MemArea_X,0x4c000,input.randomX4C000);put(MemArea_X,0x485a3,input.tuningX485A3);put(MemArea_X,0x4815b,input.modX4815B);put(MemArea_X,0x4815f,input.modX4815F);put(MemArea_Y,0x46a75,input.pitchY46A75);
   put(MemArea_X,0x48167,*globals.rateX48167);put(MemArea_X,0x4816d,input.qualityX4816D);put(MemArea_X,0x484b7,input.rateX484B7);put(MemArea_X,0x1e70,input.rateX1E70);put(MemArea_X,0x1f81,input.controllerX1F81);
   put(MemArea_Y,0x55fda,int(input.exponent55FDA));put(MemArea_Y,0x55fd9,int(input.frames55FD9));put(MemArea_Y,0x16,1);put(MemArea_X,2,int(base));
   wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_M6,input.frames55FD9-1);wr(Reg_N6,2);wr(Reg_R6,0xc00);wr(Reg_R0,base);wr(Reg_R1,partBase);wr(Reg_R4,target);
   dsp.setPC(0x72f);unsigned steps=0;while(dsp.getPC().var!=0x430&&steps++<10000)dsp.execInterpreter();
   if(dsp.getPC().var!=0x430){std::cerr<<"prefix execution "<<n<<' '<<turn<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 2;}
   f::Result result;const auto status=f::prepare(part,source,physical,cache,globals,scratch,input,result,nullptr,currentCode);
   if(status!=f::Status::applied){std::cerr<<"native status "<<int(status)<<' '<<n<<' '<<turn<<'\n';return 1;}
   currentCode=*result.visit.qualityCode;
   for(unsigned i=0;i<3;++i)if(memory.get(MemArea_P,sites[i])!=memory.get(MemArea_P,(currentCode==virion::ti2::quality_owner::OscillatorCode::alternate?alternateWords:ordinaryWords)[i])){std::cerr<<"quality code mismatch "<<n<<' '<<turn<<'\n';return 1;}
   const auto check=[&](EMemArea a,unsigned at,int value){++words;if(value!=get(a,at)){std::cerr<<"prefix "<<n<<' '<<turn<<" area="<<int(a)<<" address="<<std::hex<<at<<std::dec<<" native="<<value<<" original="<<get(a,at)<<" YD="<<source.words[6]<<" mod="<<input.modX4815F<<" pY8="<<py(8)<<'\n';return false;}return true;};
   for(unsigned i=0;i<50;++i)if(!check(MemArea_X,base+i,physical.x[i])||!check(MemArea_Y,base+i,physical.y[i]))return 1;
   for(unsigned i=0;i<12;++i)if(!check(MemArea_X,0xb1c+i,cache.x[i])||!check(MemArea_Y,0xb1c+i,cache.y[i]))return 1;
   for(unsigned i=0;i<28;++i)if(!check(MemArea_Y,0x46a45+i,globals.y46A45[i]))return 1;
   for(unsigned i=0;i<20;++i)if(!check(MemArea_X,0x566b2+i,scratch.x566B2[i]))return 1;
   for(auto pair:{std::pair<unsigned,int>{0xb1a,scratch.yB1A},{0xb1b,scratch.yB1B},{0x566c2,scratch.x566B2[0x10]},{0x34,scratch.y34},{0x46a6e,scratch.y46A6E},{0x46a70,scratch.y46A70}})if(!check(MemArea_Y,pair.first,pair.second))return 1;
   if(!check(MemArea_X,0xb1a,scratch.xB1A)||!check(MemArea_X,0xb1b,scratch.xB1B)||!check(MemArea_Y,0xe,globals.sourceSelectorE))return 1;
   // Execute the unchanged original source vector after its genuine producer,
   // retaining its exact return and circular-register environment.
   put(MemArea_P,0x1f00,0x0bf080);put(MemArea_P,0x1f01,0x430);put(MemArea_P,0x1f02,0);
   wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));dsp.setPC(0x1f00);steps=0;while(dsp.getPC().var!=0x1f02&&steps++<524288)dsp.execInterpreter();if(dsp.getPC().var!=0x1f02)return 2;
   std::array<int,512> output{};p::Result vectorResult;
   const auto vstatus=p::process(*resources,p::Physical::row(physical.x,physical.y),cache,globals,result.visit,output,vectorResult);
   if(vstatus!=p::Status::applied){std::cerr<<"vector native status="<<int(vstatus)<<" n="<<n<<" turn="<<turn<<" pitch="<<globals.y46A45[0]<<","<<globals.y46A45[1]<<" waves="<<cache.x[4]<<","<<cache.y[3]<<'\n';return 1;}
   for(unsigned i=0;i<input.frames55FD9;++i)if(!check(MemArea_Y,0xc00+i,output[i])||(result.visit.splitSources&&!check(MemArea_X,0xc00+i,vectorResult.splitOutput[i])))return 1;
   for(unsigned i=0;i<50;++i)if(!check(MemArea_X,base+i,physical.x[i])||!check(MemArea_Y,base+i,physical.y[i]))return 1;
   for(unsigned i=0;i<12;++i)if(!check(MemArea_X,0xb1c+i,cache.x[i])||!check(MemArea_Y,0xb1c+i,cache.y[i]))return 1;
   for(unsigned i=0;i<28;++i)if(!check(MemArea_Y,0x46a45+i,globals.y46A45[i]))return 1;
   if(!check(MemArea_Y,0xe,globals.sourceSelectorE))return 1;
   ++vectors;
  }
 }
 std::cout<<"PASS original alternate-quality primary control prefixes and continued source vectors="<<vectors<<" compared_words="<<words<<" max_error=0\n";
}

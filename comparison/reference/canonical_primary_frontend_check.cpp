#include "virion/ti2_canonical_primary_frontend.hpp"
#include "virion/ti2_canonical_primary_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <map>
#include <string_view>
using namespace dsp56k;
namespace f=virion::ti2::primary_control;namespace p=virion::ti2::primary_word;
static int sw(unsigned v){return int(dsp_lab::sign_extend(v&0xffffffu,24));}
int main(int argc,char** argv){
 if(argc!=2&&argc!=3)return 2;
 const std::string_view mode=argc==3?argv[2]:"ordinary";
 const bool splitReapply=mode=="advanced-split-reapply",splitReset=mode=="advanced-split-reset";
 const bool splitBody=mode=="advanced-split-body",splitVariants=mode=="advanced-split";
 const bool splitEpoch=splitBody||splitVariants||splitReapply||splitReset;
 const bool alternateEpoch=mode=="advanced-alternate";
 const bool mixedEpoch=splitEpoch||alternateEpoch;
 if(argc==3&&mode!="advanced"&&!mixedEpoch)return 2;
 const bool advanced=argc==3;
 DefaultMemoryValidator validator;Peripherals56362 ioX;Peripherals56367 ioY;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&ioX,&ioY);
 std::ifstream seed(argv[1]);unsigned space,at,bits;
 while(seed>>std::hex>>space>>at>>bits)memory.set(EMemArea(space),at,bits);
 if(!seed.eof()||memory.get(MemArea_P,0x72f)!=0x0a71ce)return 2;
 const auto put=[&](EMemArea a,unsigned x,int v){memory.set(a,x,unsigned(v)&0xffffffu);};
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
 std::array<unsigned,3> descriptorVisits{},splitEpochs{},ordinaryCodeWords{};
 unsigned nonzeroMixedWords=0,nonzeroSplitWords=0,epochTransitions=0,qualityStores=0,splitCalls=0,plainSplitVectors=0;
 const auto word=[&](){return sw(random());};const auto depth=[&](){return int(random()%0x2001)-0x1000;};
 using Code=virion::ti2::quality_owner::OscillatorCode;
 constexpr std::array<unsigned,3> codeSites{{0x4a3,0x4a9,0x4aa}};
 constexpr std::array<std::array<unsigned,3>,2> templates{{
  {{0x4f925,0x4f927,0x4f928}},{{0x4f926,0x4f929,0x4f92a}}
 }};
 for(unsigned n=0;n<(mixedEpoch?256u:1024u);++n){
  auto code=mixedEpoch&&!splitBody&&((n/3)&1u)?Code::alternate:Code::ordinary;
  if(mixedEpoch)
   for(unsigned i=0;i<codeSites.size();++i)
    dsp.memWriteP(codeSites[i],memory.get(MemArea_P,templates[unsigned(code)][i]));
  const unsigned base=0x50+(n%55)*0x32,partBase=0x70040,target=partBase+0x169;
  virion::ti2::part_control::PartSnapshot part;part.originalR1=partBase;
  const auto px=[&](int o)->int&{return part.x[unsigned(o+0x40)];};const auto py=[&](int o)->int&{return part.y[unsigned(o+0x40)];};
  if(advanced){
   const auto model=0x10000*int(1+n%7);
   px(0x127)=n%3!=1?model:0;
   py(0x127)=n%3!=0?model:0;
   px(0x11)=0x48980+int(n%3)*2;
   py(0x11)=0x48a00+int(n%3)*2;
  }
  if(splitEpoch)px(0x20)=0x50201;
  px(9)=std::array<int,4>{{0x685,0x6a0,0x6aa,0x6bc}}[n%4];px(0xd)=n%2?0x100000:0;py(-1)=-0x800000;px(0)=0x200000;py(0)=0x200000;
  px(1)=int(n%64)*0x10000;py(1)=int(n%128)*0x10000;
  px(4)=tables.classic[n%64].center+0x400820;px(5)=tables.classic[n%64].scale;
  py(4)=tables.classic[(n*7)%64].center+0x400820;py(5)=tables.classic[(n*7)%64].scale;
  for(int offset:{-0xa,-8,-6,-5,-4,-3,-2,2,3,6,7,8,0xa,0xb,0xf,0x10})px(offset)=depth();
  for(int offset:{-0xa,-8,-6,-5,-4,-3,2,3,6,7,8,0xa,0xb,0x10})py(offset)=depth();
  // Spectral shape0 stays negative even with modulation, unless this is a
  // declared admitted boundary. Shape63 leaves generous modulation headroom.
  px(3)=0;px(2)=0;py(3)=0;
  py(0x13)=std::array<int,4>{{0,0x200000,0x400000,0x600000}}[(n/4)%4];
  py(0xd)=n%3?int(n%3==1?-1:1):0;py(-0xc)=depth();px(-0xc)=int(random()%0x40000);
  virion::ti2::part_control::PhysicalWorkingCopy physical;
  for(auto& v:physical.x)v=word();for(auto& v:physical.y)v=word();
  physical.x[0x26]=0x30000|(n%2?0x400000:0);physical.y[0x26]=word();physical.x[0x27]=0x36000;physical.y[0x27]=0x600;
  physical.x[0x28]=0xf0000;physical.y[0x28]=0x100000;physical.x[0x2e]=0x3c0000;
  physical.x[0x2a]=n%4==0?0x7fffff:n%4==1?-0x7fffff:word()/64;physical.y[0x2a]=n%4==0?0x7fffff:n%4==1?-0x7fffff:word()/64;physical.y[0x30]=word()/64;
  p::Cache cache;for(auto& v:cache.x)v=word();for(auto& v:cache.y)v=word();
  p::Globals globals;for(auto& v:globals.y46A45)v=word();globals.y46A45[0x46a5a - 0x46a45]=0;globals.y46A45[0x46a5b - 0x46a45]=0;globals.y46A45[0x46a5c - 0x46a45]=64;globals.y46A45[0x46a5d - 0x46a45]=1;globals.y46A45[0x46a5e - 0x46a45]=0;
  if(code==Code::alternate){
   globals.y46A45[0x46a5c - 0x46a45]=2;
   globals.y46A45[0x46a5d - 0x46a45]=64;
   globals.y46A45[0x46a5e - 0x46a45]=0xc000;
  }
  f::Scratch scratch;for(auto& v:scratch.x566B2)v=word();scratch.yB1B=word();
  f::Inputs input;input.exponent55FDA=6+(n/64)%4;input.frames55FD9=1u<<input.exponent55FDA;
  input.randomX4C000=word();input.modX4815B=depth();input.modX4815F=depth();input.pitchY46A75=depth();
  if(advanced){input.controllerX1F81=depth();input.rateX484B7=depth();input.rateX1E70=depth();}
  if(mixedEpoch){
   input.qualityX4816D=alternateEpoch||splitReapply||(splitVariants&&((n/6)&1u));
   put(MemArea_X,0x48167,std::array<int,4>{{0,0x400000,0x7fffff,-0x800000}}[n%4]);
  }
  for(unsigned turn=0;turn<4;++turn){
   // Live raw-part control production, not capturedB1C cache replay.
   px(1)=int((n+turn*13)%(advanced?128:64))*0x10000;
   py(1)=int((n+turn*21)%128)*0x10000;
   px(4)=tables.classic[(n+turn*11)%64].center+0x400820;px(5)=tables.classic[(n+turn*11)%64].scale;
   py(4)=tables.classic[(n*7+turn*17)%64].center+0x400820;py(5)=tables.classic[(n*7+turn*17)%64].scale;
   px(6)=depth();py(6)=depth();physical.x[0x2e]=int((n+turn)%128)*0x10000;
   if(n%8==0){py(-2)=1;px(0xa)=-0x10000;py(0xa)=px(0xb)=py(0xb)=0;}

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
   put(MemArea_X,0x4816d,input.qualityX4816D);put(MemArea_X,0x484b7,input.rateX484B7);put(MemArea_X,0x1e70,input.rateX1E70);put(MemArea_X,0x1f81,input.controllerX1F81);
   put(MemArea_Y,0x55fda,int(input.exponent55FDA));put(MemArea_Y,0x55fd9,int(input.frames55FD9));put(MemArea_Y,0x16,1);put(MemArea_X,2,int(base));
   put(MemArea_X,0,int(partBase));put(MemArea_Y,0,int(target));put(MemArea_Y,2,0x45c80);put(MemArea_Y,0x4856e,int(input.frames55FD9/2));
   std::array<int,512> noiseBefore{};for(unsigned i=0;i<512;++i)noiseBefore[i]=get(MemArea_X,0x4c000+i);
   const auto canonical=[&](virion::ti2::wave_cache::Space area,unsigned address)->std::optional<int>{if(address>0xbffff)return {};return get(area==virion::ti2::wave_cache::Space::x?MemArea_X:MemArea_Y,address);};
   virion::ti2::program_context::Journal writes;f::Result canonicalResult;
   const auto prepared=virion::ti2::canonical_primary_frontend::process(code,canonical,writes,canonicalResult);
   if(prepared!=virion::ti2::canonical_primary_frontend::Status::applied){std::cerr<<"canonical reject n="<<n<<" turn="<<turn<<" status="<<int(prepared)<<'\n';return 1;}
   if(splitEpoch){
    const auto codeRead=[&](unsigned at)->std::optional<int>{return get(MemArea_P,at);};
    if(virion::ti2::canonical_primary_frontend::stageCompiledSplitBody(codeRead,writes)!=
       virion::ti2::canonical_primary_frontend::Status::applied)return 1;
   }
   namespace cp=virion::ti2::canonical_primary;
   const auto sourceRead=[&](cp::Area area,unsigned address)->std::optional<int>{return get(area==cp::Area::x?MemArea_X:area==cp::Area::y?MemArea_Y:MemArea_P,address);};
   cp::WordContext context;context.modifiers.fill(0xffffff);context.modifiers[6]=input.frames55FD9-1;context.alternateN6=2;
   auto sourceWrites=writes;cp::WordResult sourceResult;
   if(canonicalResult.ordinarySources&&cp::processWordImage(canonicalResult.visit,context,sourceRead,sourceWrites,sourceResult)!=cp::Status::applied){std::cerr<<"canonical vector rejected n="<<n<<" turn="<<turn<<'\n';return 1;}
   wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_M6,input.frames55FD9-1);wr(Reg_N6,2);wr(Reg_R6,0xc00);wr(Reg_R0,base);wr(Reg_R1,partBase);wr(Reg_R4,target);
   int boundary=0x430;
   const unsigned ordinary=unsigned(px(0x127)==0)+unsigned(py(0x127)==0);
   if(canonicalResult.ordinarySources!=ordinary)return 1;
   if(advanced){
    dsp.memWriteP(0x1f00,0x0bf080);dsp.memWriteP(0x1f01,0x72f);dsp.memWriteP(0x1f02,0);
    if(!ordinary)boundary=0x1f02;
    dsp.setPC(0x1f00);
   }else dsp.setPC(0x72f);
   bool executedSplit=false;
   unsigned steps=0;while(dsp.getPC().var!=boundary&&steps++<10000){
    executedSplit=executedSplit||dsp.getPC().var==0x61d;
    dsp.execInterpreter();
   }
   if(dsp.getPC().var!=boundary){std::cerr<<"prefix execution "<<n<<' '<<turn<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 2;}
   f::Result result=canonicalResult;
   if(mixedEpoch){
    const auto expected=input.qualityX4816D?Code::alternate:Code::ordinary;
    if(result.splitRouting!=splitEpoch||result.visit.splitSources||result.visit.qualityCode!=expected){
     std::cerr<<"Native mixed epoch geometry n="<<n<<" turn="<<turn<<'\n';return 1;
    }
    if(alternateEpoch){
     for(unsigned i=0;i<codeSites.size();++i){
      ++words;
      if(memory.get(MemArea_P,codeSites[i])!=memory.get(MemArea_P,templates[unsigned(expected)][i])){
       std::cerr<<"Original mixed epoch code n="<<n<<" turn="<<turn<<" site="<<std::hex<<codeSites[i]<<'\n';return 1;
      }
     }
    }else{
     bool modeMatches[2]{true,true};
     for(unsigned candidate=0;candidate<2;++candidate)
      for(unsigned i=0;i<codeSites.size();++i)
       modeMatches[candidate]=modeMatches[candidate]&&memory.get(MemArea_P,codeSites[i])==
        memory.get(MemArea_P,templates[candidate][i]);
     ++splitEpochs[modeMatches[0]?0:modeMatches[1]?1:2];
     splitCalls+=executedSplit;
    }
    epochTransitions+=code!=expected;
    code=expected;
   }
   const auto forwarded=[&](virion::ti2::wave_cache::Space area,unsigned address,int original){return writes.latest(virion::ti2::wave_cache::key(area,address)).value_or(original);};
   for(unsigned i=0;i<50;++i){physical.x[i]=forwarded(virion::ti2::wave_cache::Space::x,base+i,physical.x[i]);physical.y[i]=forwarded(virion::ti2::wave_cache::Space::y,base+i,physical.y[i]);}
   for(unsigned i=0;i<12;++i){cache.x[i]=forwarded(virion::ti2::wave_cache::Space::x,0xb1c+i,cache.x[i]);cache.y[i]=forwarded(virion::ti2::wave_cache::Space::y,0xb1c+i,cache.y[i]);}
   for(unsigned i=0;i<28;++i)globals.y46A45[i]=forwarded(virion::ti2::wave_cache::Space::y,0x46a45+i,globals.y46A45[i]);
   for(unsigned i=0;i<20;++i)scratch.x566B2[i]=forwarded(virion::ti2::wave_cache::Space::x,0x566b2+i,scratch.x566B2[i]);
   scratch.xB1A=forwarded(virion::ti2::wave_cache::Space::x,0xb1a,scratch.xB1A);scratch.xB1B=forwarded(virion::ti2::wave_cache::Space::x,0xb1b,scratch.xB1B);scratch.yB1A=forwarded(virion::ti2::wave_cache::Space::y,0xb1a,scratch.yB1A);scratch.yB1B=forwarded(virion::ti2::wave_cache::Space::y,0xb1b,scratch.yB1B);
   scratch.y34=forwarded(virion::ti2::wave_cache::Space::y,0x34,scratch.y34);scratch.y46A6E=forwarded(virion::ti2::wave_cache::Space::y,0x46a6e,scratch.y46A6E);scratch.y46A70=forwarded(virion::ti2::wave_cache::Space::y,0x46a70,scratch.y46A70);
   globals.sourceSelectorE=forwarded(virion::ti2::wave_cache::Space::y,0xe,globals.sourceSelectorE);globals.priorYB1B=scratch.yB1B;globals.xB1A=scratch.xB1A;globals.xB1B=scratch.xB1B;globals.yB1A=scratch.yB1A;
   for(std::size_t i=0;i<writes.size();++i){const auto&e=*writes.at(i);++words;const auto area=e.address>>24;
    const auto actual=get(area==2?MemArea_P:area==1?MemArea_Y:MemArea_X,e.address&0xffffffu);
    if(area==2)++qualityStores;
    if(actual!=e.value){std::cerr<<"journal n="<<n<<" turn="<<turn<<" address="<<std::hex<<e.address<<" native="<<e.value<<" original="<<actual<<std::dec<<" split_calls="<<splitCalls<<" split_code_profiles="<<splitEpochs[0]<<','<<splitEpochs[1]<<','<<splitEpochs[2]<<'\n';return 1;}}
   std::array<int,512> nativeNoise{};for(unsigned i=0;i<512;++i){nativeNoise[i]=forwarded(virion::ti2::wave_cache::Space::x,0x4c000+i,noiseBefore[i]);if(nativeNoise[i]!=get(MemArea_X,0x4c000+i))return 1;}
   const auto check=[&](EMemArea a,unsigned at,int value){++words;if(value!=get(a,at)){std::cerr<<"prefix "<<n<<' '<<turn<<" area="<<int(a)<<" address="<<std::hex<<at<<std::dec<<" native="<<value<<" original="<<get(a,at)<<" YD="<<source.words[6]<<" mod="<<input.modX4815F<<" pY8="<<py(8)<<'\n';return false;}return true;};
   for(unsigned i=0;i<50;++i)if(!check(MemArea_X,base+i,physical.x[i])||!check(MemArea_Y,base+i,physical.y[i]))return 1;
   for(unsigned i=0;i<12;++i)if(!check(MemArea_X,0xb1c+i,cache.x[i])||!check(MemArea_Y,0xb1c+i,cache.y[i]))return 1;
   for(unsigned i=0;i<28;++i)if(!check(MemArea_Y,0x46a45+i,globals.y46A45[i]))return 1;
   for(unsigned i=0;i<20;++i)if(!check(MemArea_X,0x566b2+i,scratch.x566B2[i]))return 1;
   for(auto pair:{std::pair<unsigned,int>{0xb1a,scratch.yB1A},{0xb1b,scratch.yB1B},{0x566c2,scratch.x566B2[0x10]},{0x34,scratch.y34},{0x46a6e,scratch.y46A6E},{0x46a70,scratch.y46A70}})if(!check(MemArea_Y,pair.first,pair.second))return 1;
   if(!check(MemArea_X,0xb1a,scratch.xB1A)||!check(MemArea_X,0xb1b,scratch.xB1B)||!check(MemArea_Y,0xe,globals.sourceSelectorE))return 1;
   if(splitEpoch&&get(MemArea_P,0x471)==get(MemArea_P,0x62a)&&
      get(MemArea_P,0x4a0)==get(MemArea_P,0x62c)&&get(MemArea_P,0x4a1)==get(MemArea_P,0x712))
    ++ordinaryCodeWords[ordinary];
   if(advanced){++descriptorVisits[ordinary];if(!ordinary)continue;}
   // Execute the unchanged original source vector after its genuine producer,
   // retaining its exact return and circular-register environment.
   std::array<int,512> originalSplitX{};
   if(splitEpoch)for(unsigned i=0;i<input.frames55FD9;++i)originalSplitX[i]=get(MemArea_X,0xc00+i);
   const bool splitOperand=splitEpoch&&get(MemArea_P,0x471)==get(MemArea_P,0x62b);
   const bool splitStore=splitEpoch&&get(MemArea_P,0x4a0)==get(MemArea_P,0x62d);
   const bool advancedNoRing=splitEpoch&&get(MemArea_P,0x4a1)==get(MemArea_P,0x712);
   put(MemArea_P,0x1f00,0x0bf080);put(MemArea_P,0x1f01,0x430);put(MemArea_P,0x1f02,0);
   wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));dsp.setPC(0x1f00);steps=0;while(dsp.getPC().var!=0x1f02&&steps++<100000)dsp.execInterpreter();if(dsp.getPC().var!=0x1f02)return 2;
   if(splitEpoch){
    if(splitOperand||splitStore||!advancedNoRing){std::cerr<<"Original mixed Split body retained split instructions\n";return 1;}
    for(unsigned i=0;i<input.frames55FD9;++i){
     ++words;
     if(originalSplitX[i]!=get(MemArea_X,0xc00+i)){
      std::cerr<<"Original mixed Split unexpectedly wrote the X source plane\n";return 1;
     }
    }
    ++plainSplitVectors;
   }
   if(!advanced){
    std::array<int,512> output{};p::Result vectorResult;
    p::NoiseInput noiseInput{&nativeNoise};
    const auto vstatus=p::process(*resources,p::Physical::row(physical.x,physical.y),cache,globals,result.visit,output,vectorResult,&noiseInput);
    if(vstatus!=p::Status::applied){std::cerr<<"vector native status="<<int(vstatus)<<" n="<<n<<" turn="<<turn<<" pitch="<<globals.y46A45[0]<<","<<globals.y46A45[1]<<" waves="<<cache.x[4]<<","<<cache.y[3]<<'\n';return 1;}
    for(unsigned i=0;i<input.frames55FD9;++i)if(!check(MemArea_Y,0xc00+i,output[i]))return 1;
    for(unsigned i=0;i<50;++i)if(!check(MemArea_X,base+i,physical.x[i])||!check(MemArea_Y,base+i,physical.y[i]))return 1;
    for(unsigned i=0;i<12;++i)if(!check(MemArea_X,0xb1c+i,cache.x[i])||!check(MemArea_Y,0xb1c+i,cache.y[i]))return 1;
    for(unsigned i=0;i<28;++i)if(!check(MemArea_Y,0x46a45+i,globals.y46A45[i]))return 1;
    if(!check(MemArea_Y,0xe,globals.sourceSelectorE))return 1;
   }
   std::map<unsigned,int> sourceExpected;for(std::size_t i=0;i<sourceWrites.size();++i){const auto& e=*sourceWrites.at(i);sourceExpected[e.address]=e.value;}
   for(const auto& store:sourceExpected){const auto address=store.first;const auto value=store.second;++words;
    const auto actual=get(address>>24==2?MemArea_P:address>>24==1?MemArea_Y:MemArea_X,address&0xffffffu);
    if(advanced&&address>=0x1000c00&&address<0x1000c00+input.frames55FD9&&value)++nonzeroMixedWords;
    if(splitEpoch&&address>=0xc00&&address<0xc00+input.frames55FD9&&value)++nonzeroSplitWords;
    if(actual!=value){
     std::cerr<<"joined source n="<<n<<" turn="<<turn<<" address="<<std::hex<<address<<" native="<<value<<" original="<<actual<<std::dec<<" split_calls="<<splitCalls<<" split_code_profiles="<<splitEpochs[0]<<','<<splitEpochs[1]<<','<<splitEpochs[2];
     if(splitEpoch){
      unsigned changedX=0;
      for(unsigned i=0;i<input.frames55FD9;++i)changedX+=originalSplitX[i]!=get(MemArea_X,0xc00+i);
      std::cerr<<" split_operand="<<splitOperand<<" split_store="<<splitStore
               <<" advanced_no_ring="<<advancedNoRing<<" original_changed_x_words="<<changedX;
     }
     std::cerr<<'\n';return 1;}}
   ++vectors;
  }
 }
 if(advanced){
  if(!descriptorVisits[0]||!descriptorVisits[1]||descriptorVisits[2]||vectors!=descriptorVisits[1]||!nonzeroMixedWords)return 1;
  if(splitEpoch&&(plainSplitVectors!=vectors||ordinaryCodeWords[0]!=descriptorVisits[0]||
                  ordinaryCodeWords[1]!=vectors||splitEpochs[2]||nonzeroSplitWords||
                  splitCalls!=vectors+descriptorVisits[0]||
                  (splitVariants&&(!splitEpochs[0]||!splitEpochs[1]))))return 1;
  if(alternateEpoch&&(!epochTransitions||qualityStores<3*epochTransitions))return 1;
  std::cout<<"PASS advanced descriptors and mixed ordinary-source vectors through P72F/P430"
           <<" dual_advanced="<<descriptorVisits[0]<<" mixed="<<descriptorVisits[1]
           <<" vectors="<<vectors<<" nonzero_mixed_words="<<nonzeroMixedWords
           <<" split_words="<<nonzeroSplitWords<<" code_transitions="<<epochTransitions<<" quality_stores="<<qualityStores
           <<" split_calls="<<splitCalls<<" split_code_profiles="<<splitEpochs[0]<<','<<splitEpochs[1]<<','<<splitEpochs[2]
           <<" plain_split_vectors="<<plainSplitVectors
           <<" ordinary_code_words="<<ordinaryCodeWords[0]<<','<<ordinaryCodeWords[1]
           <<" compared_words="<<words<<" max_error=0\n";
  return 0;
 }
 std::cout<<"PASS canonical-memory primary frontend and original continued source vectors="<<vectors<<" compared_words="<<words<<" max_error=0\n";
}

#include "virion/ti2_primary_control_frontend.hpp"
#include "virion/ti2_primary_control_receivers.hpp"
#include "virion/ti2_matrix_primary_receivers.hpp"
#include <vector>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace f=virion::ti2::primary_control;namespace p=virion::ti2::primary_word;
static int sw(unsigned v){return int(dsp_lab::sign_extend(v&0xffffffu,24));}
int main(int argc,char** argv){
 if(argc!=2&&argc!=4&&argc!=5&&argc!=6)return 2;
 const bool matrixPrimary=argc==6&&std::string(argv[4])=="--matrix-primary";
 if(argc==6&&!matrixPrimary)return 2;
 const bool coupledPitch=(argc==5&&std::string(argv[4])=="--coupled-pitch")||matrixPrimary;
 const bool fullPitch=(argc==5&&(std::string(argv[4])=="--full-pitch"||coupledPitch))||matrixPrimary;
 const bool highPitch=(argc==5&&(std::string(argv[4])=="--high-pitch"||fullPitch))||matrixPrimary;
 if(argc==5&&!highPitch)return 2;
 namespace pr=virion::ti2::primary_receivers;
 pr::Owner receiverOwner;std::optional<pr::Resources> primaryReceiverResources;
 std::optional<virion::ti2::matrix_words::Resources> matrixResources;
 std::optional<virion::ti2_control_receivers::Metadata> receiverMetadata;
 if(argc>=4) {
  const auto bytes=[](const char* path){std::ifstream file(path,std::ios::binary);return std::vector<std::uint8_t>{std::istreambuf_iterator<char>(file),{}};};
  auto raw=bytes(argv[2]);auto resources=pr::Resources::parse(raw.data(),raw.size());raw=bytes(argv[3]);receiverMetadata=virion::ti2_control_receivers::Metadata::parse(raw.data(),raw.size());
  if(!resources||!receiverMetadata||!receiverOwner.initialize(*resources))return 2;
  primaryReceiverResources=*resources;
  if(matrixPrimary){raw=bytes(argv[5]);matrixResources=virion::ti2::matrix_words::Resources::parse(raw.data(),raw.size());if(!matrixResources)return 2;}
 }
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
 std::mt19937 random(490049);unsigned vectors=0,words=0,receiverActive=0;
 const auto word=[&](){return sw(random());};const auto depth=[&](){return int(random()%0x2001)-0x1000;};
 for(unsigned n=0;n<4096;++n){
  const unsigned base=0x50+(n%55)*0x32,partBase=0x70040,target=partBase+0x169;
  virion::ti2::part_control::PartSnapshot part;part.originalR1=partBase;
  const auto px=[&](int o)->int&{return part.x[unsigned(o+0x40)];};const auto py=[&](int o)->int&{return part.y[unsigned(o+0x40)];};
  px(9)=n%3==0?0x685:n%3==1?0x6a0:0x6aa;py(-1)=-0x800000;px(0)=0x200000;py(0)=0x200000;
  px(1)=int(64+n%64)*0x10000;py(1)=int(n%128)*0x10000;
  px(4)=tables.classic[n%64].center+0x400820;px(5)=tables.classic[n%64].scale;
  py(4)=tables.classic[(n*7)%64].center+0x400820;py(5)=tables.classic[(n*7)%64].scale;
  for(int offset:{-0xa,-8,-6,-5,-4,-3,-2,2,3,6,7,8,0xa,0xb,0xf,0x10})px(offset)=depth();
  for(int offset:{-0xa,-8,-6,-5,-4,-3,2,3,6,7,8,0xa,0xb,0x10})py(offset)=depth();
  // Full primary shape0..127 with live spectral/saw/pulse switching.
  px(3)=0;px(2)=0;py(3)=0;
  py(0xd)=n%3?int(n%3==1?-1:1):0;py(-0xc)=depth();px(-0xc)=int(random()%0x40000);
  virion::ti2::part_control::PhysicalWorkingCopy physical;
  for(auto& v:physical.x)v=word();for(auto& v:physical.y)v=word();
  physical.x[0x26]=0x30000|(n%2?0x400000:0);physical.y[0x26]=word();physical.x[0x27]=0x36000;physical.y[0x27]=0x600;
  physical.x[0x28]=0xf0000;physical.y[0x28]=0x100000;physical.x[0x2e]=0x3c0000;
  physical.x[0x2a]=n%4==0?0x7fffff:n%4==1?-0x7fffff:word()/64;physical.y[0x2a]=n%4==0?0x7fffff:n%4==1?-0x7fffff:word()/64;physical.y[0x30]=word()/64;
  p::Cache cache;for(auto& v:cache.x)v=word();for(auto& v:cache.y)v=word();
  p::Globals globals;for(auto& v:globals.y46A45)v=word();globals.y46A45[0x46a5a - 0x46a45]=0;globals.y46A45[0x46a5b - 0x46a45]=0;globals.y46A45[0x46a5c - 0x46a45]=64;globals.y46A45[0x46a5d - 0x46a45]=1;globals.y46A45[0x46a5e - 0x46a45]=0;
  f::Scratch scratch;for(auto& v:scratch.x566B2)v=word();scratch.yB1B=word();
  f::Inputs input;input.exponent55FDA=6+(n/64)%4;input.frames55FD9=1u<<input.exponent55FDA;
  input.randomX4C000=word();input.modX4815B=depth();input.modX4815F=depth();input.pitchY46A75=depth();
  virion::ti2::part_control::Expanded matrixExpanded;virion::ti2::matrix_words::Globals matrixGlobals;
  const unsigned matrixExpandedBase=0x45c80+(n%55)*0x3b;
  if(matrixPrimary) {
   px(0xb2)=py(0xb2)=px(0xca)=px(0xcb)=1;
   constexpr std::array<unsigned,6> callbacks{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
   for(unsigned i=0;i<6;++i)px(int(callbacks[i]))=int(matrixResources->sources[19+(n+i)%21].callback);
   for(unsigned i=0;i<20;++i){
    px(0xc1+int(i))=int(random()%0x100001)-0x80000;py(0xc1+int(i))=int(3*(n%2?random()%20:i));
    const auto ordinal=pr::receivers[(n+i)%12].ordinal;
    px(0xd5+int(3*i))=int(receiverMetadata->binding(ordinal)->descriptor);
    const int initial=(ordinal==19||ordinal==24)?int((n+i)%60)*65536:0x400000;
    virion::ti2::MatrixTarget value(initial);px(0xd6+int(3*i))=value.high();px(0xd7+int(3*i))=sw(value.low());
   }
   matrixExpanded.at(0xe)=word();
  }
  for(unsigned turn=0;turn<4;++turn){
   // Live raw-part control production, not capturedB1C cache replay.
   px(1)=int((n+turn*37)%128)*0x10000;
   if(n%4==0){const int boundaries[]={0x3fffff,0x400000,0x400001,0x5fffff,0x600000,0x600001,0x7effff,0x7f0000};px(1)=boundaries[(n/4+turn)%8];}
   py(1)=int((n+turn*21)%128)*0x10000;
   px(4)=tables.classic[(n+turn*11)%64].center+0x400820;px(5)=tables.classic[(n+turn*11)%64].scale;
   py(4)=tables.classic[(n*7+turn*17)%64].center+0x400820;py(5)=tables.classic[(n*7+turn*17)%64].scale;
   px(6)=depth();py(6)=depth();physical.x[0x2e]=int((n+turn)%128)*0x10000;
   if(n%8==0){py(-2)=1;px(0xa)=-0x10000;py(0xa)=px(0xb)=py(0xb)=0;}

   if(coupledPitch){py(-2)=(n/3)%2;px(0xd)=n%5==0?int(((n*17+turn)*0x101u)&0x7fffffu):0;}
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
   if(receiverMetadata) {
    // Separate opt-in receiver cohort. The original default recipe and RNG
    // draws above are unchanged. Both engines execute actual raw setters
    // before the already qualified ordinary producer/vector continuation.
    px(-1)=0x200000;put(MemArea_X,partBase-1,px(-1));
    const unsigned index=n%55;physical.x[0x2c]=int(partBase);
    pr::Voices owners;owners.physical[index]=&physical;owners.part[index]=partBase;
    for(unsigned i=0;i<55;++i)put(MemArea_X,0x50+0x32*i+0x2c,int(owners.part[i]));
    pr::Globals ownerGlobals;ownerGlobals.physicalCount=55;
    ownerGlobals.revision55FE4=get(MemArea_X,0x55fe4);ownerGlobals.interpolationY4847A=get(MemArea_Y,0x4847a);
    put(MemArea_X,0x49236,55);
    for(const auto& receiver:pr::receivers) {
     int q=0;
     switch(receiver.ordinal) {
     case 17:q=int((n+turn*37)%128)*65536+int((n*113+turn*7)&0xffff);break;
     case 18:q=int((n*13+turn*11)%128)*65536+int((n+turn)&0xffff);break;
     case 19:q=int((n+turn*11)%64)*65536;break;
     case 20:case 25:q=int(fullPitch?((n*7+turn*31)%128):(63+turn))*65536+int(n&0xffff);break;
     case 21:case 31:q=fullPitch?int((n*11+turn*17)%128)*65536+int((n*257+turn)&0xffff):96*65536;break;
     case 22:q=int((n+turn*21)%128)*65536;break;
     case 23:q=int((n*7+turn*13)%128)*65536;break;
     case 24:q=int((n*7+turn*17)%64)*65536;break;
     case 26:q=int(highPitch?((n+turn*31)%128):(turn*2+n%2))*65536+int(n&0xffff);break;
     case 33:q=coupledPitch?int((n+turn*19)%128)*65536+int((n*137+turn)&0xffff):0;break;
     default:return 2;
     }
     if(highPitch&&n%64==63&&(receiver.ordinal==26||
        (fullPitch&&(receiver.ordinal==20||receiver.ordinal==25||receiver.ordinal==21||receiver.ordinal==31)))) {
      constexpr std::array<int,9> edges{{0,1,0xffff,0x10000,0x7effff,0x7f0000,0x7f0001,0x7ffffe,0x7fffff}};
      q=edges[(n/64+turn+receiver.ordinal)%edges.size()];
     }
     if(receiverOwner.receive(receiver.ordinal,q,*receiverMetadata,part,ownerGlobals,owners)!=pr::Status::applied)return 2;
     wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
     wr(Reg_R1,partBase);wr(Reg_R4,target);dsp.writeReg(Reg_A,TReg56(std::uint64_t(q)<<24));wr(Reg_Y0,unsigned(q));
     put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,int(receiver.callback));dsp.setPC(0x20000);unsigned receiverSteps=0;
     while(dsp.getPC().var!=0x20002&&receiverSteps++<20000)dsp.execInterpreter();if(dsp.getPC().var!=0x20002)return 2;
    }
    for(unsigned i=0;i<part.x.size();++i)for(unsigned a=0;a<2;++a) {
     ++words;if(get(a?MemArea_Y:MemArea_X,(a?target:partBase)-0x40+i)!=(a?part.y[i]:part.x[i])){std::cerr<<"receiver continuation part "<<n<<' '<<turn<<' '<<a<<' '<<i<<'\n';return 1;}
    }
    ++words;if(get(MemArea_X,0x55fe4)!=ownerGlobals.revision55FE4)return 1;
    ++words;if(get(MemArea_Y,0x4847a)!=ownerGlobals.interpolationY4847A)return 1;
   }
   if(matrixPrimary) {
    namespace mw=virion::ti2::matrix_words;namespace mp=virion::ti2::matrix_primary;
    mp::Physical rows;rows.count=55;rows.interpolationY4847A=get(MemArea_Y,0x4847a);
    for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j){rows.rows[i].x[j]=get(MemArea_X,0x50+0x32*i+j);rows.rows[i].y[j]=get(MemArea_Y,0x50+0x32*i+j);}
    rows.rows[n%55]=physical;mp::Receiver receiver;
    if(!receiver.initialize(*primaryReceiverResources,*receiverMetadata,rows))return 2;
    mw::Inputs controls{physical.x[0x2f],physical.y[0x2f],physical.x[0x2e],{}};
    controls.negativeNoteWaveX48390.emplace();for(unsigned i=0;i<16;++i)(*controls.negativeNoteWaveX48390)[i]=get(MemArea_X,0x48390+i);
    matrixGlobals.revision55FE4=get(MemArea_X,0x55fe4);
    for(unsigned i=0;i<59;++i)put(MemArea_X,matrixExpandedBase+i,matrixExpanded.cells[i]);
    put(MemArea_X,2,int(base));put(MemArea_Y,2,int(matrixExpandedBase));put(MemArea_X,0,int(partBase));put(MemArea_Y,0,int(target));
    for(auto pair:{std::pair<unsigned,int>{0x55fe4,matrixGlobals.revision55FE4},{0x481a9,matrixGlobals.activeSource481A9},{0xb4f,matrixGlobals.oldSourceXB4F},{5,matrixGlobals.inputX5},{4,matrixGlobals.savedPartX4}})put(MemArea_X,pair.first,pair.second);
    put(MemArea_Y,5,matrixGlobals.maskedY5);put(MemArea_Y,4,matrixGlobals.savedPartY4);
    for(unsigned i=0;i<20;++i)put(MemArea_X,0x481ab+i,matrixGlobals.notificationMarks[i]);
    for(unsigned i=0;i<16;++i)put(MemArea_X,0x48490+i,matrixResources->noteWave[i]);
    if(mw::service(part,matrixExpanded,matrixGlobals,source.words,controls,*matrixResources,receiver)!=mw::Status::applied)return 2;
    for(unsigned entry:{0xc79u,0x37bu}) {
     wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
     wr(Reg_R1,partBase);wr(Reg_R4,target);wr(Reg_R0,base);
     put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,int(entry));dsp.setPC(0x20000);unsigned count=0;
     while(dsp.getPC().var!=0x20002&&count++<40000)dsp.execInterpreter();if(dsp.getPC().var!=0x20002)return 2;
    }
    physical=receiver.physical().rows[n%55];
    for(unsigned i=0;i<part.x.size();++i)for(unsigned a=0;a<2;++a) {
     ++words;if(get(a?MemArea_Y:MemArea_X,(a?target:partBase)-0x40+i)!=(a?part.y[i]:part.x[i])){std::cerr<<"matrix continuation part n="<<n<<" turn="<<turn<<" area="<<a<<" offset="<<int(i)-0x40<<'\n';return 1;}
    }
    for(unsigned i=0;i<59;++i){++words;if(get(MemArea_X,matrixExpandedBase+i)!=matrixExpanded.cells[i])return 1;}
    for(unsigned i=0;i<7;++i){++words;if(get(MemArea_Y,7+i)!=source.words[i])return 1;}
    ++words;if(get(MemArea_X,0x55fe4)!=matrixGlobals.revision55FE4)return 1;
    ++words;if(get(MemArea_Y,0x4847a)!=receiver.physical().interpolationY4847A)return 1;
   }
   wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_M6,input.frames55FD9-1);wr(Reg_N6,2);wr(Reg_R6,0xc00);wr(Reg_R0,base);wr(Reg_R1,partBase);wr(Reg_R4,target);
   dsp.setPC(0x72f);unsigned steps=0;while(dsp.getPC().var!=0x430&&steps++<10000)dsp.execInterpreter();
   if(dsp.getPC().var!=0x430){std::cerr<<"prefix execution "<<n<<' '<<turn<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 2;}
   f::Result result;const auto status=f::prepare(part,source,physical,cache,globals,scratch,input,result);
   if(status!=f::Status::applied){std::cerr<<"native status "<<int(status)<<' '<<n<<' '<<turn<<" coarse="<<px(-4)<<","<<px(-3)<<" key="<<py(-4)<<","<<py(-3)<<" fine="<<py(-0xa)<<" originalPitch="<<get(MemArea_Y,0x46a45)<<","<<get(MemArea_Y,0x46a46)<<'\n';return 1;}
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
   wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));dsp.setPC(0x1f00);steps=0;while(dsp.getPC().var!=0x1f02&&steps++<100000)dsp.execInterpreter();if(dsp.getPC().var!=0x1f02)return 2;
   std::array<int,512> output{};p::Result vectorResult;
   const auto vstatus=p::process(*resources,p::Physical::row(physical.x,physical.y),cache,globals,result.visit,output,vectorResult);
   if(vstatus!=p::Status::applied){std::cerr<<"vector native status="<<int(vstatus)<<" n="<<n<<" turn="<<turn<<" pitch="<<globals.y46A45[0]<<","<<globals.y46A45[1]<<" waves="<<cache.x[4]<<","<<cache.y[3]<<'\n';return 1;}
   for(unsigned i=0;i<input.frames55FD9;++i)if(!check(MemArea_Y,0xc00+i,output[i]))return 1;
   for(unsigned i=0;i<50;++i)if(!check(MemArea_X,base+i,physical.x[i])||!check(MemArea_Y,base+i,physical.y[i]))return 1;
   for(unsigned i=0;i<12;++i)if(!check(MemArea_X,0xb1c+i,cache.x[i])||!check(MemArea_Y,0xb1c+i,cache.y[i]))return 1;
   for(unsigned i=0;i<28;++i)if(!check(MemArea_Y,0x46a45+i,globals.y46A45[i]))return 1;
   if(!check(MemArea_Y,0xe,globals.sourceSelectorE))return 1;
   if(receiverMetadata&&std::any_of(output.begin(),output.begin()+input.frames55FD9,[](auto v){return v!=0;}))++receiverActive;
   ++vectors;
  }
 }
 if(receiverMetadata){if(!receiverActive)return 1;std::cout<<"receiver_nonzero_vectors="<<receiverActive<<" ";}
 std::cout<<(matrixPrimary?"matrix_primary=1 ":"")<<(coupledPitch?"coupled_pitch=1 ":"")<<(highPitch?"high_pitch=1 ":"")<<(receiverMetadata?"receiver_chain=1 ":"")<<"PASS original primary saw/pulse prefixes and continued source vectors="<<vectors<<" compared_words="<<words<<" max_error=0\n";
}

#include "virion/ti2_primary_word_ingress.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace p=virion::ti2::primary_word;
static int sw(unsigned v){return int(dsp_lab::sign_extend(v&0xffffffu,24));}
int main(int argc,char** argv){
 if(argc!=2&&argc!=3)return 2;
 const bool noiseFm=argc==3&&std::string(argv[2])=="--noise-fm";if(argc==3&&!noiseFm)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,bits;
 while(seed>>std::hex>>area>>at>>bits)memory.set(EMemArea(area),at,bits);
 if(!seed.eof()||memory.get(MemArea_P,0x430)!=0x5ef000||memory.get(MemArea_P,0x4f84d)!=0x64f400)return 2;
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
 std::mt19937 random(520053);unsigned vectors=0,words=0,silent=0,crossings=0;
 const auto word=[&](){return sw(random());};
 for(unsigned cohort=0;cohort<2;++cohort){random.seed(520053);
 for(unsigned n=0;n<2048;++n){
  const unsigned exponent=6+(n/64)%4,frames=1u<<exponent,physical=0x50+(n%55)*0x32;
  std::array<int,50> x{},y{};for(auto& v:x)v=word();for(auto& v:y)v=word();y[0x17]=int(random()%0x800000);
  p::Cache cache;for(auto& v:cache.x)v=word();for(auto& v:cache.y)v=word();
  const unsigned wave=n%64;cache.x[4]=tables.classic[wave].center+0x400820;cache.y[3]=tables.classic[wave].scale;
  p::Globals globals;globals.priorYB1B=word();globals.sourceSelectorE=word();
  globals.y46A45[0]=int(0x20000+random()%0x80000);globals.y46A45[1]=int(0x20000+(unsigned(globals.y46A45[0])*13)%0x80000); // explicit admitted lookup-pitch context
  globals.y46A45[2]=word();globals.y46A45[3]=sw(unsigned(-std::int64_t(globals.y46A45[2])));globals.y46A45[4]=word();globals.y46A45[0x46a53 - 0x46a45]=word();
  globals.y46A45[0x46a5f - 0x46a45]=int(n%64)*0x10000;
  globals.y46A45[0x46a50 - 0x46a45]=n%2?0x54a:0x559;globals.y46A45[0x46a51 - 0x46a45]=n%2?0x584:0x564;
  globals.y46A45[0x46a5c - 0x46a45]=64;globals.y46A45[0x46a5d - 0x46a45]=1;
  globals.y46A45[0x46a52 - 0x46a45]=1;globals.y46A45[0x46a4d - 0x46a45]=(n/3)%2?1:0;globals.y46A45[0x46a57 - 0x46a45]=word();
  globals.y46A45[0x46a4b - 0x46a45]=int(random()%0x800000);
  globals.y46A45[0x46a54 - 0x46a45]=word();
  globals.y46A45[0x46a60 - 0x46a45]=word();
  cache.x[7]=tables.classic[(wave*7)%64].center+0x400820;cache.y[6]=tables.classic[(wave*7)%64].scale;
  p::Visit visit{frames,exponent,0xc00,1,virion::ti2::quality_owner::OscillatorCode::ordinary};
  visit.couplingMode=noiseFm?0x6bc:n%3==0?0x685:n%3==1?0x6a0:0x6aa;
  visit.ringModulation=n%5==0;globals.xB1A=visit.ringModulation?word():0;globals.xB1B=word();globals.yB1A=word();
  visit.partTargetYD=n%3==0?0:n%3==1?-1:1;
  // Complete original vectors retain all phase/filter/cache histories. New
  // globals are explicit producer inputs, not fitted controls or normalized gains.
  for(unsigned turn=0;turn<4;++turn){
   std::array<int,512> sharedNoise{};p::NoiseInput noise{&sharedNoise};
   if(noiseFm)for(unsigned i=0;i<frames;++i){sharedNoise[i]=word();put(MemArea_X,0x4c000+i,sharedNoise[i]);}
   if(cohort&&turn==0)globals.y46A45[0x46a4f - 0x46a45]=n%2?1:-1;
   if(cohort&&turn==3&&n%7==0)globals.y46A45[0x46a4f - 0x46a45]=-1;
   if(turn==2&&n%4==0){y[0x23]=0;cache.x[3]=0;globals.y46A45[0x46a53 - 0x46a45]=n%2?1:-1;}
   for(unsigned i=0;i<50;++i){put(MemArea_X,physical+i,x[i]);put(MemArea_Y,physical+i,y[i]);}
   for(unsigned i=0;i<12;++i){put(MemArea_X,0xb1c+i,cache.x[i]);put(MemArea_Y,0xb1c+i,cache.y[i]);}
   for(unsigned i=0;i<28;++i)put(MemArea_Y,0x46a45+i,globals.y46A45[i]);
   put(MemArea_X,0xb1a,globals.xB1A);put(MemArea_X,0xb1b,globals.xB1B);put(MemArea_Y,0xb1a,globals.yB1A);put(MemArea_Y,0xb1b,globals.priorYB1B);put(MemArea_Y,0xe,globals.sourceSelectorE);
   put(MemArea_Y,0x55fd9,int(frames));put(MemArea_Y,0x55fda,int(exponent));put(MemArea_Y,0x16,1);put(MemArea_X,2,int(physical));
   for(unsigned i=0;i<frames;++i)put(MemArea_Y,0xc00+i,1234567);
   put(MemArea_P,0x1f00,0x0bf080);put(MemArea_P,0x1f01,0x430);put(MemArea_P,0x1f02,0);
   wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   wr(Reg_M6,frames-1);wr(Reg_N6,2);wr(Reg_N0,0x17);wr(Reg_R0,physical);wr(Reg_R6,0xc00);
   // Actual P88C reads Y(R4+$D), then dispatches all three source-mix
   // patch families before P430. Do not assume the captured ADD profile.
   wr(Reg_R4,0x70000);put(MemArea_Y,0x7000d,visit.partTargetYD);dsp.setPC(0x88c);
   unsigned prepareSteps=0;while(dsp.getPC().var!=0x891&&prepareSteps++<1000)dsp.execInterpreter();
   if(dsp.getPC().var!=0x891)return 2;
   wr(Reg_R0,physical);wr(Reg_N0,0x17);
   put(MemArea_P,0x1f10,0x0bf080);put(MemArea_P,0x1f11,visit.couplingMode);put(MemArea_P,0x1f12,0);
   dsp.writeReg(Reg_A,TReg56(std::uint64_t(unsigned(globals.y46A45[0x46a4b - 0x46a45])&0xffffffu)<<24));dsp.writeReg(Reg_B,TReg56(std::uint64_t(unsigned(globals.y46A45[0x46a4d - 0x46a45])&0xffffffu)<<24));
   dsp.setPC(0x1f10);unsigned modeSteps=0;while(dsp.getPC().var!=0x1f12&&modeSteps++<1000)dsp.execInterpreter();
   if(dsp.getPC().var!=0x1f12)return 2;
   if(noiseFm) {
    auto& amount=globals.y46A45[0x46a4b-0x46a45];
    amount=int(virion::ti2::classic_detail::word((virion::ti2::classic_detail::I(amount)*virion::ti2::classic_detail::Q)>>1));
    globals.y46A45[0x46a4c-0x46a45]=0x4b400;
   }
   put(MemArea_P,0x1f20,0x0bf080);put(MemArea_P,0x1f21,visit.ringModulation?0x707:0x70c);put(MemArea_P,0x1f22,0);dsp.setPC(0x1f20);unsigned ringSteps=0;while(dsp.getPC().var!=0x1f22&&ringSteps++<1000)dsp.execInterpreter();if(dsp.getPC().var!=0x1f22)return 2;
   dsp.setPC(0x1f00);unsigned steps=0;while(dsp.getPC().var!=0x1f02&&steps++<100000)dsp.execInterpreter();
   if(dsp.getPC().var!=0x1f02){std::cerr<<"original execution "<<n<<' '<<turn<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 2;}
   std::array<int,512> output{};p::Result result;
   const auto status=p::process(*resources,p::Physical::row(x,y),cache,globals,visit,output,result,noiseFm?&noise:nullptr);
   if(status!=p::Status::applied){std::cerr<<"native status "<<int(status)<<" vector "<<n<<' '<<turn<<'\n';return 1;}
   for(unsigned i=0;i<frames;++i){if(output[i]!=get(MemArea_Y,0xc00+i)){std::cerr<<"output "<<n<<' '<<turn<<' '<<i<<" got="<<output[i]<<" original="<<get(MemArea_Y,0xc00+i)<<'\n';return 1;}++words;}
   for(unsigned i=0;i<50;++i)for(auto a:{MemArea_X,MemArea_Y}){if((a==MemArea_X?x[i]:y[i])!=get(a,physical+i)){std::cerr<<"physical "<<n<<' '<<turn<<' '<<i<<' '<<int(a)<<" got="<<(a==MemArea_X?x[i]:y[i])<<" original="<<get(a,physical+i)<<'\n';return 1;}++words;}
   for(unsigned i=0;i<12;++i)for(auto a:{MemArea_X,MemArea_Y}){if((a==MemArea_X?cache.x[i]:cache.y[i])!=get(a,0xb1c+i)){std::cerr<<"cache "<<n<<' '<<turn<<' '<<i<<' '<<int(a)<<" got="<<(a==MemArea_X?cache.x[i]:cache.y[i])<<" original="<<get(a,0xb1c+i)<<'\n';return 1;}++words;}
   for(unsigned i=0;i<28;++i){if(globals.y46A45[i]!=get(MemArea_Y,0x46a45+i)){std::cerr<<"global "<<n<<' '<<turn<<' '<<i<<" native="<<globals.y46A45[i]<<" original="<<get(MemArea_Y,0x46a45+i)<<'\n';return 1;}++words;}
   if(globals.sourceSelectorE!=get(MemArea_Y,0xe))return 1;
   const auto armed=memory.get(MemArea_P,globals.y46A45[0x46a50 - 0x46a45]==0x54a?0x478:0x4c3)!=0;
   if(globals.firstDeferredArmed!=armed){std::cerr<<"deferred "<<n<<' '<<turn<<'\n';return 1;}
   ++vectors;silent+=result.silentGate;crossings+=result.crossings;
  }
 }
 }
 std::cout<<"PASS original coupled primary vectors="<<vectors<<" words="<<words<<" silent="<<silent<<" crossings="<<crossings<<" max_error=0\n";
}

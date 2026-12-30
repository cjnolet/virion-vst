#include "virion/ti2_filter_routing_words.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace route=virion::ti2::filter_routing;
int main(int argc,char**argv){
 if(argc!=4&&argc!=5)return 2;
 const bool large=argc==5&&std::string(argv[4])=="--large-vectors";
 if(argc==5&&!large)return 2;
 const unsigned maximum=large?512:128;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto load=[&](const char* p,unsigned a){std::ifstream f(p);unsigned w;while(f>>std::hex>>w)memory.set(MemArea_P,a++,w);return f.eof();};
 if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
 const auto put=[&](EMemArea a,unsigned p,int v){memory.set(a,p,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea a,unsigned p){auto v=memory.get(a,p);return v&0x800000?int(v)-0x1000000:int(v);};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 std::mt19937 rng(300057);const auto word=[&](){return int(rng()&0xffffff)-8388608;};
 unsigned checked=0;
 const std::array<int,8> edge{{-8388608,-8388607,-4194304,-1,0,1,4194304,8388607}};
 for(unsigned test=0;test<16384;++test){
  const auto routing=route::Route(test%4);const unsigned frames=4+2*((test/4)%((maximum-2)/2));
  const unsigned sourceBase=0xc00+((frames&(frames-1))?0:((test/256)%(maximum/frames))*frames);
  int control=word();if(test%7==0)control=0;if(test%11==0)control=0x7fffff;if(test%13==0)control=-8388608;
  route::Coefficients c{word(),word(),word(),word(),word()};
  route::State s{word(),word(),word(),word()};
  std::array<int,512>x{},y{};for(unsigned i=0;i<maximum;++i)x[i]=word();for(unsigned i=0;i<maximum;++i)y[i]=word();
  if(test<512){c.b0=edge[test%8];c.b1=edge[(test/8)%8];c.f1=edge[(test/64)%8];x.fill(edge[(test/4)%8]);y.fill(edge[(test/16)%8]);}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x100);wr(Reg_R6,sourceBase);wr(Reg_M6,frames-1);wr(Reg_N6,2);
  put(MemArea_Y,0x4856c,frames);put(MemArea_Y,0x4856e,frames/2);put(MemArea_Y,0x46ace,control);
  put(MemArea_Y,0x46acf,0x120); // A4B copies scratch histories back here.
  for(unsigned i=0;i<5;++i){const int v=std::array<int,5>{{c.b0,c.b1,c.b2,c.f1,c.f2}}[i];put(MemArea_X,0xb30+i,v);put(MemArea_Y,0xb30+i,v);}
  const auto init=std::array<int,4>{{s.input1,s.input2,s.output1,s.output2}};
  for(unsigned i=0;i<4;++i)put(MemArea_X,0x100+i,init[i]);
  for(unsigned i=0;i<frames;++i){put(MemArea_X,sourceBase+i,x[i]);put(MemArea_Y,sourceBase+i,y[i]);}

  unsigned pc=routing==route::Route::parallel4?0xb2b:routing==route::Route::split?0x5021d:0xaf1;
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,pc);
  if(!route::processSecond(routing,control,c,s,x.data(),y.data(),frames))return 2;
  dsp.setPC(0x1ef0);unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<(large?100000u:20000u))dsp.execInterpreter();
  if(dsp.getPC().var!=0x1ef2){std::cerr<<"timeout "<<test<<'\n';return 3;}
  const auto check=[&](const char*stage,int actual,int wanted){++checked;if(actual==wanted)return true;std::cerr<<"FAIL test="<<test<<" route="<<int(routing)<<" control="<<control<<" stage="<<stage<<" actual="<<actual<<" expected="<<wanted<<'\n';return false;};
  for(unsigned i=0;i<frames;++i)if(!check("X",get(MemArea_X,sourceBase+i),x[i])||!check("Y",get(MemArea_Y,sourceBase+i),y[i]))return 1;
  const auto final=std::array<int,4>{{s.input1,s.input2,s.output1,s.output2}};
  for(unsigned i=0;i<4;++i)if(!check("history",get(MemArea_X,0x100+i),final[i]))return 1;
 }
 std::array<route::State,4> transitionStates{};
 for(unsigned test=0;test<8192;++test){
  const auto routing=route::Route(test%4);const unsigned frames=4+2*((test/4)%((maximum-2)/2));
  const unsigned sourceBase=0xc00+((frames&(frames-1))?0:((test/256)%(maximum/frames))*frames);
  route::Coefficients c{word(),word(),word(),word(),word()};route::FirstState s;
  for(auto&v:s.y)v=word();const int gain=word();
  std::array<int,512>x{},y{};for(unsigned i=0;i<maximum;++i)x[i]=word();for(unsigned i=0;i<maximum;++i)y[i]=word();
  if(test<512){c.b0=edge[test%8];c.b1=edge[(test/8)%8];c.f1=edge[(test/64)%8];x.fill(edge[(test/4)%8]);y.fill(edge[(test/16)%8]);}
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x100);wr(Reg_R6,sourceBase);wr(Reg_M6,frames-1);wr(Reg_N6,2);
  put(MemArea_Y,0x4856c,frames);put(MemArea_Y,0x4856e,frames/2);put(MemArea_Y,0xe,gain);
  for(unsigned i=0;i<5;++i)put(MemArea_X,0xb30+i,std::array<int,5>{{c.b0,c.b1,c.b2,c.f1,c.f2}}[i]);
  for(unsigned i=0;i<6;++i)put(MemArea_Y,0x100+i,s.y[i]);
  for(unsigned i=0;i<frames;++i){put(MemArea_X,sourceBase+i,x[i]);put(MemArea_Y,sourceBase+i,y[i]);}
  unsigned pc=routing==route::Route::serial6?0xac5:routing==route::Route::split?0x50201:0xa92;
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,pc);
  if(!route::processFirst(routing,c,gain,s,x.data(),y.data(),frames))return 2;
  dsp.setPC(0x1ef0);unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<(large?100000u:20000u))dsp.execInterpreter();
  if(dsp.getPC().var!=0x1ef2)return 3;
  {TReg24 r,m;dsp.readReg(Reg_R6,r);dsp.readReg(Reg_M6,m);if(unsigned(r.var)!=sourceBase||unsigned(m.var)!=frames-1){std::cerr<<"source pointer restore FAIL test="<<test<<" route="<<int(routing)<<" R6="<<r.var<<" wanted="<<sourceBase<<'\n';return 7;}}
  for(unsigned i=0;i<frames;++i){checked+=2;if(get(MemArea_X,sourceBase+i)!=x[i]||get(MemArea_Y,sourceBase+i)!=y[i]){
   std::cerr<<"F1 FAIL test="<<test<<" route="<<int(routing)<<" frame="<<i<<" actual="<<get(MemArea_X,sourceBase+i)<<" expected="<<x[i]<<'\n';return 1;}}
  for(unsigned i=0;i<6;++i){++checked;if(get(MemArea_Y,0x100+i)!=s.y[i]){std::cerr<<"F1 history FAIL test="<<test<<" route="<<int(routing)<<" cell="<<i<<'\n';return 1;}}
  // Continue original F1 vectors through the selected original F2 callback.
  // Histories persist while Balance crosses every branch and the skip threshold.
  auto& h=transitionStates[test%4];if(test%19==0)h={word(),word(),word(),word()};
  const std::array<int,12> controls{{-8388608,-8388607,-1,0,1,0x7fefff,0x7ff000,0x7ff001,0x7fffff,word(),word(),word()}};
  const int control=controls[(test/4)%controls.size()];
  route::Coefficients c2{word(),word(),word(),word(),word()};
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x200);wr(Reg_R6,sourceBase);wr(Reg_M6,frames-1);wr(Reg_N6,2);
  put(MemArea_Y,0x46ace,control);put(MemArea_Y,0x46acf,0x120);
  const auto h0=std::array<int,4>{{h.input1,h.input2,h.output1,h.output2}};
  for(unsigned i=0;i<4;++i)put(MemArea_X,0x200+i,h0[i]);
  for(unsigned i=0;i<5;++i){const auto v=std::array<int,5>{{c2.b0,c2.b1,c2.b2,c2.f1,c2.f2}}[i];put(MemArea_X,0xb30+i,v);put(MemArea_Y,0xb30+i,v);}
  pc=routing==route::Route::parallel4?0xb2b:routing==route::Route::split?0x5021d:0xaf1;
  memory.set(MemArea_P,0x1ef1,pc);
  if(!route::processSecond(routing,control,c2,h,x.data(),y.data(),frames))return 2;
  dsp.setPC(0x1ef0);steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<(large?100000u:20000u))dsp.execInterpreter();
  if(dsp.getPC().var!=0x1ef2)return 3;
  {TReg24 r,m;dsp.readReg(Reg_R6,r);dsp.readReg(Reg_M6,m);if(unsigned(r.var)!=sourceBase||unsigned(m.var)!=frames-1){std::cerr<<"source pointer restore FAIL test="<<test<<" route="<<int(routing)<<" R6="<<r.var<<" wanted="<<sourceBase<<'\n';return 7;}}
  for(unsigned i=0;i<frames;++i){checked+=2;if(get(MemArea_X,sourceBase+i)!=x[i]||get(MemArea_Y,sourceBase+i)!=y[i]){
   std::cerr<<"chain FAIL test="<<test<<" route="<<int(routing)<<" frame="<<i<<'\n';return 1;}}
  const auto h1=std::array<int,4>{{h.input1,h.input2,h.output1,h.output2}};
  for(unsigned i=0;i<4;++i){++checked;if(get(MemArea_X,0x200+i)!=h1[i]){std::cerr<<"transition history FAIL test="<<test<<'\n';return 1;}}

 }
 std::ifstream resources(argv[3]);virion::ti2::FilterTables tables;
 for(auto&v:tables.balanceCurve)if(!(resources>>v))return 2;
 for(unsigned i=0;i<9;++i)put(MemArea_Y,0x48486+i,tables.balanceCurve[i]);
 for(unsigned mode=0;mode<3;++mode){
  route::Profile profile;for(unsigned i=0;i<3;++i)if(!(resources>>profile.x[i]>>profile.y[i]))return 2;
  for(unsigned i=0;i<3;++i){put(MemArea_X,0xb40+i,profile.x[i]);put(MemArea_Y,0xb40+i,profile.y[i]);}
  for(unsigned test=0;test<8320;++test){
   const unsigned raw=test<128?test<<16:unsigned(rng())%0x7f0001;
   wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
   dsp.writeReg(Reg_A,TReg56(std::uint64_t(raw)<<24));dsp.setPC(0x1c7);
   unsigned steps=0;while(dsp.getPC().var!=0x1b3&&steps++<100)dsp.execInterpreter();
   TReg24 a;dsp.readReg(Reg_A1,a);
   const auto balance=virion::ti2::filterBalanceCoordinate(tables,int(raw));
   if(dsp.getPC().var!=0x1b3||a.var!=(unsigned(balance)&0xffffff))return 5;
   wr(Reg_SR,0);wr(Reg_R1,0x74000);wr(Reg_R5,0xb40);put(MemArea_X,0x7401e,balance);put(MemArea_Y,0xe,0);
   dsp.setPC(0x9c3);steps=0;while(dsp.getPC().var!=0x9cf&&steps++<50)dsp.execInterpreter();
   TReg24 b;dsp.readReg(Reg_Y0,b);const auto expected=route::rawMixControls(tables,profile,int(raw));
   if(dsp.getPC().var!=0x9cf||get(MemArea_Y,0x46ace)!=expected.source||b.var!=(unsigned(expected.coefficient)&0xffffff)){
    std::cerr<<"profile FAIL mode="<<mode<<" raw="<<raw<<'\n';return 6;}
   checked+=3;
  }
 }
 std::cout<<"PASS vectors=32768 control_cases=24960 words="<<checked<<" max_word_error=0 seed=300057\n";
}

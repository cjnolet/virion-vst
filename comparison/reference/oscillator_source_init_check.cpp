#include "virion/ti2_oscillator_source_init.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace oi=virion::ti2::oscillator_init;
namespace qo=virion::ti2::quality_owner;
using Word=oi::Word;
struct PhysicalWord {unsigned offset;Word oi::Physical::* member;};
constexpr PhysicalWord xp[]={{0x17,&oi::Physical::x17},{0x19,&oi::Physical::x19},{0x1a,&oi::Physical::x1A},{0x1d,&oi::Physical::x1D},{0x1e,&oi::Physical::x1E},{0x27,&oi::Physical::x27},{0x28,&oi::Physical::x28},{0x29,&oi::Physical::x29}};
constexpr PhysicalWord yp[]={{0x18,&oi::Physical::y18},{0x19,&oi::Physical::y19},{0x1e,&oi::Physical::y1E},{0x20,&oi::Physical::y20},{0x23,&oi::Physical::y23},{0x26,&oi::Physical::y26},{0x27,&oi::Physical::y27},{0x28,&oi::Physical::y28},{0x29,&oi::Physical::y29},{0x2c,&oi::Physical::y2C},{0x2e,&oi::Physical::y2E}};
struct SharedWord {unsigned offset;Word qo::Physical::* member;EMemArea area;};
constexpr SharedWord qs[]={{0x26,&qo::Physical::x26,MemArea_X},{0x18,&qo::Physical::x18,MemArea_X},{0x15,&qo::Physical::x15,MemArea_X},{0x15,&qo::Physical::y15,MemArea_Y},{0x16,&qo::Physical::x16,MemArea_X},{0x16,&qo::Physical::y16,MemArea_Y},{0x23,&qo::Physical::x23,MemArea_X}};
int main(int argc,char** argv) {
 if(argc!=4)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto put=[&](EMemArea area,unsigned at,std::int64_t v){memory.set(area,at,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned at){return Word(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned v;while(f>>std::hex>>v)put(MemArea_P,at++,v);return f.eof();};
 oi::Tables tables;std::ifstream tf(argv[3]);
 if(!load(argv[1],0)||!load(argv[2],0x4f000)||!oi::loadTables(tf,tables))return 2;
 for(unsigned i=0;i<oi::Tables::count;++i)if(tables.present[i])put(MemArea_Y,oi::Tables::first+i,tables.values[i]);
 constexpr unsigned physical=0x50,peer=0x82,expanded=0x45c80,peerExpanded=0x45cbb,part=0x72000,partY=part+0x169;
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,partY);put(MemArea_X,2,physical);put(MemArea_Y,2,expanded);
  put(MemArea_X,physical+0x2b,expanded);put(MemArea_X,peer+0x2b,peerExpanded);put(MemArea_X,physical+0x30,peer);};
 const auto run=[&](unsigned entry){put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);
  unsigned steps=0;while(dsp.getPC().var!=0x20002&&steps++<4000)dsp.execInterpreter();
  if(dsp.getPC().var!=0x20002){std::cerr<<"pc "<<std::hex<<dsp.getPC().var<<'\n';return false;}return true;};
 const auto installVoice=[&](unsigned at,unsigned ex,const qo::Physical& q,const oi::Physical& p,const oi::Expanded& e){
  for(auto m:qs)put(m.area,at+m.offset,q.*m.member);
  for(auto m:xp)put(MemArea_X,at+m.offset,p.*m.member);
  for(auto m:yp)put(MemArea_Y,at+m.offset,p.*m.member);
  for(unsigned i=0;i<oi::Expanded::wordCount;++i)put(MemArea_X,ex+i,e.at(i));
 };
 unsigned compared=0;
 const auto equalVoice=[&](unsigned at,unsigned ex,const qo::Physical& q,const oi::Physical& p,const oi::Expanded& e){
  for(auto m:qs){++compared;if(get(m.area,at+m.offset)!=q.*m.member){std::cerr<<"shared "<<std::hex<<at<<'+'<<m.offset<<" got="<<get(m.area,at+m.offset)<<" expected="<<q.*m.member<<'\n';return false;}}
  for(auto m:xp){++compared;if(get(MemArea_X,at+m.offset)!=p.*m.member){std::cerr<<"X "<<std::hex<<at<<'+'<<m.offset<<" got="<<get(MemArea_X,at+m.offset)<<" expected="<<p.*m.member<<'\n';return false;}}
  for(auto m:yp){++compared;if(get(MemArea_Y,at+m.offset)!=p.*m.member){std::cerr<<"Y "<<std::hex<<at<<'+'<<m.offset<<" got="<<get(MemArea_Y,at+m.offset)<<" expected="<<p.*m.member<<'\n';return false;}}
  for(unsigned i=0;i<oi::Expanded::wordCount;++i){compared+=2;if(get(MemArea_X,ex+i)!=e.at(i)||get(MemArea_Y,ex+i)!=e.at(i)){std::cerr<<"expanded alias "<<std::hex<<ex<<'+'<<i<<" got="<<get(MemArea_X,ex+i)<<" expected="<<e.at(i)<<'\n';return false;}}
  return true;
 };
 const auto installInputs=[&](const oi::Inputs& in){
  put(MemArea_X,part+0x111,in.partX111);put(MemArea_X,part+0xf,in.partXF);put(MemArea_X,part-0xb,in.partXMinusB);put(MemArea_X,part-8,in.partXMinus8);put(MemArea_X,part-0xa,in.partXMinusA);
  put(MemArea_Y,partY+0x118,in.partY118);put(MemArea_Y,partY+0xc,in.partYC);put(MemArea_Y,partY+0x12,in.partY12);
  put(MemArea_X,part,in.partX0);put(MemArea_X,part+1,in.partX1);put(MemArea_X,part+6,in.partX6);put(MemArea_X,part+0x12,in.partX12);put(MemArea_X,part-0x40,in.partXMinus40);
  put(MemArea_Y,partY,in.partY0);put(MemArea_Y,partY+1,in.partY1);put(MemArea_Y,partY+6,in.partY6);put(MemArea_X,part+0x20,in.partX20);
  put(MemArea_X,0x484b7,in.rateX484B7);put(MemArea_X,0x48159,in.globalX48159);put(MemArea_X,0x4815d,in.globalX4815D);put(MemArea_X,0x48161,in.globalX48161);put(MemArea_X,0x48165,in.globalX48165);
  put(MemArea_X,0x49238,in.triggerX49238);put(MemArea_X,0x49239,in.previousX49239);put(MemArea_Y,physical+0x30,in.sharedY30);wr(Reg_Y1,unsigned(in.registerY1));
 };
 std::mt19937 rng(420042);const auto random=[&](){return Word(rng()&0xffffff)-8388608;};
 const auto seedVoice=[&](qo::Physical& q,oi::Physical& p,oi::Expanded& e){for(auto m:qs)q.*m.member=random();for(auto m:xp)p.*m.member=random();for(auto m:yp)p.*m.member=random();for(auto& cell:e.cells)cell=random();};
 constexpr std::array<Word,8> rails{{-8388608,-8388607,-1,0,1,8388606,8388607,0x400000}};
 unsigned pitchCount=0,noiseCount=0;
 for(unsigned test=0;test<32768;++test) {
  oi::Inputs in;in.partX111=Word(test%4)*65536;in.partXF=test%3?random():0;in.partXMinusB=random();in.partXMinus8=random();in.partXMinusA=random();
  in.partY118=test%4?random():0;in.partYC=random();in.partY12=random();
  in.partX0=random();in.partX1=random();in.partX6=random();in.partX12=random();in.partXMinus40=random();in.partY0=random();in.partY1=random();in.partY6=random();
  in.rateX484B7=random();in.globalX48159=random();in.globalX4815D=random();in.globalX48161=test%2?0:random();in.globalX48165=random();
  in.registerY1=Word(rng()&0x7fffff);in.triggerX49238=Word(int(test%3)-1)*65536;in.previousX49239=test%4?-0x20000:random();in.sharedY30=Word(int(test%3)-1)*65536;
  in.partX20=test%5?0xaf1:0x50201;
  qo::Physical q,pq;oi::Physical p,pp;oi::Expanded e,pe;seedVoice(q,p,e);seedVoice(pq,pp,pe);e.at(0x32)=physical;pe.at(0x32)=peer;
  oi::PartState ps{random()};oi::Global g{test%7?random():Word(test%3)};
  if(test<256){in.partXF=rails[(test/4)%8];in.registerY1=rails[(test/32)%8];in.partXMinus8=rails[(test/8)%8];q.x26=rails[(test/16)%8];p.y2E=rails[(test/2)%8];}

  for(unsigned i=0;i<oi::Tables::count;++i)if(tables.present[i])put(MemArea_Y,oi::Tables::first+i,tables.values[i]);
  reset();installInputs(in);installVoice(physical,expanded,q,p,e);installVoice(peer,peerExpanded,pq,pp,pe);
  put(MemArea_Y,partY-0xb,ps.yMinusB);
  const auto result=oi::initializePitch({&q,&p,&e},ps,in,tables,{&pq,&pp,&pe});
  if(result!=oi::Status::applied){std::cerr<<"native pitch rejected "<<test<<' '<<int(result)<<'\n';return 3;}
  if(!run(0x4fb02)||!equalVoice(physical,expanded,q,p,e)||!equalVoice(peer,peerExpanded,pq,pp,pe)||get(MemArea_Y,partY-0xb)!=ps.yMinusB){std::cerr<<"pitch mismatch test "<<std::dec<<test<<" note="<<in.registerY1<<" key="<<in.partXMinus8<<" scale="<<in.globalX4815D<<'\n';
   wr(Reg_R1,part);wr(Reg_R4,partY);wr(Reg_Y1,unsigned(in.registerY1));dsp.setPC(0x4fb46);unsigned debug=0;
   while(dsp.getPC().var!=0x4fb50&&debug++<100)dsp.execInterpreter();
   TReg24 a1,a0;dsp.readReg(Reg_A1,a1);dsp.readReg(Reg_A0,a0);
   const auto c=std::int64_t(0x46aa2)*oi::unit+oi::rt::detail::floorShiftI64<18>(2*std::int64_t(0x2aaaaa)*(2*std::int64_t(in.registerY1)+in.partXMinus8));
   const auto expected=tables.lookup(c);std::cerr<<"lookup high="<<std::hex<<a1.var<<" low="<<a0.var<<" expected="<<(expected?*expected:0)<<" coordinate="<<c<<'\n';return 1;}++pitchCount;
  // Continue actual source initialization order from pitch into expanded noise.
  wr(Reg_R0,expanded);put(MemArea_Y,0x46ac1,g.y46AC1);wr(Reg_Y1,unsigned(in.registerY1));
  if(oi::initializeNoise(e,g,in,tables)!=oi::Status::applied){std::cerr<<"noise rejected "<<test<<'\n';return 3;}
  if(!run(0x4fd85)||!equalVoice(physical,expanded,q,p,e)||get(MemArea_Y,0x46ac1)!=g.y46AC1){std::cerr<<"noise mismatch test "<<std::dec<<test<<'\n';return 1;}++noiseCount;
 }
 unsigned chained=0;
 for(unsigned scenario=0;scenario<128;++scenario) {
  qo::Physical q,pq;oi::Physical p,pp;oi::Expanded e,pe;seedVoice(q,p,e);seedVoice(pq,pp,pe);e.at(0x32)=physical;pe.at(0x32)=peer;
  oi::PartState ps{random()};oi::Global g{Word(scenario%4)};auto live=tables;
  for(unsigned step=0;step<32;++step) {
   oi::Inputs in;in.registerY1=Word((24+step*3)*65536+int(scenario));in.partXMinus8=Word(int(scenario%9)-4)*65536;
   in.partXMinusB=random();in.partXF=step%4?0:Word(scenario%128)*65536;
   in.partY118=step%3?0:0x10000;in.previousX49239=step%2?-0x20000:0;
   in.triggerX49238=step%3==0?65536:step%3==1?0:-65536;in.sharedY30=step%2?65536:0;
   in.globalX48159=0x123456;in.globalX4815D=0x234567;in.globalX48161=1;in.globalX48165=0x345678;
   in.partY12=Word(scenario*65536);in.partYC=random();in.partX0=0x123456;in.partY0=0x234567;
   in.partX12=0x456789;in.partXMinus40=0x1abcde;in.partX20=0xaf1;
   live.values[0x46ac1-oi::Tables::first]=g.y46AC1;
   // Epoch synchronization is explicit: these are real live global words,
   // not immutable extrapolation beyond the table's authored curve span.
   live.values[0x46ac3-oi::Tables::first]=random();
   for(unsigned i=0;i<oi::Tables::count;++i)if(live.present[i])put(MemArea_Y,oi::Tables::first+i,live.values[i]);
   reset();installInputs(in);installVoice(physical,expanded,q,p,e);installVoice(peer,peerExpanded,pq,pp,pe);
   put(MemArea_Y,partY-0xb,ps.yMinusB);put(MemArea_Y,0x46ac1,g.y46AC1);
   if(oi::initializeSourceCells({&q,&p,&e},ps,g,in,live,{&pq,&pp,&pe})!=oi::Status::applied)return 3;
   if(!run(0x4fb02))return 2;wr(Reg_R0,expanded);wr(Reg_Y1,unsigned(in.registerY1));if(!run(0x4fd85))return 2;
   if(!equalVoice(physical,expanded,q,p,e)||!equalVoice(peer,peerExpanded,pq,pp,pe)||get(MemArea_Y,partY-0xb)!=ps.yMinusB||get(MemArea_Y,0x46ac1)!=g.y46AC1) {
    std::cerr<<"persistent initializer mismatch "<<scenario<<' '<<step<<'\n';return 1;
   }
   ++chained;
  }
 }
 unsigned excitation=0;
 for(unsigned scenario=0;scenario<256;++scenario) {
  oi::Expanded e;e.at(0xc)=random();e.at(0xd)=random();oi::Global g;g.y46AC2=random();
  for(unsigned vector=0;vector<16;++vector) {
   const unsigned frames=64u<<(vector%4);std::array<Word,512> source{};
   for(unsigned i=0;i<frames;++i){source[i]=random();put(MemArea_Y,0xc00+i,source[i]);}
   if(vector%4==0){e.at(0xc)=random();e.at(0xd)=random();g.y46AC2=vector%3?random():0;}
   if(scenario<8&&vector%4==0){e.at(0xc)=rails[scenario];e.at(0xd)=rails[(scenario+vector/4)%8];g.y46AC2=rails[(scenario+1)%8];source[0]=rails[(scenario+vector)%8];put(MemArea_Y,0xc00,source[0]);}
   reset();wr(Reg_R0,expanded);put(MemArea_X,expanded+0xc,e.at(0xc));put(MemArea_Y,expanded+0xd,e.at(0xd));
   put(MemArea_Y,0x46ac2,g.y46AC2);put(MemArea_Y,0x55fd9,frames);
   if(oi::processExcitation(e,g,source,frames)!=oi::Status::applied||!run(0x905))return 3;
   if(get(MemArea_X,expanded+0xc)!=e.at(0xc)||get(MemArea_Y,expanded+0xd)!=e.at(0xd)||get(MemArea_Y,0x46ac2)!=g.y46AC2){std::cerr<<"excitation state "<<scenario<<' '<<vector<<'\n';return 1;}
   for(unsigned i=0;i<frames;++i){++compared;if(get(MemArea_Y,0xc00+i)!=source[i]){std::cerr<<"excitation source "<<scenario<<' '<<vector<<' '<<i<<'\n';return 1;}}
   ++excitation;
  }
 }
 for(unsigned i=0;i<1024;++i) {oi::Global g{random(),random()};reset();put(MemArea_Y,0x46ac1,g.y46AC1);put(MemArea_Y,0x46ac2,g.y46AC2);
  oi::beginExcitationEpoch(g);if(!run(0x91c)||get(MemArea_Y,0x46ac1)!=g.y46AC1||get(MemArea_Y,0x46ac2)!=g.y46AC2)return 1;compared+=2;}
 if(!oi::setup53104(memory.get(MemArea_P,0x53104))||oi::setup53104(0))return 1;
 std::cout<<"PASS original pitch/shared phase initializer "<<pitchCount<<"; expanded noise initializer "<<noiseCount<<"; persistent="<<chained<<"; excitation="<<excitation<<"; compared_words="<<compared<<" max_error=0\n";
}

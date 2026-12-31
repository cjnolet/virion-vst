#include "virion/ti2_canonical_midi_router.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <vector>
using namespace dsp56k;namespace r=virion::ti2::midi_router;
using Registers=r::Registers;using State=r::State;
struct Calls {
 unsigned count=0;bool redirect=false,stop=false;
 std::vector<std::array<std::int64_t,9>> seen;
 template<class Read>bool operator()(unsigned entry,State& state,const Read& read,r::Journal& writes){
  auto& q=state.registers;const auto cursor=read(r::Space::x,0x482c5);if(!cursor)return false;
  seen.push_back({entry,q.r[1],q.r[4],q.y0,q.y1,q.b,*cursor,q.r[5],q.r[2]});++count;
  if(redirect&&count==1&&entry==0x1ee0&&!writes.stage(0x482c5,0x48469))return false;
  if(stop&&!writes.stage(0x54137,1))return false;
  q.y0=r::Word(q.y0^0x1234);q.x0=r::Word(q.x0^0x777);return writes.stage(0x48000,r::Word(count));
 }
};
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,v;while(f>>std::hex>>area>>at>>v)memory.set(EMemArea(area),at,v);if(!f.eof())return 2;}
 const auto put=[&](r::Space s,unsigned at,r::Word v){memory.set(s==r::Space::x?MemArea_X:MemArea_Y,at,unsigned(v)&0xffffffu);};
 const auto get=[&](r::Space s,unsigned at){return r::Word(dsp_lab::sign_extend(memory.get(s==r::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto reg=[&](EReg id){TReg24 v;dsp.readReg(id,v);return unsigned(v.var);};
 const auto wr=[&](EReg id,unsigned v){dsp.writeReg(id,TReg24(v&0xffffffu));};
 const auto capture=[&](){State state;auto& q=state.registers;for(unsigned i=0;i<8;++i){q.r[i]=reg(EReg(Reg_R0+i));q.n[i]=reg(EReg(Reg_N0+i));q.m[i]=reg(EReg(Reg_M0+i));}q.x0=r::Word(dsp_lab::sign_extend(reg(Reg_X0),24));q.x1=r::Word(dsp_lab::sign_extend(reg(Reg_X1),24));q.y0=r::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));q.y1=r::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));TReg56 wide;dsp.readReg(Reg_A,wide);q.a=dsp_lab::sign_extend(wide.var,56);dsp.readReg(Reg_B,wide);q.b=dsp_lab::sign_extend(wide.var,56);state.transmitControl=r::Word(dsp_lab::sign_extend(px.read(0xffffc2,Instruction(0)),24));return state;};
 const auto restore=[&](const State& s){const auto& q=s.registers;for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),q.r[i]);wr(EReg(Reg_N0+i),q.n[i]);wr(EReg(Reg_M0+i),q.m[i]);}wr(Reg_X0,unsigned(q.x0));wr(Reg_X1,unsigned(q.x1));wr(Reg_Y0,unsigned(q.y0));wr(Reg_Y1,unsigned(q.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(q.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(q.b)&0xffffffffffffffULL));px.write(0xffffc2,unsigned(*s.transmitControl));};
 std::mt19937 random(5252);std::uint64_t checks=0,sends=0,callbacks=0;const auto word=[&](){return r::Word(dsp_lab::sign_extend(random()&0xffffffu,24));};
 for(unsigned test=0;test<4096;++test){
  const bool retained=test%3==0,internal=(test/3)%2,forced=(test/6)%2;
  for(unsigned at=0x49a00;at<0x49b00;++at)put(r::Space::x,at,word());
  for(unsigned i=0;i<16;++i){const unsigned part=i%2?0x70000+i*0x200:0xc40+i*0x200;const unsigned partY=part+(part>=0x4000?0x169:0);put(r::Space::x,0x48469+i,int(part));put(r::Space::x,part+0x113,int(random()%2));put(r::Space::y,partY+0x113,int(random()%2));put(r::Space::x,part+0x116,int(random()%16)*65536);put(r::Space::x,part+0x119,int(random()%2));put(r::Space::x,part+0x11a,int(random()%128)*65536);put(r::Space::y,partY+0x11a,int(random()%128)*65536);put(r::Space::y,partY-9,word());put(r::Space::y,partY+0x116,int(i%3));put(r::Space::x,part+0x126,0x71000);}
  put(r::Space::x,0x29,0x4c800+int(random()%640));put(r::Space::x,0x480c9,int(random()%8)*65536);put(r::Space::x,0x48000,0);
  put(r::Space::y,0x48468,0xc40);put(r::Space::y,0x48467,retained?0:int(forced));put(r::Space::y,0x48466,int(random()%16)*65536);put(r::Space::x,0x48354,int(retained));put(r::Space::x,0x48353,int(internal));put(r::Space::x,0x48355,word());put(r::Space::x,0x482c5,0x48469);
  const unsigned handler=0x1ee0;for(unsigned i=0;i<16;++i)put(r::Space::y,0x482c2+i,int(handler));
  for(unsigned i=0;i<7;++i)put(r::Space::x,0x54f9e + i,0x1ed0+int(i));
  put(r::Space::x,0x54131,0x71000);put(r::Space::x,0x54133,0x71100);put(r::Space::x,1,0);put(r::Space::y,1,0xc40);
  for(unsigned i=0;i<6;++i){const unsigned at=0x71000+i*0x80;put(r::Space::x,at+1,i==5?0:int(at+0x80));put(r::Space::x,at+2,int(i%3));put(r::Space::x,at+0x3e,0xc40+int(i*0x200));}
  put(r::Space::x,0x1f39,0x71180);put(r::Space::x,0x1f3a,2);put(r::Space::x,0x1f76,0x1040);
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),random()&0xffffffu);wr(EReg(Reg_N0+i),random()&0xffffffu);wr(EReg(Reg_M0+i),0xffffff);}
  wr(Reg_M2,test%5==0?0:0xffffff);wr(Reg_M4,test%2?0x12ffff:0xffffff);wr(Reg_M6,std::array<unsigned,3>{{0,63,0xffffff}}[test%3]);wr(Reg_X0,unsigned(word()));wr(Reg_X1,unsigned(word()));wr(Reg_Y0,test%17==0?0:unsigned(word()));wr(Reg_Y1,test%7==0?0x400000:unsigned(word()));dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(word())*r::unit)&0xffffffffffffffULL));
  const unsigned status=0x800000+(test%7)*0x100000;dsp.writeReg(Reg_B,TReg56(std::uint64_t(std::int64_t(dsp_lab::sign_extend(status,24))*r::unit)&0xffffffffffffffULL));px.write(0xffffc2,0x40);
  State native=capture();Calls expected;expected.redirect=test%13==0;expected.stop=test%11==0;std::map<unsigned,r::Word> memoryExpected;
  const auto read=[&](r::Space space,unsigned at)->std::optional<r::Word>{if(at>0xbffff)return {};const auto v=get(space,at);memoryExpected[virion::ti2::wave_cache::key(space,at)]=v;return v;};
  r::Journal journal;const auto statusNative=r::process(native,read,journal,expected,512);if(statusNative!=r::Status::applied){std::cerr<<"native test="<<test<<" status="<<unsigned(statusNative)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){const auto e=*journal.at(i);memoryExpected[e.address]=e.value;}
  Calls actual;actual.redirect=expected.redirect;actual.stop=expected.stop;
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x52cad);dsp.setPC(0x1ef0);unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<20000){const auto pc=unsigned(dsp.getPC().var);if(pc==handler||(pc>=0x1ed0&&pc<0x1ed7)){auto s=capture();r::Journal pending;const auto original=[&](r::Space space,unsigned at)->std::optional<r::Word>{return get(space,at);};if(!actual(pc,s,original,pending))throw std::runtime_error("observer");for(std::size_t i=0;i<pending.size();++i){const auto e=*pending.at(i);put(r::Space::x,e.address,e.value);}restore(s);dsp.setPC(0x101);}else {if(pc==0x52430)++sends;dsp.execInterpreter();}}
  if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
  if(actual.seen!=expected.seen){std::cerr<<"callback test="<<test<<" native="<<expected.seen.size()<<" original="<<actual.seen.size()<<'\n';return 1;}callbacks+=actual.seen.size();
  for(const auto& e:memoryExpected){const auto area=e.first>>24? r::Space::y:r::Space::x;const auto at=e.first&0xffffffu;++checks;if(get(area,at)!=e.second){std::cerr<<"memory test="<<test<<" key="<<std::hex<<e.first<<" native="<<e.second<<" original="<<get(area,at)<<'\n';return 1;}}
  const auto original=capture();const auto& a=native.registers;const auto& b=original.registers;
  for(unsigned i=0;i<8;++i)for(unsigned k=0;k<3;++k){const unsigned v=k==0?a.r[i]:k==1?a.n[i]:a.m[i],w=k==0?b.r[i]:k==1?b.n[i]:b.m[i];++checks;if(v!=w){std::cerr<<"AGU test="<<test<<" index="<<i<<" kind="<<k<<" native="<<std::hex<<v<<" original="<<w<<'\n';return 1;}}
  const std::array<std::int64_t,7> n{{a.x0,a.x1,a.y0,a.y1,a.a,a.b,*native.transmitControl}},o{{b.x0,b.x1,b.y0,b.y1,b.a,b.b,*original.transmitControl}};
  for(unsigned i=0;i<n.size();++i){++checks;if(n[i]!=o[i]){std::cerr<<"data test="<<test<<" index="<<i<<" native="<<std::hex<<n[i]<<" original="<<o[i]<<'\n';return 1;}}
 }
 std::cout<<"PASS actual52CAD router with actual indirect-handler observation cuts scenarios=4096 checks="<<checks<<" sends="<<sends<<" callbacks="<<callbacks<<" max_error=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include <stdexcept>
#include "virion/ti2_canonical_control_ingress.hpp"
#include "../../tests/ti2_work_retirement_fixture.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace p=virion::ti2::canonical_control_ingress;namespace r=virion::ti2::work_retirement;using Owner=retirement_test::Owner;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!f.eof())return 2;}
 std::map<unsigned,p::Word> expected;
 const auto put=[&](EMemArea s,unsigned at,p::Word value){memory.set(s,at,unsigned(value)&0xffffffu);if(s!=MemArea_P)expected[*virion::ti2::canonical_bus::key(s==MemArea_X?p::Space::x:p::Space::y,at)]=value;};
 const auto get=[&](p::Space s,unsigned at){return p::Word(dsp_lab::sign_extend(memory.get(s==p::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};const auto accumulator=[&](EReg r){TReg56 v;dsp.readReg(r,v);return dsp_lab::sign_extend(std::uint64_t(v.var)&0xffffffffffffffULL,56);};
 const auto read=[&](p::Space s,unsigned at)->std::optional<p::Word>{return at<=0xbffff?std::optional<p::Word>(get(s,at)):std::nullopt;};

 std::mt19937 rng(100019);const auto word=[&](){return p::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};std::uint64_t scenarios=0,checks=0;
 for(unsigned test=0;test<4096;++test){
  constexpr unsigned entry=0x51a10;expected.clear();p::Registers initial;
  for(unsigned i=0;i<8;++i){initial.r[i]=0x70000;initial.m[i]=0xffffff;initial.n[i]=rng()&0xffffffu;}
  initial.r[1]=0x72040;initial.r[4]=0x721a9;initial.r[2]=test%13==0?0x4fc0a:0x74000;
  initial.x0=word();initial.x1=word();initial.y0=test%3?int((test%128)*0x10000):word();initial.y1=word();
  initial.a=p::I(word())*0x1000000+(rng()&0xffffffu);initial.b=p::I(word())*0x1000000+(rng()&0xffffffu);
  for(unsigned at=0x71f00;at<0x72600;++at){put(MemArea_X,at,word());put(MemArea_Y,at,word());}
  for(unsigned field:{0xb3u,0xb5u,0xb7u,0xbbu,0xbdu,0xbfu})put(MemArea_X,initial.r[1]+field,0);
  for(unsigned route=0;route<20;++route)put(MemArea_X,initial.r[1]+3*route+0xd5,0);
  const unsigned callback=std::array<unsigned,3>{{0x519b0,0x519b5,0x4fbb7}}[test%3];
  put(MemArea_X,initial.r[2],word());put(MemArea_X,initial.r[2]+1,int(callback));
  put(MemArea_X,initial.r[1]+0xb1,int((test%6)*0x10000));
  put(MemArea_Y,0x481a1,test%11?int(test):0x7fffff);put(MemArea_Y,0x481a5,0x10000);
  put(MemArea_Y,0x481a6,0);put(MemArea_Y,initial.r[4]-2,test%2?0:1);
  put(MemArea_Y,initial.r[4]+0xf,test%2?0:1);
  put(MemArea_X,0x482c6,word());put(MemArea_X,0x47b4f,word());
  for(unsigned at=0x481ab;at<0x481bf;++at)put(MemArea_X,at,word());
  for(unsigned at:{4u,5u,0xb4fu}){put(MemArea_X,at,word());put(MemArea_Y,at,word());}
  const unsigned selected=test%16;
  for(unsigned row=0;row<16;++row){const unsigned at=0x49951+7*row;
   for(unsigned j=0;j<7;++j){put(MemArea_X,at+j,word());put(MemArea_Y,at+j,word());}
   put(MemArea_X,at,test%4==0?1:test%4==1?0:int(row%2));
   put(MemArea_X,at+1,int(row));put(MemArea_X,at+2,row==selected&&test%4>=2?int(initial.r[1]):0x73040);
   put(MemArea_X,at+3,int(initial.r[2]+1));
  }
  using Journal=dsp_lab::runtime::IndexedWriteJournal<p::Word,unsigned,2048>;
  Journal journal;auto candidate=initial;
  const auto program=[&](unsigned at)->std::optional<p::Word>{return p::Word(dsp_lab::sign_extend(memory.get(MemArea_P,at),24));};
  p::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
  const auto result=p::process(candidate,read,program,journal,&stack,0x12345);
  if(result!=p::Status::applied){std::cerr<<"rejection test="<<test<<" status="<<int(result)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_SP,0);do{const unsigned virionSCExpected=unsigned(0);if(!dsp.writeReg(Reg_SC,dsp56k::TReg5(virionSCExpected)))throw std::runtime_error("SC5 write failed");dsp56k::TReg5 virionSCActual;if(!dsp.readReg(Reg_SC,virionSCActual)||unsigned(virionSCActual.var)!=virionSCExpected)throw std::runtime_error("SC5 setup readback mismatch");}while(false);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}wr(Reg_X0,unsigned(initial.x0));wr(Reg_X1,unsigned(initial.x1));wr(Reg_Y0,unsigned(initial.y0));wr(Reg_Y1,unsigned(initial.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);dsp.execInterpreter();{dsp56k::TReg5 virionSC;dsp56k::TReg24 virionSP;if(!dsp.readReg(Reg_SC,virionSC)||!dsp.readReg(Reg_SP,virionSP)||unsigned(virionSC.var)!=1||unsigned(virionSP.var)!=1)throw std::runtime_error("first JSR SC/SP mismatch");}unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<20000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)==0x1ef2){dsp56k::TReg5 virionSC;dsp56k::TReg24 virionSP;if(!dsp.readReg(Reg_SC,virionSC)||!dsp.readReg(Reg_SP,virionSP)||unsigned(virionSC.var)!=0||unsigned(virionSP.var)!=0)throw std::runtime_error("complete RTS SC/SP mismatch");}if(dsp.getPC().var!=0x1ef2){std::cerr<<"watchdog entry="<<std::hex<<entry<<" pc="<<dsp.getPC().var;return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?p::Space::y:p::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" key="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i],actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(wanted!=actual){std::cerr<<"register entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<4;++i){const auto wanted=std::array<p::Word,4>{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}}[i],actual=p::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(wanted!=actual){std::cerr<<"data entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto wanted=i?candidate.b:candidate.a,actual=accumulator(i?Reg_B:Reg_A);++checks;if(wanted!=actual){std::cerr<<"accumulator entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  ++scenarios;
 }
 std::cout<<"PASS full-State P51A10 control ingress, actual performance receivers, queue/smoothing/quantized modes scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

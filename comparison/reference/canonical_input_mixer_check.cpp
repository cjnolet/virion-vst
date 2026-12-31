#include <stdexcept>
#include "virion/ti2_canonical_input_mixer.hpp"
#include "../../tests/ti2_work_retirement_fixture.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace p=virion::ti2::canonical_input_mixer;namespace r=virion::ti2::work_retirement;using Owner=retirement_test::Owner;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!f.eof())return 2;}
 std::map<unsigned,p::Word> expected;
 const auto put=[&](EMemArea s,unsigned at,p::Word value){memory.set(s,at,unsigned(value)&0xffffffu);if(s!=MemArea_P)expected[*virion::ti2::canonical_bus::key(s==MemArea_X?p::Space::x:p::Space::y,at)]=value;};
 const auto get=[&](p::Space s,unsigned at){return p::Word(dsp_lab::sign_extend(memory.get(s==p::Space::x?MemArea_X:MemArea_Y,at),24));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};const auto accumulator=[&](EReg r){TReg56 v;dsp.readReg(r,v);return dsp_lab::sign_extend(std::uint64_t(v.var)&0xffffffffffffffULL,56);};
 const auto read=[&](p::Space s,unsigned at)->std::optional<p::Word>{return at<=0xbffff?std::optional<p::Word>(get(s,at)):std::nullopt;};

 std::mt19937 rng(100019);const auto word=[&](){return p::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};std::uint64_t scenarios=0,checks=0;
 for(unsigned test=0;test<2048;++test){
  constexpr unsigned entry=0x55395;expected.clear();p::Registers initial;
  for(unsigned i=0;i<8;++i){initial.r[i]=0x70000;initial.m[i]=0xffffff;initial.n[i]=rng()&0xffffffu;}
  initial.r[3]=0x75000;initial.x0=word();initial.x1=word();initial.y0=word();initial.y1=word();
  initial.a=p::I(word())*0x1000000+(rng()&0xffffffu);initial.b=p::I(word())*0x1000000+(rng()&0xffffffu);
  for(unsigned at=0x75300;at<0x75500;++at)put(MemArea_X,at,word());
  for(unsigned at=0x4a000;at<0x4a300;++at)put(MemArea_X,at,word());
  const unsigned setup=test%2?0x55435:0x55440;
  const int gain=word(),target=word();
  const auto rounded=dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({2*p::I(gain)*target,0})[0];
  put(MemArea_X,0x75000,0x75100);put(MemArea_X,0x75001,0x75200);put(MemArea_X,0x75002,int(test%4));put(MemArea_X,0x75003,0x75300);put(MemArea_X,0x75004,test%3?rounded:word());put(MemArea_X,0x75005,0x101);
  put(MemArea_X,0x75100,int(setup));put(MemArea_X,0x75101,setup==0x55435?0x75400:0x18);put(MemArea_X,0x75102,0x75201);put(MemArea_X,0x75103,int((test/4)%2));
  put(MemArea_X,0x75200,gain);put(MemArea_X,0x75201,target);
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x20,int(test%8));put(MemArea_Y,0x24,int(1+test%8));put(MemArea_Y,0x26,int(1+test%8));put(MemArea_Y,0x27,0);put(MemArea_Y,0x34,word());put(MemArea_Y,0x55247,0);
  using Journal=dsp_lab::runtime::IndexedWriteJournal<p::Word,unsigned,2048>;
  Journal journal;auto candidate=initial;
  const auto result=p::process(entry,candidate,read,journal);
  if(result!=p::Status::applied){std::cerr<<"rejection test="<<test<<" status="<<int(result)<<'\n';return 1;}
  for(std::size_t i=0;i<journal.size();++i){const auto&e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_LA,0x12345);wr(Reg_SP,0);do{const unsigned virionSCExpected=unsigned(0);if(!dsp.writeReg(Reg_SC,dsp56k::TReg5(virionSCExpected)))throw std::runtime_error("SC5 write failed");dsp56k::TReg5 virionSCActual;if(!dsp.readReg(Reg_SC,virionSCActual)||unsigned(virionSCActual.var)!=virionSCExpected)throw std::runtime_error("SC5 setup readback mismatch");}while(false);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}wr(Reg_X0,unsigned(initial.x0));wr(Reg_X1,unsigned(initial.x1));wr(Reg_Y0,unsigned(initial.y0));wr(Reg_Y1,unsigned(initial.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);dsp.execInterpreter();{dsp56k::TReg5 virionSC;dsp56k::TReg24 virionSP;if(!dsp.readReg(Reg_SC,virionSC)||!dsp.readReg(Reg_SP,virionSP)||unsigned(virionSC.var)!=1||unsigned(virionSP.var)!=1)throw std::runtime_error("first JSR SC/SP mismatch");}unsigned steps=0;while(dsp.getPC().var!=0x1ef2&&steps++<20000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)==0x1ef2){dsp56k::TReg5 virionSC;dsp56k::TReg24 virionSP;if(!dsp.readReg(Reg_SC,virionSC)||!dsp.readReg(Reg_SP,virionSP)||unsigned(virionSC.var)!=0||unsigned(virionSP.var)!=0)throw std::runtime_error("complete RTS SC/SP mismatch");}if(dsp.getPC().var!=0x1ef2){std::cerr<<"watchdog entry="<<std::hex<<entry<<" pc="<<dsp.getPC().var;return 1;}
  for(const auto&e:expected){const auto actual=get(e.first>>24?p::Space::y:p::Space::x,e.first&0xffffffu);++checks;if(actual!=e.second){std::cerr<<"word entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" key="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){const unsigned wanted=bank==0?candidate.r[i]:bank==1?candidate.m[i]:candidate.n[i],actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checks;if(wanted!=actual){std::cerr<<"register entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<4;++i){const auto wanted=std::array<p::Word,4>{{candidate.x0,candidate.x1,candidate.y0,candidate.y1}}[i],actual=p::Word(dsp_lab::sign_extend(reg(EReg(Reg_X0+i)),24));++checks;if(wanted!=actual){std::cerr<<"data entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){const auto wanted=i?candidate.b:candidate.a,actual=accumulator(i?Reg_B:Reg_A);++checks;if(wanted!=actual){std::cerr<<"accumulator entry="<<std::hex<<entry<<" test="<<std::dec<<test<<" index="<<i<<" native="<<std::hex<<wanted<<" original="<<actual<<'\n';return 1;}}
  ++scenarios;
 }
 std::cout<<"PASS full-State native P55395 input mixer, original descriptor setup, active gain ramps/constant stereo, output accumulation and scaling scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

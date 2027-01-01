#include "virion/engine.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace s=virion::ti2::canonical_output_frame;
int main(int argc,char**argv){try{
 auto engine=std::make_unique<virion::Engine>();if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value&31u))):dsp.writeReg(reg,TReg24(value&0xffffffu));if(!ok)throw std::runtime_error("register write");};
 const auto reg=[&](EReg rr){TReg24 value;if(!dsp.readReg(rr,value))throw std::runtime_error("register read");return unsigned(value.var);};
 const auto regs=[&](){s::Registers v;TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);v.a=dsp_lab::sign_extend(a.var,56);v.b=dsp_lab::sign_extend(b.var,56);for(unsigned i=0;i<8;++i){v.r[i]=reg(EReg(Reg_R0+i));v.n[i]=reg(EReg(Reg_N0+i));v.m[i]=reg(EReg(Reg_M0+i));}v.x0=s::Word(dsp_lab::sign_extend(reg(Reg_X0),24));v.x1=s::Word(dsp_lab::sign_extend(reg(Reg_X1),24));v.y0=s::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));v.y1=s::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));return v;};
 std::vector<int>x(0xc0000),y(0x20000),p(0x20000);auto writes=std::make_unique<virion::ti2::program_context::Journal>();
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at){y[at]=get(MemArea_Y,at);p[at]=get(MemArea_P,at);}};
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(at>=x.size())return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 std::mt19937 rng(552175);const auto word=[&](){return int(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::uint64_t checks=0;unsigned active=0,limited=0,doubled=0,branchChecks=0;std::array<unsigned,3> descriptors{};
 const auto equal=[&](const char* stage,unsigned n,unsigned at,std::int64_t expected,std::int64_t actual){++checks;if(expected!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<" native="<<expected<<" original="<<actual<<std::dec<<'\n';throw std::runtime_error("mismatch");}};
 for(unsigned n=0;n<360;++n){
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x600+i*3);wr(EReg(Reg_N0+i),rng());wr(EReg(Reg_M0+i),0xffffff);}wr(Reg_M6,n%2?0x1fff:0xffffff);wr(Reg_M4,n%2?0x1fff:0xffffff);for(auto rr:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1})wr(rr,rng());dsp.writeReg(Reg_A,TReg56((std::uint64_t(rng())<<24)^rng()));dsp.writeReg(Reg_B,TReg56((std::uint64_t(rng())<<24)^rng()));
  put(MemArea_Y,0x16,1);put(MemArea_Y,0x27,0);put(MemArea_Y,0x55247,n&2?0x4b000:0x4a000);put(MemArea_X,0x5524c,n&4?0x80:0x100);put(MemArea_Y,0x55251,0x1800);put(MemArea_Y,0x55252,int(n%5));
  const auto sample=[&](){switch(n%8){case 0:return 0;case 1:return int(rng()%0x200000)-0x100000;case 2:return 0x300000;case 3:return -0x300000;case 4:return 0x200000;case 5:return -0x200000;case 6:return rng()%2?0x7fffff:-0x800000;default:return word();}};
  for(unsigned at=0x2000;at<0x3000;++at)put(MemArea_Y,at,sample());for(unsigned at=0x4a000;at<0x4d000;++at)put(MemArea_Y,at,sample());
  unsigned activeRows=0,descriptorStride=0;
  for(unsigned row=0;row<n%5;++row){const unsigned at=0x1800+5*row,kind=(n+row)%3;const bool enabled=(n+2*row)%4;put(MemArea_Y,at,std::array<int,3>{{0x55435,0x55440,0x55452}}[kind]);put(MemArea_X,at+1,kind?int(row):int(0x2000+row*0x100));put(MemArea_Y,at+3,enabled?word()|1:0);if(enabled){++descriptors[kind];++activeRows;descriptorStride=kind?32:1;}}
  put(MemArea_P,0x1e00,0xbf080);put(MemArea_P,0x1e01,0x552af);snapshot();auto native=regs();writes->clear();s::Statistics statistics;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=engine->processTI2CanonicalOutputFrame(native,read,*writes,statistics);allocation_probe::trackAllocations=false;
  if(!result||allocation_probe::allocations){std::cerr<<"native rejected n="<<n<<" status="<<unsigned(result.status)<<" entry="<<std::hex<<result.endpoint<<'\n';throw std::runtime_error("native rejected");}
  for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);(e.address&0x1000000?y:x)[e.address&0xffffff]=e.value;}
  dsp.setPC(0x1e00);for(unsigned i=0;unsigned(dsp.getPC().var)!=0x1e02;++i){if(i==100000)throw std::runtime_error("reference timeout");dsp.execInterpreter();}
  equal("active",n,0,statistics.active,activeRows);equal("branch total",n,0,statistics.limited+statistics.doubled,activeRows);
  // The interpreter executes whole DO bodies internally. Architectural N6,
  // unlike external PC sampling, independently identifies the actual branch
  // for a single active descriptor. Multi-row uncut RAM/register checks remain.
  if(activeRows==1){const auto stride=reg(Reg_N6);if(stride!=descriptorStride&&stride!=2*descriptorStride)throw std::runtime_error("original branch stride");equal("limited",n,0,statistics.limited,stride==descriptorStride?1:0);equal("doubled",n,0,statistics.doubled,stride==2*descriptorStride?1:0);++branchChecks;}
  active+=statistics.active;limited+=statistics.limited;doubled+=statistics.doubled;
  const auto actual=regs();for(unsigned i=0;i<8;++i){equal("R",n,i,native.r[i],actual.r[i]);equal("N",n,i,native.n[i],actual.n[i]);equal("M",n,i,native.m[i],actual.m[i]);}
  equal("X0",n,0,native.x0,actual.x0);equal("X1",n,0,native.x1,actual.x1);equal("Y0",n,0,native.y0,actual.y0);equal("Y1",n,0,native.y1,actual.y1);equal("A",n,0,native.a,actual.a);equal("B",n,0,native.b,actual.b);
  equal("SP",n,0,0,reg(Reg_SP));equal("LA",n,0,0x12345,reg(Reg_LA));equal("LC",n,0,7,reg(Reg_LC));TReg5 sc;dsp.readReg(Reg_SC,sc);equal("SC",n,0,0,sc.var);
  for(unsigned at=0;at<x.size();++at)equal("X",n,at,x[at],get(MemArea_X,at));for(unsigned at=0;at<y.size();++at){equal("Y",n,at,y[at],get(MemArea_Y,at));equal("P",n,at,p[at],get(MemArea_P,at));}
 }
 if(!limited||!doubled||!branchChecks||!descriptors[0]||!descriptors[1]||!descriptors[2])throw std::runtime_error("missing positive branch");
 std::cout<<"PASS native552AF output descriptor epoch, actual sticky-L probe decision, nonlinear/double paths, ring modifiers and full physical P/X/Y/registers scenarios=360 active="<<active<<" limited="<<limited<<" doubled="<<doubled<<" architectural_branch_checks="<<branchChecks<<" descriptors="<<descriptors[0]<<','<<descriptors[1]<<','<<descriptors[2]<<" exact_checks="<<checks<<" native_allocations=0 max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

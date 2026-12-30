#include "virion/ti2_program_code_relocation.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;namespace c=virion::ti2::program_code;namespace b=virion::ti2::source_bindings;
int main(int argc,char**argv){
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](unsigned at,unsigned v){memory.set(MemArea_X,at,v&0xffffffu);};const auto get=[&](unsigned at){return b::stored(memory.get(MemArea_X,at));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 std::vector<c::Word> x(0x100000),p(0x20000);for(unsigned at=0;at<x.size();++at)x[at]=get(at);const auto boot=x;
 const auto read=[&](unsigned at)->std::optional<c::Word>{if(at>=x.size())return {};return x[at];};const auto writable=[&](unsigned at){return at<x.size();};
 c::Journal journal;c::Programs programs;std::mt19937 rng(890089);std::uint64_t checks=0,loaded=0,misses=0,bootCalls=0;
 const auto check=[&](const char* what,unsigned n,c::I actual,c::I expected){++checks;if(actual!=expected){std::cerr<<"FAIL "<<what<<" n="<<n<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(what);}};
 const auto run=[&](unsigned entry,c::Registers& r){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R0,r.r0);wr(Reg_R4,r.r4);wr(Reg_R5,r.r5);wr(Reg_R6,r.r6);wr(Reg_X0,b::bits(r.x0));wr(Reg_Y0,b::bits(r.y0));wr(Reg_Y1,b::bits(r.y1));dsp.writeReg(Reg_B,TReg56(std::uint64_t(r.b*0x1000000LL)&0xffffffffffffffULL));memory.set(MemArea_P,0x1ef0,0xbf080);memory.set(MemArea_P,0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("timeout");p[0x1ef0]=0xbf080;p[0x1ef1]=c::Word(entry);r.r0=reg(Reg_R0);r.r4=reg(Reg_R4);r.r5=reg(Reg_R5);r.r6=reg(Reg_R6);r.x0=b::stored(reg(Reg_X0));r.y0=b::stored(reg(Reg_Y0));r.y1=b::stored(reg(Reg_Y1));r.a=b::stored(reg(Reg_A1));TReg56 full; if(!dsp.readReg(Reg_B,full))throw std::runtime_error("read-B");r.b=dsp_lab::sign_extend(full.var,56)/0x1000000;};
 const auto compare=[&](unsigned n,const c::Registers& actual,const c::Registers& expected){check("r0",n,actual.r0,expected.r0);check("r4",n,actual.r4,expected.r4);check("r5",n,actual.r5,expected.r5);check("r6",n,actual.r6,expected.r6);check("x0",n,actual.x0,expected.x0);check("y0",n,actual.y0,expected.y0);check("y1",n,actual.y1,expected.y1);check("a",n,actual.a,expected.a);check("b",n,actual.b,expected.b);b::Access<decltype(read),decltype(writable)> a(read,writable,journal);for(const auto range:{std::pair<unsigned,unsigned>{0x60000,0x62000},{0x70000,0x72000},{0x80000,0x82000},{0x90000,0x92000}})for(unsigned at=range.first;at<range.second;++at)check("X",n,*a.read(at),get(at));for(unsigned at:{c::freeTotal53B06,c::table57D05,c::end57D06})check("global",n,*a.read(at),get(at));for(unsigned at=0x1200;at<0x4000;++at){const auto v=programs.writes.latest(at);check("P",n,v?*v:p[at],b::stored(memory.get(MemArea_P,at)));}};
 const auto set=[&](unsigned at,c::Word value){x[at]=value;put(at,b::bits(value));};
 for(unsigned n=0;n<2048;++n){
  for(const auto range:{std::pair<unsigned,unsigned>{0x60000,0x62000},{0x70000,0x72000},{0x80000,0x82000},{0x90000,0x92000}})for(unsigned at=range.first;at<range.second;++at)set(at,b::stored(rng()));
  for(unsigned at=0x1200;at<0x4000;++at){p[at]=b::stored(rng());memory.set(MemArea_P,at,b::bits(p[at]));}
  const unsigned desc=0x60020,table=0x70020,rows=1+n%7,count=1+rng()%512;const unsigned destination=n%5==0?0x90000:n%5==1?0x80000:n%5==2?0x70020:0x3000;
  set(desc,c::Word(0x80000+(n%3)*17));set(desc+1,0x5af4f);set(desc+3,c::Word(count-1));
  for(unsigned i=0;i<rows;++i){set(table+2*i,c::Word(destination+i*0x400));set(table+2*i+1,n%11==0?0:i==rows-1?c::Word(count+n%5):c::Word(rng()%count));}
  set(c::freeTotal53B06,n%13==0?-8388608:c::Word(int(rng()%1000000)-10000));set(c::table57D05,c::Word(table));set(c::end57D06,c::Word(table+2*rows));
  journal.clear();programs={};c::Registers actual{desc,0x76543,0x12345,0x54321,123,456,789,0,0},expected=actual;bool success=false;
  const auto result=c::relocate(desc,read,writable,writable,{0x20000,true},journal,programs,actual,&success);if(result!=c::Status::applied){std::cerr<<"status="<<unsigned(result)<<" n="<<n<<'\n';return 1;}run(0x57d81,expected);compare(n,actual,expected);success?++loaded:++misses;
 }
 for(unsigned n=0;n<128;++n){
  for(unsigned at=0x53000;at<0x60000;++at)set(at,boot[at]);for(const auto range:{std::pair<unsigned,unsigned>{0x60000,0x62000},{0x70000,0x72000},{0x80000,0x82000},{0x90000,0x92000}})for(unsigned at=range.first;at<range.second;++at)set(at,boot[at]);for(unsigned at=0x1200;at<0x4000;++at){p[at]=b::stored(rng());memory.set(MemArea_P,at,b::bits(p[at]));}
  set(c::bootFlag57D08,n%4==0?b::stored(rng()|1):0);set(c::table57D05,n%9==0?0x57cff:0x57cfd);set(c::freeTotal53B06,100000);journal.clear();programs={};c::Registers actual{0x1000,0x1234,0x4321,0x5678,999,888,777,0,0},expected=actual;unsigned attempts=0;
  const auto result=c::bootstrap(read,writable,writable,{0x20000,true},journal,programs,actual,&attempts);if(result!=c::Status::applied){std::cerr<<"bootstatus="<<unsigned(result)<<'\n';return 1;}run(0x57d5e,expected);
  compare(2048+n,actual,expected);b::Access<decltype(read),decltype(writable)> a(read,writable,journal);for(unsigned at=0x53000;at<0x60000;++at)check("bootstrap-X",n,*a.read(at),get(at));bootCalls+=attempts;
 }
 std::cout<<"PASS relocation contexts=2048 bootstrap=128 loaded="<<loaded<<" misses="<<misses<<" bootstrap_calls="<<bootCalls<<" exact_checks="<<checks<<" max_error=0\n";
}

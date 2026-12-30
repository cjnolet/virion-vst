#include "virion/ti2_quality_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace q=virion::ti2::quality_owner;
int main(int argc,char** argv){
 if(argc!=3)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream file(argv[1]);unsigned area,address,value;
 while(file>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 std::ifstream resourceFile(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(resourceFile)),{});
 const auto resource=q::parseResources(bytes.data(),bytes.size());if(!resource)return 2;const auto& resources=*resource;
 auto wr=[&](EReg r,unsigned w){dsp.writeReg(r,TReg24(w));};
 auto put=[&](EMemArea a,unsigned at,q::Word w){memory.set(a,at,unsigned(w)&0xffffffu);};
 auto get=[&](EMemArea a,unsigned at){return q::Word(dsp_lab::sign_extend(memory.get(a,at),24));};
 auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 auto input=[&](q::Word n){wr(Reg_A0,0);wr(Reg_A1,unsigned(n)&0xffffff);dsp.writeReg(Reg_A2,TReg8(n<0?255:0));};
 auto run=[&](unsigned start){memory.set(MemArea_P,0x3f00,0x0bf080);memory.set(MemArea_P,0x3f01,start);dsp.setPC(0x3f00);for(unsigned n=0;n<20000;++n){if(unsigned(dsp.getPC().var)==0x3f02)return true;dsp.execInterpreter();}std::cerr<<"timeout "<<std::hex<<start<<" "<<dsp.getPC().var<<std::dec<<'\n';return false;};
 constexpr std::array<unsigned,24> addresses{{0x54a2f,0x54a2c,0x54a2d,0x54ab3,0x54ab4,0x54ab5,0x5412e,0x545fd,0x54144,0x54143,0x2a,0x2b,0x5413b,0x56267,0x16,0x34,0x4816d,0x4816f,0x46a5a,0x46a5b,0x46a5c,0x46a5d,0x46a5e,0x54a2e}};
 constexpr std::array<unsigned,3> cursorAddresses{{0x54a7a,0x54a8e,0x54aa5}};
 constexpr std::array<unsigned,3> patchAddresses{{0x4a3,0x4a9,0x4aa}};
 constexpr std::array<unsigned,7> physicalOffsets{{0x26,0x18,0x15,0x15,0x16,0x16,0x23}};
 auto values=[](const q::State& s){return std::array<q::Word,24>{{s.override54A2F,s.current54A2C,s.prior54A2D,s.achieved54AB3,s.requested54AB4,s.priorOwners54AB5,s.owners5412E,s.rebuilding545FD,s.cooldown54144,s.changed54143,s.spanY2A,s.exponentY2B,s.target5413B,s.maximum56267,s.unitY16,s.y34,s.x4816D,s.x4816F,s.y46A5A[0],s.y46A5A[1],s.y46A5A[2],s.y46A5A[3],s.y46A5A[4],q::Word(s.scratch54A2E)}};};
 auto physicalValues=[](const q::Physical& p){return std::array<q::Word,7>{{p.x26,p.x18,p.x15,p.y15,p.x16,p.y16,p.x23}};};
 auto space=[](unsigned i){return (i==10||i==11||i==14||i==15||(i>=18&&i<=22))?MemArea_Y:MemArea_X;};
 auto physicalSpace=[](unsigned i){return (i==3||i==5)?MemArea_Y:MemArea_X;};
 auto save=[&](const q::State& s,const q::PhysicalBank& bank){auto a=values(s);for(unsigned i=0;i<a.size();++i)put(space(i),addresses[i],a[i]);for(unsigned i=0;i<3;++i){put(MemArea_X,cursorAddresses[i],q::Word(s.cursors[i]));memory.set(MemArea_P,patchAddresses[i],s.code[i]);}put(MemArea_X,0x49236,q::Word(bank.count));for(unsigned i=0;i<55;++i){auto p=physicalValues(bank.slots[i]);for(unsigned j=0;j<7;++j)put(physicalSpace(j),0x50+i*0x32+physicalOffsets[j],p[j]);}};
 std::uint64_t compared=0;unsigned cases=0;
 auto compare=[&](const q::State& s,const q::PhysicalBank& bank){auto a=values(s);for(unsigned i=0;i<a.size();++i){++compared;const auto actual=get(space(i),addresses[i]);if(actual!=a[i]){std::cerr<<"case "<<cases<<" cell "<<std::hex<<addresses[i]<<std::dec<<" got "<<actual<<" expected "<<a[i]<<'\n';return false;}}for(unsigned i=0;i<3;++i){compared+=2;if(memory.get(MemArea_X,cursorAddresses[i])!=s.cursors[i]||memory.get(MemArea_P,patchAddresses[i])!=s.code[i]){std::cerr<<"cursor/patch case "<<cases<<" index "<<i<<'\n';return false;}}for(unsigned i=0;i<55;++i){auto p=physicalValues(bank.slots[i]);for(unsigned j=0;j<7;++j){++compared;if(get(physicalSpace(j),0x50+i*0x32+physicalOffsets[j])!=p[j]){std::cerr<<"physical case "<<cases<<" slot "<<i<<" field "<<j<<'\n';return false;}}}return true;};
 std::mt19937 rng(410041);auto word=[&](){return q::Word(dsp_lab::sign_extend(rng()&0xffffff,24));};
 auto state=[&](){q::State s;s.override54A2F=0;s.current54A2C=word();s.prior54A2D=word();s.achieved54AB3=q::Word(rng()%4);s.requested54AB4=q::Word(rng()%4);s.priorOwners54AB5=rng()%2?0:word();s.owners5412E=word();s.rebuilding545FD=rng()%2?0:word();s.cooldown54144=rng()%3?0:word();s.changed54143=word();s.exponentY2B=q::Word(6+rng()%4);s.spanY2A=1<<s.exponentY2B;s.target5413B=word();s.maximum56267=word();s.unitY16=1;s.y34=word();s.x4816D=word();s.x4816F=word();for(auto& w:s.y46A5A)w=word();for(auto& w:s.code)w=rng()&0xffffff;for(auto& c:s.cursors)c=rng()&0xfffff;s.scratch54A2E=rng()&0xfffff;return s;};
 auto physical=[&](){q::PhysicalBank b;b.count=1+rng()%55;for(auto& p:b.slots){p={word(),word(),word(),word(),word(),word(),word()};}return b;};
 for(unsigned n=0;n<32768;++n){auto s=state();auto b=physical();const q::Word ordinate=n<3?q::Word(n*0x10000):word();save(s,b);reset();input(ordinate);if(!q::quality(s,b,resources,ordinate)||!run(0x56274)||!compare(s,b))return 1;++cases;}
 for(unsigned n=0;n<32768;++n){auto s=state();auto b=physical();const auto ordinate=q::Word(rng()%0x800000);save(s,b);reset();input(ordinate);q::maximum(s,ordinate);if(!run(0x56268)||!compare(s,b))return 1;++cases;}
 for(unsigned n=0;n<32768;++n){auto s=state();auto b=physical();q::Word coordinate=n%64==0?0:word();if(n%5==0)s.override54A2F=word();if(n%7==0)s.prior54A2D=s.override54A2F?s.override54A2F:coordinate;save(s,b);reset();input(coordinate);q::Owner owner(s,b,resources);if(!owner.load(coordinate)||!run(0x54a35)||!compare(s,b))return 1;++cases;}
 for(unsigned n=0;n<32768;++n){auto s=state();auto b=physical();const auto busy=n%2?0:word();s.achieved54AB3=s.exponentY2B-6;s.cooldown54144=n%4==0?-0x10000:n%4==1?1:n%4==2?0:q::Word(2+rng()%500);save(s,b);put(MemArea_X,0x548d8,busy);reset();q::Owner owner(s,b,resources);if(!owner.finishGlobalService(busy)||!run(0x54ae2)||!compare(s,b))return 1;++cases;}
 // Explicit combined-MACR halfway cases, including an even lower result.
 for(q::Word coordinate:{q::Word(0x104000),q::Word(0x10c000)}) {
  auto tie=state();auto bank=physical();tie.exponentY2B=6;tie.achieved54AB3=0;tie.spanY2A=64;
  tie.override54A2F=0;tie.prior54A2D=-1;tie.rebuilding545FD=0;tie.priorOwners54AB5=0;tie.cooldown54144=0;
  save(tie,bank);reset();input(coordinate);q::Owner owner(tie,bank,resources);
  if(!owner.load(coordinate)||!run(0x54a35)||!compare(tie,bank))return 1;
  std::cout<<"TARGET-TIE "<<coordinate<<" "<<tie.target5413B<<'\n';++cases;
 }
 // Persistent effective-load changes, threshold equality, override and owner changes.
 auto s=state();auto b=physical();s.rebuilding545FD=0;s.priorOwners54AB5=0;s.owners5412E=1;save(s,b);
 for(unsigned n=0;n<8192;++n){const auto& p=resources.profiles[n%3];const auto& row=p.rows[n%p.count];const q::Word coordinate=n%4==0?row.upper:n%4==1?std::max(0,row.upper-1):n%4==2?std::min(0x7fffff,row.upper+1):q::Word(rng()%0x800000);s.override54A2F=n%11==0?0x240000:0;put(MemArea_X,0x54a2f,s.override54A2F);reset();input(coordinate);q::Owner owner(s,b,resources);if(!owner.load(coordinate)||!run(0x54a35)||!compare(s,b))return 1;++cases;}
 std::cout<<"PASS original load/quality owner "<<cases<<" cases "<<compared<<" words maximum error0\n";
}

#include "virion/ti2_canonical_work_gates.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>

namespace {
using namespace dsp56k;
namespace gates=virion::ti2::canonical_work_gates;
namespace compiler=virion::ti2::descriptor_compiler;
using Word=gates::Word;
using Space=gates::Space;
static_assert(!g_useJIT,"Use matching FORCE_INTERPRETER archives");

void require(bool condition,const char* message) {
 if(!condition)throw std::runtime_error(message);
}

struct Entry {unsigned descriptor,constructor,pc,arguments;};
constexpr std::array<Entry,4> entries{{
 {0x54ded,0x54dea,0x54df3,1},{0x54e05,0x54dfe,0x54e0b,3},
 {0x54e68,0x54e61,0x54e6e,3},{0x54ea6,0x54e9a,0x54eac,5}
}};
constexpr unsigned master=0x70000,lowerVoice=0x11000,upperVoice=0x80020;
constexpr unsigned fallPc=0x56798,branchPc=0x56421;
constexpr std::array<unsigned,3> controls{{0x60000,0x60040,0x60080}};

compiler::EmittedNode node(Entry entry) {
 return {entry.descriptor,entry.constructor,master,master+1,entry.arguments,
         compiler::noSource,Word(entry.pc),true,false};
}
} // namespace

int main(int argc,char** argv)try {
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;
 PeripheralsNop low,high;
 Memory memory{validator,0x100000,0x100000,0x20000};
 DSP dsp{memory,&low,&high};
 std::ifstream seed(argv[1]);
 unsigned area,address,value;
 while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 require(seed.eof(),"malformed loader seed");

 const auto get=[&](EMemArea bank,unsigned at){return compiler::b::stored(memory.get(bank,at));};
 const auto put=[&](EMemArea bank,unsigned at,Word word){memory.set(bank,at,compiler::b::bits(word));};
 const auto putX=[&](unsigned at,Word word){put(MemArea_X,at,word);};
 unsigned absent=0xffffffffu;
 const auto read=[&](Space bank,unsigned at)noexcept->std::optional<Word>{
  if(at>=0xc0000||virion::ti2::wave_cache::key(bank,at)==absent)return {};
  return get(bank==Space::x?MemArea_X:MemArea_Y,at);
 };
 const auto setReg=[&](EReg reg,unsigned word){require(dsp.writeReg(reg,TReg24(word)),"bad register write");};
 const auto getReg=[&](EReg reg){TReg24 word;require(dsp.readReg(reg,word),"bad register read");return unsigned(word.var);};
 const auto start=[&](unsigned pc,unsigned r3){
  setReg(Reg_SR,0x300);setReg(Reg_SP,0);
  require(dsp.writeReg(Reg_SC,TReg5(char(0))),"bad SC write");
  for(unsigned i=0;i<8;++i)setReg(EReg(Reg_M0+i),0xffffffu);
  require(dsp.writeReg(Reg_A,TReg56(0))&&dsp.writeReg(Reg_B,TReg56(0)),"bad accumulator write");
  setReg(Reg_N3,0x4321);setReg(Reg_N4,0x1234);setReg(Reg_R3,r3);dsp.setPC(pc);
 };
 const auto stop=[&]{
  unsigned steps=0;
  while(unsigned(dsp.getPC().var)!=fallPc&&unsigned(dsp.getPC().var)!=branchPc&&steps++<40)dsp.execInterpreter();
  require((unsigned(dsp.getPC().var)==fallPc||unsigned(dsp.getPC().var)==branchPc)&&
          !dsp.hasPendingInterrupts(),"gate watchdog or pending interrupt");
  return unsigned(dsp.getPC().var);
 };

 constexpr std::array<Word,16> edge{{-8388608,-8388607,-2097152,-65536,-513,-1,0,0,
                                    1,4,512,513,65536,2097152,8388606,8388607}};
 std::mt19937 random(0x54e9a);
 const auto sample=[&](unsigned i){return i%2?edge[random()%edge.size()]:compiler::b::stored(random()&0xffffffu);};
 auto writes=std::make_unique<gates::Journal>();
 std::uint64_t comparisons=0;
 constexpr unsigned vectors=2048;
 for(const auto entry:entries){
  require(unsigned(get(MemArea_P,entry.descriptor))==entry.pc&&
          unsigned(get(MemArea_P,entry.descriptor+1))==entry.constructor,"original gate descriptor mismatch");
  unsigned taken=0,notTaken=0;
  for(unsigned test=0;test<vectors;++test){
   const unsigned live=test%2?lowerVoice:upperVoice;
   const unsigned r3=live+1,fixup=r3+entry.arguments-1;
   const unsigned fall=fixup+1,target=fixup+2+test%4;
   Word first=sample(test),second=sample(test),third=sample(test),old=sample(test),reload=sample(test);
   const Word frames=Word(1u<<(1+test%9));
   switch(test%8){
   case 0:first=0;second=0;third=0;old=0;break;
   case 1:first=0;second=0;third=0;old=frames+1;break;
   case 2:first=-600;second=100;third=200;old=600;reload=300;break;
   case 3:first=-8388608;second=-8388608;third=-1;old=-8388608;reload=0;break;
   case 4:first=8388607;second=8388607;third=2;old=1;reload=0;break;
   case 5:first=0;second=0;third=0;old=frames;break;
   default:break;
   }
   for(unsigned i=0;i<12;++i){putX(live+i,0);putX(master+i,-444400-int(i));}
   putX(live,Word(entry.pc));
   putX(r3,Word(controls[0]));
   if(entry.arguments==5){
    putX(r3+1,Word(controls[1]));putX(r3+2,Word(controls[2]));putX(r3+3,old);
   }else if(entry.arguments==3)putX(r3+1,old);
   putX(fixup,Word(target-fixup));putX(fall,fallPc);putX(target,branchPc);
   putX(controls[0],first);putX(controls[1],second);putX(controls[2],third);
   putX(0x1fa7,reload);put(MemArea_Y,0x22,frames);

   writes->clear();
   gates::Result result;
   allocation_probe::allocations=0;
   allocation_probe::trackAllocations=true;
   const auto status=gates::process(node(entry),live,r3,read,*writes,result);
   allocation_probe::trackAllocations=false;
   require(status==gates::Status::applied&&allocation_probe::allocations==0,"native gate or allocation failure");
   require(writes->size()==(entry.arguments==1?0u:1u),"gate write count");
   std::array<Word,12> nativeWords{};
   for(unsigned i=0;i<nativeWords.size();++i)nativeWords[i]=writes->latest(live+i).value_or(get(MemArea_X,live+i));
   if(writes->size())require(writes->at(0)->address==fixup-1,"unexpected write address");

   start(entry.pc,r3);
   const auto actual=stop();
   const bool jumped=actual==branchPc;
   jumped?++taken:++notTaken;
   if(result.r3!=getReg(Reg_R3)||result.r5!=getReg(Reg_R5)||result.r5!=actual||
      result.successorRecord!=(jumped?target:fall)||result.jumped!=jumped){
    std::cerr<<"continuation mismatch: constructor "<<std::hex<<entry.constructor<<std::dec<<" vector "<<test<<'\n';
    return 1;
   }
   require(getReg(Reg_N3)==result.n3.value_or(0x4321),"original gate N3 mismatch");
   require(result.n3.has_value()==(entry.constructor==0x54dea),"incorrect N3 ownership");
   require(getReg(Reg_N4)==result.n4.value_or(0x1234),"original gate N4 mismatch");
   require(result.n4.has_value()==(entry.constructor!=0x54dea),"incorrect N4 ownership");
   comparisons+=9;
   for(unsigned i=0;i<nativeWords.size();++i){
    if(nativeWords[i]!=get(MemArea_X,live+i)){
     std::cerr<<"live record mismatch: constructor "<<std::hex<<entry.constructor<<std::dec<<" vector "<<test<<" offset "<<i<<'\n';
     return 1;
    }
    require(get(MemArea_X,master+i)==-444400-int(i),"master record changed");
    comparisons+=2;
   }
   require(get(MemArea_X,controls[0])==first&&get(MemArea_X,controls[1])==second&&
           get(MemArea_X,controls[2])==third&&get(MemArea_X,0x1fa7)==reload&&
           get(MemArea_Y,0x22)==frames,"control or geometry changed");
   comparisons+=5;
  }
  require(taken&&(entry.arguments==1?!notTaken:notTaken>0),"vacuous branch coverage");
  std::cout<<"PASS work gate constructor="<<std::hex<<entry.constructor<<std::dec
           <<" taken="<<taken<<" fallthrough="<<notTaken<<'\n';
 }

 // Missing fallthrough rejects even on a taken conditional. Missing jump
 // destination rejects after the history was staged, rolling back the store.
 constexpr auto conditional=entries[1];
 constexpr unsigned live=upperVoice,r3=live+1,fixup=r3+2,target=fixup+4;
 putX(live,conditional.pc);putX(r3,controls[0]);putX(r3+1,-91);
 putX(fixup,target-fixup);putX(fixup+1,fallPc);putX(target,branchPc);putX(controls[0],91);
 writes->clear();
 require(writes->stage(0x600a0,12345),"initial journal store");
 gates::Result result{0x10000,0x10001,0x10002,true};
 for(unsigned missing:{fixup+1,target}){
  absent=missing;
  require(gates::process(node(conditional),live,r3,read,*writes,result)==gates::Status::missingWord,
          "missing runtime was accepted");
  require(writes->size()==1&&writes->at(0)->address==0x600a0&&writes->at(0)->value==12345&&
          result.successorRecord==0x10000&&result.r3==0x10001&&result.r5==0x10002&&result.jumped,
          "failed gate changed journal or result");
 }
 absent=0xffffffffu;
 for(unsigned i=1;i<writes->capacity();++i)require(writes->stage(0x600a0,Word(i)),"fill capacity");
 require(gates::process(node(conditional),live,r3,read,*writes,result)==gates::Status::capacity&&
         writes->size()==writes->capacity()&&result.r3==0x10001,"capacity rollback");
 std::cout<<"PASS original work gates exact_checks="<<comparisons<<" visits="<<vectors*entries.size()
          <<" max_error=0 rollback=true zero_allocations=true\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}

#include "virion/ti2_canonical_startup.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <memory>
using namespace dsp56k;namespace s=virion::ti2::canonical_startup;namespace cm=virion::ti2::canonical_memory;
int main(int argc,char**argv){try{
 if(argc!=3)return 2;std::cout.setf(std::ios::unitbuf);DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);auto dspStorage=std::make_unique<DSP>(memory,&px,&py);auto& dsp=*dspStorage;auto tiConfig=dsp.getJit().getConfig();tiConfig.aguSupportBitreverse=true;tiConfig.maxDoIterations=32;dsp.getJit().setConfig(tiConfig);
 s::Owner owner;if(owner.freshOsTirusAllocation()!=s::Status::applied)throw std::runtime_error("fresh MMU allocation");
 std::uint64_t freshChecks=0;for(unsigned area=0;area<3;++area)for(unsigned at=0;at<cm::Owner::end;++at){const auto bank=area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y;const auto v=owner.read(bank,at);++freshChecks;if(!v||*v!=s::rc::pointer(memory.get(EMemArea(area),at)))throw std::runtime_error("fresh physical memory mismatch");}
 std::vector<cm::Seed> seeds;{std::ifstream f(argv[1]);unsigned area,at,value;while(f>>std::hex>>area>>at>>value){const auto a=area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y;seeds.push_back({a,at,s::rc::pointer(value)});memory.set(EMemArea(area),at,value);}if(!f.eof())return 2;}
 std::ifstream resourceFile(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(resourceFile),{}};
 if(owner.loadResource(bytes.data(),bytes.size())!=s::Status::applied)throw std::runtime_error("load resource");
 const auto wr=[&](EReg r,unsigned v){if(r==Reg_SC)dsp.writeReg(r,TReg5(v));else dsp.writeReg(r,TReg24(v));};
 const auto run=[&](unsigned entry){wr(Reg_OMR,0x204080);wr(Reg_SR,0x880000);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);dsp.memWriteP(0x1ef2,0xc1ef2);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);if(entry==0x56287){dsp.memWriteP(0x1ef1,0x1ee0);dsp.memWriteP(0x1ee0,0xbf080);dsp.memWriteP(0x1ee1,entry);dsp.memWriteP(0x1ee2,0xc);}dsp.setPC(0x1ef0);unsigned steps=0;if(entry==0x56287){
   while(unsigned(dsp.getPC().var)!=0x562b4&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x562b4)throw std::runtime_error("part prefix checkpoint");
   TReg24 previousLA,previousLC,previousSR;dsp.readReg(Reg_LA,previousLA);dsp.readReg(Reg_LC,previousLC);dsp.readReg(Reg_SR,previousSR);
   // Explicit original DO-entry context. Avoid the interpreter's recursive
   // DO transport, which cannot survive firmware52044 temporarily popping SSH.
   TReg24 savedSP;dsp.readReg(Reg_SP,savedSP);wr(Reg_SP,savedSP.var+1);wr(Reg_SC,savedSP.var+1);wr(Reg_SSH,previousLA.var);wr(Reg_SSL,previousLC.var);wr(Reg_SP,savedSP.var+2);wr(Reg_SC,savedSP.var+2);wr(Reg_SSH,0x562b6);wr(Reg_SSL,previousSR.var);wr(Reg_LA,0x562f9);wr(Reg_SR,previousSR.var|SR_LF);
   for(unsigned iteration=0;iteration<16;++iteration){wr(Reg_LC,16-iteration);dsp.setPC(0x562b6);unsigned bodySteps=0;while(unsigned(dsp.getPC().var)!=0x562fa&&bodySteps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x562fa)throw std::runtime_error("part body checkpoint");}
   TReg24 loopSR,discard,oldLC,oldLA,currentSR;dsp.readReg(Reg_SSL,loopSR);dsp.readReg(Reg_SSH,discard);wr(Reg_SP,savedSP.var+1);wr(Reg_SC,savedSP.var+1);dsp.readReg(Reg_SSL,oldLC);dsp.readReg(Reg_SSH,oldLA);wr(Reg_SP,savedSP.var);wr(Reg_SC,savedSP.var);dsp.readReg(Reg_SR,currentSR);wr(Reg_LA,oldLA.var);wr(Reg_LC,oldLC.var);wr(Reg_SR,(currentSR.var&~(SR_LF|SR_FV))|(loopSR.var&(SR_LF|SR_FV)));dsp.setPC(0x562fa);
  }while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000){dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"entry="<<std::hex<<entry<<" pc="<<unsigned(dsp.getPC().var)<<std::dec<<"\n";throw std::runtime_error("timeout");}};
 std::uint64_t checks=freshChecks;
 const auto compare=[&](const char* phase){unsigned mismatches=0;for(unsigned area=0;area<3;++area)for(unsigned at=0;at<cm::Owner::end;++at){if(at==0x1ef0||at==0x1ef1||at==0x1ef2||(at>=0x1ee0&&at<=0x1ee2))continue;const auto a=area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y;const auto value=owner.read(a,at);if(!value)continue;++checks;const auto actual=s::rc::pointer(memory.get(EMemArea(area),at));if(actual!=*value){if(mismatches++<24)std::cerr<<phase<<" area="<<area<<" at="<<std::hex<<at<<" original="<<actual<<" native="<<*value<<std::dec<<'\n';}}if(mismatches){std::cerr<<"mismatches="<<mismatches<<"\n";throw std::runtime_error("memory mismatch");}};
 compare("loader");if(owner.initializeHeap()!=s::Status::applied)throw std::runtime_error("heap");run(0x53c3b);compare("heap");
 if(owner.initializeControlLeaves()!=s::Status::applied)throw std::runtime_error("leaves");
 for(unsigned entry:{0x51b0bu,0x51dc1u,0x4f6f5u,0x536fbu,0x51983u,0x50c89u,0x50bacu,0x5147eu,0x4fe94u,0x5308du})run(entry);compare("control leaves");
 unsigned attempts=0;if(owner.bootstrapCode(&attempts)!=s::Status::applied)throw std::runtime_error("code bootstrap");run(0x57d5e);compare("code");
 if(owner.bootstrapCompiler()!=s::Status::applied)throw std::runtime_error("compiler bootstrap");run(0x551cc);compare("compiler");
 const auto heap=owner.resourceManager()->heap.data;if(owner.bootstrapCompiler()!=s::Status::applied||owner.bootstrapCode(&attempts)!=s::Status::applied||attempts||heap!=owner.resourceManager()->heap.data)throw std::runtime_error("retained bootstrap");run(0x551cc);run(0x57d5e);compare("retained");
 auto copied=owner;if(copied.resourceManager()->heap.data==heap||copied.resourceManager()->heap.data!=copied.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743))throw std::runtime_error("copy borrow");compare("copy");
 auto moved=std::move(copied);if(copied.loaded()||!moved.heapReady()||moved.resourceManager()->heap.data!=moved.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743))throw std::runtime_error("move borrow");
 std::cout<<"component_checks="<<checks<<"\n";
 if(owner.initializeControlLeaves()!=s::Status::applied)throw std::runtime_error("part control leaves");for(unsigned entry:{0x51b0bu,0x51dc1u,0x4f6f5u,0x536fbu,0x51983u,0x50c89u,0x50bacu,0x5147eu,0x4fe94u,0x5308du})run(entry);
 if(owner.initializeVoiceTemplates()!=s::Status::applied)throw std::runtime_error("voice prototypes");run(0x52f46);compare("voice prototypes");
 s::Owner::PartBootstrapContext partContext;partContext.snapshotRegisters.m0=-1;partContext.snapshotRegisters.m1=-1;partContext.snapshotRegisters.m4=-1;partContext.snapshotRegisters.m5=-1;partContext.count=2;partContext.returnPCs[0]=0x1ef2;partContext.returnPCs[1]=0x1ee2;
 if(owner.initializeParts(partContext)!=s::Status::applied)throw std::runtime_error("part bootstrap native");run(0x56287);compare("part bootstrap");
 // Full resource dispatcher uses genuine JIT MMU invalid-address scratch.
 for(const auto& seed:seeds){const auto area=seed.area==cm::Area::p?MemArea_P:seed.area==cm::Area::x?MemArea_X:MemArea_Y;if(area==MemArea_P||seed.address>=0x20000)dsp.memWriteP(seed.address,s::rc::address(seed.value));else memory.set(area,seed.address,s::rc::address(seed.value));}
 std::cout<<"resource_reload=1\n";if(owner.load(seeds.data(),seeds.size())!=s::Status::applied||owner.initializeResources(0)!=s::Status::applied)throw std::runtime_error("resource dispatcher native");
 std::cout<<"resource_native=1\n";wr(Reg_OMR,0x204080);wr(Reg_SR,0x880000);wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_R3,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
 dsp.memWriteP(0x1ef2,0xc1ef2);dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x53871);dsp.setPC(0x1ef0);
 unsigned jitSteps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&jitSteps++<2000000){const auto pc=unsigned(dsp.getPC().var);if(pc>=0x5c422&&pc<=0x5c47d){dsp.getJit().checkModeChange();if(!dsp.getJitEntries()[unsigned(dsp.getPC().var)])dsp.getJit().destroyAllBlocks();dsp.execJit();}else dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("resource dispatcher JIT timeout");compare("resource dispatcher");
 for(auto area:{MemArea_P,MemArea_X,MemArea_Y})for(unsigned alias:{0x1f0000u,0x8f0000u,0xff0000u}){++checks;const auto original=s::rc::pointer(memory.getMemAreaPtr(area)[alias]);const auto native=owner.readDsp(cm::Area::x,alias);if(!native||*native!=original){std::cerr<<"invalid scratch original="<<original<<" native="<<(native?*native:-999)<<'\n';throw std::runtime_error("invalid scratch mismatch");}}
 auto resourceCopy=owner;if(resourceCopy.readDsp(cm::Area::y,0x8f0000)!=owner.readDsp(cm::Area::p,0x8f0000)||resourceCopy.resourceManager()->heap.data==owner.resourceManager()->heap.data)throw std::runtime_error("resource copy");
 std::cout<<"PASS loader, actual heap/control leaves, code/compiler cold+retained, rebound copied/moved ownership exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

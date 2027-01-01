#include "virion/engine.hpp"
#include "dsp56kEmu/dsp.h"
#include "../../tests/allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;namespace s=virion::ti2::canonical_esai_irq;
using Commands=dsp_lab::runtime::FixedWriteJournal<int,unsigned,16>;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Commands commands;virion::ti2::canonical_bus::Peripherals portInputs;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value&31u))):dsp.writeReg(reg,TReg24(value&0xffffffu));if(!ok)throw std::runtime_error("register write");};
 const auto reg=[&](EReg rr){TReg24 value;if(!dsp.readReg(rr,value))throw std::runtime_error("register read");return unsigned(value.var);};
 const auto regs=[&](){s::Registers v;TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);v.a=dsp_lab::sign_extend(a.var,56);v.b=dsp_lab::sign_extend(b.var,56);for(unsigned i=0;i<8;++i){v.r[i]=reg(EReg(Reg_R0+i));v.n[i]=reg(EReg(Reg_N0+i));v.m[i]=reg(EReg(Reg_M0+i));}v.x0=s::Word(dsp_lab::sign_extend(reg(Reg_X0),24));v.x1=s::Word(dsp_lab::sign_extend(reg(Reg_X1),24));v.y0=s::Word(dsp_lab::sign_extend(reg(Reg_Y0),24));v.y1=s::Word(dsp_lab::sign_extend(reg(Reg_Y1),24));return v;};
 std::vector<int>x(0xc0000),y(0x20000),p(0x20000);auto writes=std::make_unique<virion::ti2::program_context::Journal>();auto engine=std::make_unique<virion::Engine>();
 const auto snapshot=[&](){for(unsigned at=0;at<x.size();++at)x[at]=get(MemArea_X,at);for(unsigned at=0;at<y.size();++at){y[at]=get(MemArea_Y,at);p[at]=get(MemArea_P,at);}};
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(at>=0xffff80)return portInputs.read(area,at);if(at>=x.size())return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 std::mt19937 rng(520120);const auto word=[&](){return int(dsp_lab::sign_extend(rng()&0xffffffu,24));};
 std::array<TWord,4> rxX{},rxY{};std::array<TWord,6> txX{},txY{};unsigned frameX=0,frameY=0,daxFrames=0;TWord daxA=0,daxB=0;
 px.getEsai().setReadRxCallback([&](std::uint64_t&,dsp56k::Esai::RxFrame& frame){frame.resize(1);frame[0]=rxX;});
 py.getEsai().setReadRxCallback([&](std::uint64_t&,dsp56k::Esai::RxFrame& frame){frame.resize(1);frame[0]=rxY;});
 px.getEsai().setWriteTxCallback([&](std::uint64_t&,const dsp56k::Esai::TxFrame& frame){if(frame.size()!=1)throw std::runtime_error("X frame geometry");txX=frame[0];++frameX;});
 py.getEsai().setWriteTxCallback([&](std::uint64_t&,const dsp56k::Esai::TxFrame& frame){if(frame.size()!=1)throw std::runtime_error("Y frame geometry");txY=frame[0];++frameY;});
 px.getDAX().setCallbackTx([&](TWord a,TWord b,TWord){daxA=a;daxB=b;++daxFrames;});
 const auto queued=[&](){return dsp.hasPendingExternalInterrupts()||dsp.hasPendingInterrupt(0,0xffffff);};
 std::uint64_t checks=0,portCommands=0;unsigned wrapped=0;
 const auto equal=[&](const char* stage,unsigned n,unsigned at,std::int64_t expected,std::int64_t actual){++checks;if(expected!=actual){std::cerr<<stage<<" case="<<n<<" at="<<std::hex<<at<<" native="<<expected<<" original="<<actual<<std::dec<<'\n';throw std::runtime_error("mismatch");}};
 const std::array<unsigned,7> entries{{0xd1f,0xd3f,0xd5e,0x52012,0x52019,0x5201b,0x52026}};
 for(unsigned n=0;n<448;++n){
  wr(Reg_SR,0x300|(n&255));wr(Reg_SP,0);wr(Reg_SC,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x600+i*3);wr(EReg(Reg_N0+i),rng());wr(EReg(Reg_M0+i),0xffffff);}wr(Reg_M7,n%2?0x1fff:0xffffff);wr(Reg_N7,n&2?16:32);wr(Reg_R7,n%4?0x4bff8:0x4a000);for(auto rr:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1})wr(rr,rng());dsp.writeReg(Reg_A,TReg56((std::uint64_t(rng())<<24)^rng()));dsp.writeReg(Reg_B,TReg56((std::uint64_t(rng())<<24)^rng()));
  put(MemArea_X,0x17,n%4?0x4bff8:0x4a000);put(MemArea_Y,0x520b8,word());put(MemArea_Y,0x520cb,word());for(unsigned at=0x4a000;at<0x4c100;++at)put(MemArea_Y,at,word());
  px.getEsaiClock().setEnabled(false);px.getEsai().writeTransmitControlRegister(0);py.getEsai().writeTransmitControlRegister(0);px.getEsai().writeReceiveControlRegister(0);py.getEsai().writeReceiveControlRegister(0);
  px.getEsai().writeTransmitClockControlRegister(0);px.getEsai().writeReceiveClockControlRegister(0);py.getEsai().writeTransmitClockControlRegister(0);py.getEsai().writeReceiveClockControlRegister(0);
  px.getEsai().writeTSMA(1);px.getEsai().writeTSMB(0);px.getEsai().writeRSMA(1);px.getEsai().writeRSMB(0);py.getEsai().writeTSMA(1);py.getEsai().writeTSMB(0);py.getEsai().writeRSMA(1);py.getEsai().writeRSMB(0);
  px.getEsai().writeTransmitControlRegister(0x7d1c|(n%7==3&&n&1?0x800000:0));py.getEsai().writeTransmitControlRegister(0x7d03);px.getEsai().writeReceiveControlRegister(0x7d01);py.getEsai().writeReceiveControlRegister(0x7d03);
  for(unsigned channel=2;channel<=4;++channel)px.getEsai().writeTX(channel,0);for(unsigned channel=0;channel<2;++channel)py.getEsai().writeTX(channel,0);
  // The concrete peripheral prelude refreshes DAX clocks from EsaiClock on
  // every instruction. Establish this fixture's nonzero core clock through
  // PCTL, then select core/1024 with serial ticks still stopped. This is a
  // declared device fixture, not a claim about the booted board's clocks.
  px.getEsaiClock().setPCTL(1);
  px.getDAX().reset();px.getDAX().setClocks(px.getEsaiClock().getSpeedInHz(),px.getEsaiClock().getExternalClockFrequency());px.getDAX().write(DAX::PRRD,1);px.getDAX().write(DAX::PCRD,1);px.getDAX().write(DAX::XCTR,0);daxFrames=0;
  for(unsigned i=0;i<4;++i){rxX[i]=unsigned(word())&0xffffffu;rxY[i]=unsigned(word())&0xffffffu;}px.getEsai().execRX();py.getEsai().execRX();
  px.getEsai().writestatusRegister(unsigned(word())&0xffffffu);py.getEsai().writestatusRegister(unsigned(word())&0xffffffu);
  const auto signedWord=[](unsigned value){return int(dsp_lab::sign_extend(value&0xffffffu,24));};
  std::array<virion::ti2::canonical_bus::Seed,6> seeds{{{s::Space::x,0xffffa8,signedWord(rxX[0])},{s::Space::x,0xffffb3,signedWord(px.getEsai().readStatusRegister())},{s::Space::x,0xffffb5,signedWord(px.getEsai().readTransmitControlRegister())},{s::Space::y,0xffff93,signedWord(py.getEsai().readStatusRegister())},{s::Space::y,0xffff88,signedWord(rxY[0])},{s::Space::y,0xffff89,signedWord(rxY[1])}}};
  if(portInputs.prepareActual(seeds.data(),seeds.size())!=virion::ti2::canonical_bus::Status::applied||queued())throw std::runtime_error("declared device port fixture");
  const unsigned entry=entries[n%entries.size()];put(MemArea_P,0x1e00,0xbf080);put(MemArea_P,0x1e01,int(entry));dsp.setPC(0x1e00);while(unsigned(dsp.getPC().var)!=entry)dsp.execInterpreter();
  s::ReturnStack stack;stack.size=1;stack.top[0]=reg(Reg_SSH);const auto status=reg(Reg_SSL);snapshot();auto native=regs();writes->clear();commands.clear();s::Return returned;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=engine->processTI2CanonicalEsaiInterrupt(entry,native,read,*writes,&stack,status,returned);allocation_probe::trackAllocations=false;
  if(result!=s::Status::applied||allocation_probe::allocations){std::cerr<<"native rejected n="<<n<<" status="<<unsigned(result)<<'\n';throw std::runtime_error("native rejected");}
  Commands predicted;
  for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);if((e.address&0xffffff)>=0xffff80){if(!predicted.stage(e.address,e.value))throw std::runtime_error("predicted capacity");}else (e.address&0x1000000?y:x)[e.address&0xffffff]=e.value;}
  std::array<unsigned,16> order{};unsigned orderSize=0;std::optional<int> acknowledged,disabled;
  const auto portAt=[](unsigned pc){switch(pc){case 0xd2c:case 0xd50:case 0xd66:return 0xffffa2u;case 0xd2d:case 0xd67:return 0xffffd2u;case 0xd31:case 0xd54:case 0xd68:return 0xffffa3u;case 0xd35:case 0xd4c:case 0xd69:return 0xffffa4u;case 0x52017:return 0xffffb5u;case 0x52019:return 0xffffb3u;case 0x5202b:return 0x1ffff80u;case 0x5202c:return 0x1ffff81u;default:return 0u;}};
  for(unsigned i=0;unsigned(dsp.getPC().var)!=0x1e02;++i){if(i==100000)throw std::runtime_error("reference timeout");const auto address=portAt(dsp.getPC().var);if(address){if(orderSize==order.size())throw std::runtime_error("port order capacity");order[orderSize++]=address;}dsp.execInterpreter();if(address==0xffffb3)acknowledged=signedWord(px.getEsai().readStatusRegister());if(address==0xffffb5)disabled=signedWord(px.getEsai().readTransmitControlRegister());}
  frameX=frameY=0;px.getEsai().execTX();py.getEsai().execTX();if(frameX!=1||frameY!=1||queued()){std::cerr<<"frame capture case="<<n<<" X="<<frameX<<" Y="<<frameY<<" queued="<<queued()<<" WC="<<px.getEsai().getTxWordCount()<<'/'<<py.getEsai().getTxWordCount()<<" frames="<<px.getEsai().getTxFrameCounter()<<'/'<<py.getEsai().getTxFrameCounter()<<'\n';throw std::runtime_error("actual device frame capture");}
  bool wroteDax=false;for(unsigned i=0;i<orderSize;++i)wroteDax=wroteDax||order[i]==0xffffd2;
  if(daxFrames)throw std::runtime_error("early DAX frame");if(wroteDax){px.getDAX().write(DAX::XADRB,0x12345);dsp.fastForward(0x10000,0x10000);px.getDAX().exec();if(daxFrames!=1||daxB!=0x12345||queued())throw std::runtime_error("DAX payload capture");}
  for(unsigned i=0;i<orderSize;++i){const auto address=order[i];int value=0;if(address>=0xffffa2&&address<=0xffffa4)value=signedWord(txX[address-0xffffa0]);else if(address==0xffffd2)value=signedWord(daxA);else if(address==0xffffb3){if(!acknowledged)throw std::runtime_error("lost acknowledgement");value=*acknowledged;}else if(address==0xffffb5){if(!disabled)throw std::runtime_error("lost disable");value=*disabled;}else if(address==0x1ffff80||address==0x1ffff81)value=signedWord(txY[address-0x1ffff80]);else throw std::runtime_error("unobserved original port");if(!commands.stage(address,value))throw std::runtime_error("device command capacity");}
  equal("port count",n,entry,predicted.size(),commands.size());for(unsigned i=0;i<commands.size();++i){equal("port address",n,i,predicted.at(i)->address,commands.at(i)->address);equal("port word",n,i,predicted.at(i)->value,commands.at(i)->value);}portCommands+=commands.size();
  const auto actual=regs();for(unsigned i=0;i<8;++i){equal("R",n,i,native.r[i],actual.r[i]);equal("N",n,i,native.n[i],actual.n[i]);equal("M",n,i,native.m[i],actual.m[i]);}if(native.r[7]<0x4bff8)++wrapped;
  equal("X0",n,entry,native.x0,actual.x0);equal("X1",n,entry,native.x1,actual.x1);equal("Y0",n,entry,native.y0,actual.y0);equal("Y1",n,entry,native.y1,actual.y1);equal("A",n,entry,native.a,actual.a);equal("B",n,entry,native.b,actual.b);
  equal("return PC",n,entry,returned.pc,dsp.getPC().var);equal("saved SR",n,entry,returned.savedStatus,reg(Reg_SR));equal("SP",n,0,0,reg(Reg_SP));TReg5 sc;dsp.readReg(Reg_SC,sc);equal("SC",n,0,0,sc.var);equal("LA",n,0,0x12345,reg(Reg_LA));equal("LC",n,0,7,reg(Reg_LC));
  for(unsigned at=0;at<x.size();++at)equal("X",n,at,x[at],get(MemArea_X,at));for(unsigned at=0;at<y.size();++at){equal("Y",n,at,y[at],get(MemArea_Y,at));equal("P",n,at,p[at],get(MemArea_P,at));}
 }
 if(!portCommands||!wrapped)throw std::runtime_error("missing ESAI CPU branch");
 std::cout<<"PASS native ESAI CPU bodies with declared device RX snapshots and actual TX frame capture, exact ordered peripheral commands, original executed caller/RTI frame and full physical RAM/registers; no clock/event/IRQ admission claimed scenarios=448 port_commands="<<portCommands<<" exact_checks="<<checks<<" native_allocations=0 max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}

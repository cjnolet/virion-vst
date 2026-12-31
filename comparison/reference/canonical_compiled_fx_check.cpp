#include "virion/engine.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
#ifdef DSP56K_FORCE_INTERPRETER
static_assert(!g_useJIT,"Use matching FORCE_INTERPRETER archives");
#endif
namespace g=virion::ti2::canonical_graph_construction;namespace b=virion::ti2::source_bindings;
int main(int argc,char**argv){auto engine=std::make_unique<virion::Engine>();try{
 if(argc!=3)return 2;std::ifstream resourceFile(argv[2],std::ios::binary);std::vector<unsigned char> resourceBytes{std::istreambuf_iterator<char>(resourceFile),{}};const auto sources=b::Resources::parse(resourceBytes.data(),resourceBytes.size());if(!sources)return 2;
 DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream file(argv[1]);unsigned area,at,value;while(file>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);if(!file.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,int value){if(area==MemArea_P)dsp.memWriteP(at,unsigned(value)&0xffffffu);else memory.set(area,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned at){return int(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};const auto reg=[&](EReg reg){TReg24 value;dsp.readReg(reg,value);return unsigned(value.var);};
 std::vector<int> initialX(0xc0000),initialP(0x20000),beforeX(0xc0000),beforeY(0x20000),beforeP(0x20000),expectedX(0xc0000),expectedY(0x20000),expectedP(0x20000);
 for(unsigned at=0;at<initialX.size();++at)initialX[at]=get(MemArea_X,at);for(unsigned at=0;at<initialP.size();++at)initialP[at]=get(MemArea_P,at);
 std::mt19937 random(985513);const auto word=[&](){return int(dsp_lab::sign_extend(random()&0xffffffu,24));};std::uint64_t checks=0,scenarios=0,hotStores=0,cacheMissCases=0,fxVisits=0;std::array<unsigned,3> preparedGraphs{};
 auto plan=std::make_unique<g::Plan>();auto journal=std::make_unique<virion::ti2::wave_cache::Writes>();
 const auto writable=[](unsigned at){return at<0xc0000;};
 for(unsigned test=0;test<256;++test){
  for(unsigned at=0x4f000;at<0x60000;++at)put(MemArea_X,at,initialX[at]);for(unsigned at=0x124c;at<0x1c02;++at)put(MemArea_P,at,initialP[at]);
  const unsigned rows=1+test%4;for(unsigned i=0;i<192;++i){put(MemArea_X,0x53983+2*i,int(0x80000+i*0x8000));put(MemArea_X,0x53984+2*i,i+1==rows?0x6000:64+int(random()%128));}
  put(MemArea_X,0x53981,0);put(MemArea_X,0x53982,0);put(MemArea_X,0x53b03,0x53983);put(MemArea_X,0x53b04,int(0x53983+2*rows));put(MemArea_X,0x53b05,0x53b03);put(MemArea_X,0x53b06,0x20000);
  put(MemArea_X,0x57d05,0x57cfd);put(MemArea_X,0x57d06,0x57cff);put(MemArea_X,0x57cfd,test%3==0?0x78000:0x124c);put(MemArea_X,0x57cfe,test%3==2?0:0x9b4);
  put(MemArea_X,0x54dba,0x74000);put(MemArea_X,0x54dbb,0x74000);put(MemArea_X,0x54dbc,0x74800);put(MemArea_X,0x57da3,0xc00);put(MemArea_X,0x1f4e,0);
  put(MemArea_X,0x1f04,0x10000);put(MemArea_X,0x1f03,0);put(MemArea_Y,0x16,1);put(MemArea_Y,0x2c,word());put(MemArea_Y,0x17,std::array<int,8>{{0,1,-1,0x10000,0x3fffff,-0x400000,0x7fffff,-0x800000}}[test/32]);
  const unsigned owner=0x6f900+(test%8)*0x40;const int identity=0x100000+int(test%64)*0x10000;put(MemArea_X,0x54132,int(owner));put(MemArea_X,0x1f3a,identity);
  for(unsigned at=0x56523;at<0x56634;++at){const auto token=unsigned(initialX[at])&0xffffffu;
   if(token==0x454d56||token==0x454d61){put(MemArea_X,unsigned(initialX[at+1])&0xffffffu,test&4?1:0);put(MemArea_X,unsigned(initialX[at+2])&0xffffffu,test&8?-1:0);}
   if(token==0x457dfb){const auto table=unsigned(initialX[at+3])&0xffffffu;const unsigned choice=table==0x567c9?(test/9)%8:table==0x57c74?test%9:test%2;put(MemArea_X,unsigned(initialX[at+1])&0xffffffu,int(choice<<16));put(MemArea_X,unsigned(initialX[at+2])&0xffffffu,0x10000);}
  }
  constexpr unsigned gainDescriptor=0x5ee5f;const auto* gainSpec=virion::ti2::canonical_fx_code::spec(gainDescriptor+6);if(!gainSpec)throw std::runtime_error("missing native gain ABI");
  const unsigned controlAddress=0x6c000,inputAddress=test%4==0?controlAddress:0x6c001,outputAddress=test%4==1?inputAddress:test%4==2?controlAddress:0x6c002;
  put(MemArea_X,controlAddress,std::array<int,8>{{0,0x400000,-0x800000,0x7fffff,0x100000,-0x100000,0x300000,-0x300000}}[(test/4)%8]);put(MemArea_X,inputAddress,word());put(MemArea_X,outputAddress,word());
  put(MemArea_X,0x71000,int(gainDescriptor));put(MemArea_X,0x71001,int(controlAddress));put(MemArea_X,0x71002,int(inputAddress));put(MemArea_X,0x71003,int(outputAddress));put(MemArea_X,0x71004,int(g::compiler::terminator));
  const bool controlPhase=test&1;const auto phase=controlPhase?g::Phase::control5513D:g::Phase::audio55177;
  put(MemArea_X,0x1f63,0x71000);put(MemArea_X,0x1f66,0x71000);put(MemArea_X,0x1f69,0x71000);
  wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(char(0))))throw std::runtime_error("SC write width");for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),random()&0xffffffu);wr(EReg(Reg_N0+i),random()&0xffffffu);wr(EReg(Reg_M0+i),0xffffff);}wr(Reg_M1,std::array<unsigned,4>{{0xffffff,7,0x8007,0x80ffff}}[(test/8)%4]);wr(Reg_X0,unsigned(word()));wr(Reg_X1,unsigned(word()));wr(Reg_Y0,unsigned(word()));wr(Reg_Y1,unsigned(word()));dsp.writeReg(Reg_A,TReg56((std::uint64_t(random())<<24)^random()));dsp.writeReg(Reg_B,TReg56((std::uint64_t(random())<<24)^random()));
  g::Registers input;for(unsigned i=0;i<8;++i){input.r[i]=reg(EReg(Reg_R0+i));input.n[i]=reg(EReg(Reg_N0+i));input.m[i]=reg(EReg(Reg_M0+i));}input.x0=b::stored(reg(Reg_X0));input.x1=b::stored(reg(Reg_X1));input.y0=b::stored(reg(Reg_Y0));input.y1=b::stored(reg(Reg_Y1));TReg56 wide;dsp.readReg(Reg_A,wide);input.a=dsp_lab::sign_extend(wide.var,56);dsp.readReg(Reg_B,wide);input.b=dsp_lab::sign_extend(wide.var,56);
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,controlPhase?0x5513d:0x55177);
  for(unsigned address=0;address<beforeX.size();++address)beforeX[address]=get(MemArea_X,address);for(unsigned address=0;address<beforeY.size();++address){beforeY[address]=get(MemArea_Y,address);beforeP[address]=get(MemArea_P,address);}expectedX=beforeX;expectedY=beforeY;expectedP=beforeP;
  std::array<unsigned,32> readTrace{};unsigned traceCount=0;
  const auto read=[&](g::Space area,unsigned address)->std::optional<int>{if(area==g::Space::x)readTrace[traceCount++%readTrace.size()]=address;if(address>=0xc0000)return {};return area==g::Space::x||address>=0x20000?beforeX[address]:beforeY[address];};
  *plan={};if(!plan->initialize(owner,identity))throw std::runtime_error("plan init");journal->clear();auto native=input;virion::ti2::program_code::Programs programs;
  const auto result=engine->constructTI2CanonicalGraph(phase,*sources,*plan,native,programs,read,writable,writable,*journal);if(!result){std::cerr<<"native test="<<test<<" status="<<int(result.status)<<" compiler="<<int(result.compilerStatus)<<" code="<<int(result.codeStatus)<<'\n';for(unsigned i=0;i<readTrace.size();++i){const auto cell=readTrace[(traceCount+i)%readTrace.size()];std::cerr<<std::hex<<cell<<":"<<(cell<beforeX.size()?beforeX[cell]:0)<<" ";}std::cerr<<'\n';return 1;}
  if(test%3==2)++cacheMissCases;hotStores+=programs.stores;

  
  for(std::size_t i=0;i<journal->size();++i){const auto e=*journal->at(i);const unsigned area=e.address>>24,address=e.address&0xffffffu;if(area==2)expectedP.at(address)=e.value;else if(area==1)expectedY.at(address)=e.value;else expectedX.at(address)=e.value;}
  dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<2000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"watchdog test="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 1;}
  const auto check=[&](EMemArea area,unsigned address,int predicted){++checks;const auto actual=get(area,address);if(actual!=predicted){std::cerr<<"memory test="<<test<<" area="<<unsigned(area)<<" at="<<std::hex<<address<<" native="<<predicted<<" original="<<actual<<'\n';throw std::runtime_error("memory mismatch");}};
  for(unsigned address=0;address<expectedX.size();++address)check(MemArea_X,address,expectedX[address]);for(unsigned address=0;address<expectedY.size();++address){check(MemArea_Y,address,expectedY[address]);check(MemArea_P,address,expectedP[address]);}
  for(unsigned i=0;i<8;++i){const std::array<unsigned,3> predicted{{native.r[i],native.n[i],native.m[i]}},actual{{reg(EReg(Reg_R0+i)),reg(EReg(Reg_N0+i)),reg(EReg(Reg_M0+i))}};for(unsigned j=0;j<3;++j){++checks;if(predicted[j]!=actual[j]){std::cerr<<"register test="<<test<<" kind="<<j<<" index="<<i<<" native="<<std::hex<<predicted[j]<<" original="<<actual[j]<<'\n';return 1;}}}
  const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};const std::array<EReg,4> ids{{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1}};for(unsigned i=0;i<4;++i){++checks;const auto actual=b::stored(reg(ids[i]));if(data[i]!=actual){std::cerr<<"data test="<<test<<" index="<<i<<" native="<<std::hex<<data[i]<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){++checks;dsp.readReg(i?Reg_B:Reg_A,wide);const auto actual=dsp_lab::sign_extend(wide.var,56),predicted=i?native.b:native.a;if(actual!=predicted){std::cerr<<"acc test="<<test<<" index="<<i<<" native="<<std::hex<<predicted<<" original="<<actual<<'\n';return 1;}}

  const auto readNative=[&](g::Space area,unsigned address)->std::optional<int>{if(address>=0xc0000)return {};return area==g::Space::x||address>=0x20000?expectedX[address]:expectedY[address];};
  const auto codeNative=[&](unsigned address)->std::optional<int>{if(address>=0xc0000)return {};return address>=0x20000?expectedX[address]:expectedP[address];};
  const auto authentic=[&](unsigned address)->std::optional<int>{if(address>=initialX.size())return {};return initialX[address];};
  for(unsigned graph=controlPhase?0:2;graph<(controlPhase?2u:3u);++graph){
#ifdef VIRION_COMPILED_FX_PROGRAM_FRAME
   if(graph==1)continue;
   // Author the actual supervisor inputs on both independent banks. Native
   // results never repair the original retained constructor/graph state.
   const auto author=[&](g::Space area,unsigned at,int value){if(area==g::Space::x||at>=0x20000)expectedX.at(at)=value;else expectedY.at(at)=value;put(area==g::Space::x?MemArea_X:MemArea_Y,at,value);};
   const auto x=[&](unsigned at,int value){author(g::Space::x,at,value);};
   const auto y=[&](unsigned at,int value){author(g::Space::y,at,value);};
   x(0x54147,test&8?1:0);x(0x1f3b,std::array<int,4>{{0x10000,0x40000,0x50000,-1}}[test%4]);y(0x53eba,test&2?1:0);
   for(unsigned at=0x1f72;at<=0x1f75;++at)x(at,word());for(unsigned at:std::array<unsigned,4>{{0x53eb7,0x53eb8,0x53ec0,0x53ec4}})y(at,word());
   x(0x1f6e,word());x(0x1f6d,test&4?1:0);x(0x5412d,int(test*77));y(0x16,1);y(0x29,int(test%64));y(0x48,6);
   x(0x1f4f,word());x(0x55c5e,word());x(0x53c5d,0);x(0x1f55,word());x(0x1f57,word());x(0x548de,int(test*43));
   for(unsigned retainedFrame=0;retainedFrame<4;++retainedFrame){
#endif
   constexpr std::array<unsigned,3> continuations{{0xe1e,0xf60,0xe85}};const unsigned continuation=continuations[graph];
   virion::ti2::canonical_fx_code::Bindings bindings;unsigned fxEntry=0;virion::ti2::program_context::Journal frame;
   const auto admitted=engine->prepareTI2CanonicalFXBindings(*plan,graph,continuation,readNative,codeNative,authentic,frame,bindings,fxEntry);
   if(!admitted||bindings.size()!=1){std::cerr<<"admission test="<<test<<" graph="<<graph<<" status="<<unsigned(admitted.status)<<" endpoint="<<std::hex<<admitted.endpoint<<" entry="<<fxEntry<<" owner="<<expectedX[0x54132]<<" identity="<<expectedX[0x1f3a]<<" nodes="<<std::dec<<plan->graphs[graph].nodeCount<<"\n";for(unsigned j=0;j<plan->graphs[graph].nodeCount;++j){const auto& n=plan->graphs[graph].nodes[j];std::cerr<<std::hex<<"node desc="<<n.descriptor<<" ctor="<<n.constructor<<" record="<<n.record<<" args="<<n.arguments<<" count="<<n.count<<" runtime="<<n.runtime<<" stop="<<n.stop<<"\n";}if(admitted.endpoint<0xc0000)std::cerr<<"actual code="<<codeNative(admitted.endpoint).value_or(0)<<" source first="<<authentic(gainSpec->source).value_or(0)<<"\n";throw std::runtime_error("compiled FX admission");}
   auto fx=native;fx.r[3]=plan->graphs[graph].nodes[0].arguments;fx.r[5]=fxEntry;
   virion::ti2::canonical_registers::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
#ifdef VIRION_COMPILED_FX_PROGRAM_FRAME
   fx.r[7]=0x4a800+test;
   const auto frameEntry=graph==0?virion::ti2::canonical_program_fx::Entry::controlE04:virion::ti2::canonical_program_fx::Entry::audioE65;
   const auto processed=engine->processTI2CanonicalProgramFX(frameEntry,*plan,0,fx,readNative,codeNative,authentic,frame,&stack,0x13579,1);
   if(!processed){std::cerr<<"frame native test="<<test<<" graph="<<graph<<" frame="<<retainedFrame<<" status="<<unsigned(processed.status)<<" endpoint="<<std::hex<<processed.endpoint<<'\n';throw std::runtime_error("compiled FX program frame");}
#else
   const auto processed=engine->processTI2CanonicalFXGraph(fxEntry,continuation,0,fx,readNative,frame,&stack,0x13579,1,&bindings);
   if(!processed||processed.nodes!=1)throw std::runtime_error("compiled FX processing");
#endif
   for(std::size_t i=0;i<frame.size();++i){const auto& e=*frame.at(i);const unsigned area=e.address>>24,address=e.address&0xffffffu;if(area==2)expectedP.at(address)=e.value;else if(area==1)expectedY.at(address)=e.value;else expectedX.at(address)=e.value;}
   // Independent reference RAM retains the actual constructor output. Only
   // authored entry registers/trampoline are set; no native result is copied.
   auto actualEntry=native;actualEntry.r[3]=plan->graphs[graph].nodes[0].arguments;actualEntry.r[5]=fxEntry;
   wr(Reg_SR,0);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("SC width");wr(Reg_LA,0x13579);wr(Reg_LC,0x17);
   for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),actualEntry.r[i]);wr(EReg(Reg_N0+i),actualEntry.n[i]);wr(EReg(Reg_M0+i),actualEntry.m[i]);}
   wr(Reg_X0,unsigned(actualEntry.x0));wr(Reg_X1,unsigned(actualEntry.x1));wr(Reg_Y0,unsigned(actualEntry.y0));wr(Reg_Y1,unsigned(actualEntry.y1));dsp.writeReg(Reg_A,TReg56(std::uint64_t(actualEntry.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(actualEntry.b)&0xffffffffffffffULL));
#ifdef VIRION_COMPILED_FX_PROGRAM_FRAME
   actualEntry.r[7]=0x4a800+test;wr(Reg_R7,actualEntry.r[7]);
   const unsigned originalEntry=unsigned(frameEntry),originalStop=0x1ef2,originalDepth=0;
#else
   const unsigned originalEntry=fxEntry,originalStop=continuation,originalDepth=1;
#endif
   dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,originalEntry);expectedP[0x1ef0]=0xbf080;expectedP[0x1ef1]=int(originalEntry);
   dsp.setPC(0x1ef0);unsigned fxSteps=0;while(unsigned(dsp.getPC().var)!=originalStop&&fxSteps++<10000)dsp.execInterpreter();
   TReg5 sc;if(unsigned(dsp.getPC().var)!=originalStop||!dsp.readReg(Reg_SC,sc)||sc.var!=originalDepth||reg(Reg_LA)!=0x13579||reg(Reg_LC)!=0x17||dsp.hasPendingInterrupts())throw std::runtime_error("compiled FX reference boundary");
   for(unsigned address=0;address<expectedX.size();++address)check(MemArea_X,address,expectedX[address]);for(unsigned address=0;address<expectedY.size();++address){check(MemArea_Y,address,expectedY[address]);check(MemArea_P,address,expectedP[address]);}
   for(unsigned i=0;i<8;++i){const std::array<unsigned,3> predicted{{fx.r[i],fx.n[i],fx.m[i]}},actual{{reg(EReg(Reg_R0+i)),reg(EReg(Reg_N0+i)),reg(EReg(Reg_M0+i))}};for(unsigned j=0;j<3;++j){++checks;if(predicted[j]!=actual[j])throw std::runtime_error("compiled FX address register");}}
   const std::array<int,4> data{{fx.x0,fx.x1,fx.y0,fx.y1}};for(unsigned i=0;i<4;++i){++checks;if(data[i]!=b::stored(reg(EReg(Reg_X0+i))))throw std::runtime_error("compiled FX data register");}
   for(unsigned i=0;i<2;++i){++checks;dsp.readReg(i?Reg_B:Reg_A,wide);if(dsp_lab::sign_extend(wide.var,56)!=(i?fx.b:fx.a))throw std::runtime_error("compiled FX accumulator");}
   ++preparedGraphs[graph];++fxVisits;
#ifdef VIRION_COMPILED_FX_PROGRAM_FRAME
   }
#endif
  }
  ++scenarios;
 }
 if(!hotStores||!cacheMissCases||!fxVisits||!preparedGraphs[0]||!preparedGraphs[2])throw std::runtime_error("missing construction/FX controls");
#ifdef VIRION_COMPILED_FX_PROGRAM_FRAME
 std::cout<<"PROGRAM_FRAME E04/E65 prefix/geometry/compiled FX/cost/RTS, four retained frames per constructed graph; ";
#else
 if(!preparedGraphs[1])throw std::runtime_error("missing work graph role");
#endif
 std::cout<<"PASS real5513D/55177 construction/native manifest admission/real native gain fullP/X/Y/allregisters construction_calls="<<scenarios<<" fx_visits="<<fxVisits<<" checks="<<checks<<" code_stores="<<hotStores<<" no_cache_cases="<<cacheMissCases<<" prepared_graphs="<<preparedGraphs[0]<<","<<preparedGraphs[1]<<","<<preparedGraphs[2]<<" max_error=0\n";
}catch(const std::exception&error){std::cerr<<error.what()<<'\n';return 1;}}

#include "virion/engine.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
using namespace dsp56k;
namespace s=virion::ti2::canonical_audio_peripherals;
static int word(unsigned value){return int(dsp_lab::sign_extend(value&0xffffffu,24));}
int main(int argc,char** argv){try{
 if(g_useJIT||argc!=2)throw std::runtime_error("Verified full interpreter and seed required");
 std::vector<std::array<unsigned,3>> seed;std::map<unsigned,int> codeWords;
 {std::ifstream input(argv[1]);unsigned area,address,value;while(input>>std::hex>>area>>address>>value){seed.push_back({area,address,value});if(area==0)codeWords[address]=word(value);}if(!input.eof())return 2;}
 std::uint64_t checks=0,ticks=0,serialFrames=0,digitalFrames=0,received=0,sourceRequests=0,irqReturns=0;
 auto engine=std::make_unique<virion::Engine>();
 const auto equal=[&](std::int64_t native,std::int64_t original,const char* what){++checks;if(native!=original){std::cerr<<what<<" native="<<native<<" original="<<original<<'\n';throw std::runtime_error("audio peripheral mismatch");}};
 for(unsigned test=0;test<16;++test){
  DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
  for(const auto& entry:seed)memory.set(EMemArea(entry[0]),entry[1],entry[2]);
  px.disableTimers(true);px.getEsaiClock().setEnabled(false);dsp.writeReg(Reg_SR,TReg24(0x300));dsp.memWriteP(0x1ef4,0);dsp.setPC(0x1ef4);
  for(unsigned channel=0;channel<6;++channel)equal(px.getDMA().getDCR(channel),0,"fresh inactive DMA");
  if(dsp.hasPendingInterrupts())throw std::runtime_error("Fresh request history required");
  s::State<64> native;s::port::DMA dma;dma.prepared=true;
  std::array<s::port::TxFrame,2> output{};std::array<unsigned,2> reads{},nativeReads{};
  struct Event{unsigned bank;bool transmit;};std::array<Event,5> events{};unsigned eventCount=0;
  s::digital::Frame digitalOutput;unsigned daxCallbacks=0;
  const auto inputFrame=[&](unsigned bank,unsigned index){s::port::RxFrame frame;frame.count=1+(test+bank)%4;frame.known=(1u<<frame.count)-1;for(unsigned slot=0;slot<frame.count;++slot)for(unsigned lane=0;lane<4;++lane)frame.slots[slot][lane]=word((test+1)*0x9871u+bank*0xa1234u+index*0x314159u+slot*257+lane);return frame;};
  const unsigned slots=1+test%4;
  for(unsigned bank=0;bank<2;++bank){
   auto& original=bank?py.getEsai():px.getEsai();auto& port=native.ports[bank];
   if(port.prepareActualReset(bank?s::port::Bank::y:s::port::Bank::x,false,true,true)!=s::port::Status::applied)throw std::runtime_error("native port preparation");
   original.writeTransmitClockControlRegister((slots-1)<<9);original.writeReceiveClockControlRegister((slots-1)<<9);port.writeTCCR(int((slots-1)<<9));port.writeRCCR(int((slots-1)<<9));
   const unsigned tcr=bank?0xd00003u:0xc00001u,rcr=bank?0x510103u:1u;
   original.writeTransmitControlRegister(tcr);original.writeReceiveControlRegister(rcr);port.writeTCR(word(tcr),false,dma,{true,true});port.writeRCR(word(rcr));
   original.setReadRxCallback([&,bank](std::uint64_t& index,Esai::RxFrame& frame){const auto f=inputFrame(bank,reads[bank]++);frame.resize(f.count);for(unsigned slot=0;slot<f.count;++slot)for(unsigned lane=0;lane<4;++lane)frame[slot][lane]=unsigned(f.slots[slot][lane])&0xffffffu;events.at(eventCount++)={bank,false};++index;});
   original.setWriteTxCallback([&,bank](std::uint64_t& index,const Esai::TxFrame& frame){auto& f=output[bank];f.count=frame.size();for(unsigned slot=0;slot<frame.size();++slot)for(unsigned lane=0;lane<6;++lane)f.slots[slot][lane]=word(frame[slot][lane]);events.at(eventCount++)={bank,true};++index;});
  }
  auto& originalClock=px.getEsaiClock();originalClock.setExternalClockFrequency(12288000);originalClock.setSamplerate(24000);originalClock.setPCTL(0xf02000u+test%4);
  originalClock.setClockSource(test&1?EsxiClock::ClockSource::Cycles:EsxiClock::ClockSource::Instructions);
  originalClock.setEsaiDivider(&px.getEsai(),test%3,(test>>1)%3);originalClock.setEsaiDivider(&py.getEsai(),test%2,(test>>2)%3);
  px.getDAX().setCallbackTx([&](TWord a,TWord b,TWord nonAudio){digitalOutput={word(a),word(b),word(nonAudio)};events.at(eventCount++)={2,true};++daxCallbacks;});
  if(native.dax.prepareActualConstruction(true)!=s::digital::Status::applied)throw std::runtime_error("native DAX preparation");
  for(const auto entry:std::array<std::array<unsigned,2>,3>{{{{DAX::PRRD,1}},{{DAX::PCRD,1}},{{DAX::XCTR,9}}}}){px.getDAX().write(entry[0],entry[1]);if(native.dax.write(entry[0],int(entry[1]),dsp.getInstructionCounter())!=s::digital::Status::applied)throw std::runtime_error("native DAX fixture write");}
  const auto counters=[&](){return s::clock::Counters{dsp.getInstructionCounter(),dsp.getCycles(),true,false};};
  const auto context=[&](){return s::irq::Context{dsp.getInstructionCounter(),{0,3,s::irq::Processing::ordinary,false},true,true};};
  s::clock::Snapshot configuration;configuration.source=test&1?s::clock::Source::cycles:s::clock::Source::instructions;
  configuration.externalHz=12288000;configuration.samplerate=24000;configuration.pctl=0xf02000u+test%4;configuration.speedPercent=100;configuration.interfaceCount=2;
  configuration.interfaces[0].tx.divider=test%3;configuration.interfaces[0].rx.divider=(test>>1)%3;configuration.interfaces[1].tx.divider=test%2;configuration.interfaces[1].rx.divider=(test>>2)%3;
  for(auto& port:configuration.interfaces)port.transmit=port.receive=true;
  configuration.enabled=configuration.prepared=configuration.phaseKnown=configuration.ratioKnown=true;configuration.instructionsPerCycle=32768;
  originalClock.setEnabled(true);
  if(native.serialClock.prepareActualRestart(configuration,counters())!=s::clock::Status::ready||native.interrupts.prepareActual(context(),nullptr,0,true)!=s::irq::Status::ready)throw std::runtime_error("native clock/queue preparation");
  bool originalTick=false;originalClock.setTickCallback([&](){originalTick=true;});
  // Explicit component counter histories. These are not native CPU timing
  // annotations or a conversion from host frames. Both sides observe the
  // original DSP's actual incremented instruction/model-cycle counters.
  for(unsigned step=0;step<1024;++step){
   dsp.fastForward(1+step%7,2+(step*3+test)%13);
   for(unsigned bank=0;bank<2;++bank){
    auto& original=bank?py.getEsai():px.getEsai();
    for(unsigned lane=0;lane<6;++lane)if((step+lane+test)%5){const auto value=word((step+1)*0x4a51+lane*0xa9+bank);original.writeTX(lane,unsigned(value)&0xffffffu);if(native.ports[bank].writeTX(lane,value)!=s::port::Status::applied)throw std::runtime_error("native TX fixture");}
    if(step%7==0)for(unsigned lane=0;lane<4;++lane){const auto value=native.ports[bank].readRX(lane);if(!value)throw std::runtime_error("native RX fixture");equal(*value,word(original.readRX(lane)),"RX read/clear");}
   }
   if(step%3){
    for(unsigned lane=0;lane<2;++lane){const auto address=step&1?DAX::XADRA:DAX::XADRB;const auto value=word((step+1)*0xa17e9+test*0x928+lane*0x71249);px.getDAX().write(address,unsigned(value)&0xffffffu);if(native.dax.write(address,value,dsp.getInstructionCounter())!=s::digital::Status::applied)throw std::runtime_error("native digital fixture");}
   }
   if(step%11==0){const auto value=word(step*0x11567+test);px.getDAX().write(DAX::XNADR,unsigned(value)&0xffffffu);native.dax.write(DAX::XNADR,value,dsp.getInstructionCounter());}
   const auto frameX=inputFrame(0,nativeReads[0]),frameY=inputFrame(1,nativeReads[1]);s::Input input;input.serialInput.dma=dma;input.serialInput.receive={&frameX,&frameY};input.serialInput.output={s::port::OutputCapacity{true,true},s::port::OutputCapacity{true,true}};input.digitalOutput={true,true};
   eventCount=0;const auto beforeDax=daxCallbacks;originalTick=false;
   const auto delay=px.exec();const auto result=engine->serviceTI2CanonicalAudioPeripherals(native,counters(),context(),input);
   if(!result){std::cerr<<"test="<<test<<" step="<<step<<" native status="<<unsigned(result.status)<<'\n';throw std::runtime_error("native audio prelude");}
   equal(result.audioDelayInstructions,delay,"audio prelude deadline");equal(result.serialResult.clockResult.tick,originalTick,"clock tick");ticks+=result.serialResult.clockResult.tick;
   equal(result.serialResult.publicationCount+unsigned(result.digitalResult.published),eventCount,"callback count");
   for(unsigned i=0;i<result.serialResult.publicationCount;++i){equal(result.serialResult.publications[i].bank,events[i].bank,"serial callback bank");equal(result.serialResult.publications[i].transmit,events[i].transmit,"serial callback direction");}
   equal(result.digitalResult.published,daxCallbacks!=beforeDax,"DAX frame publication");
   if(result.digitalResult.published){const auto index=result.serialResult.publicationCount;equal(events[index].bank,2,"DAX callback follows serial");equal(result.digitalResult.output.a,digitalOutput.a,"DAX channel A");equal(result.digitalResult.output.b,digitalOutput.b,"DAX channel B");equal(result.digitalResult.output.nonAudio,digitalOutput.nonAudio,"DAX non-audio");++digitalFrames;}
   for(unsigned bank=0;bank<2;++bank){
    auto& original=bank?py.getEsai():px.getEsai();const auto& state=native.ports[bank].snapshot();
    equal(state.status,word(original.readStatusRegister()),"serial status");equal(state.txFrames,original.getTxFrameCounter(),"serial frame count");nativeReads[bank]+=result.serialResult.rx[bank].receiveFrameConsumed;equal(nativeReads[bank],reads[bank],"RX callback cursor");received+=result.serialResult.rx[bank].receiveFrameConsumed;
    if(result.serialResult.tx[bank].transmitFramePublished){++serialFrames;const auto& frame=result.serialResult.tx[bank].frame;equal(frame.count,output[bank].count,"serial frame geometry");for(unsigned slot=0;slot<frame.count;++slot)for(unsigned lane=0;lane<6;++lane)equal(frame.slots[slot][lane],output[bank].slots[slot][lane],"serial frame word");}
   }
   for(unsigned address:{DAX::XCTR,DAX::XSTR,DAX::PDRD,DAX::PRRD,DAX::PCRD}){const auto value=native.dax.read(address);if(!value)throw std::runtime_error("native DAX readback");equal(*value,word(px.getDAX().read(address)),"DAX register");}
   const auto pending=s::serial::pending(native.interrupts);equal(pending.any,dsp.hasPendingInterrupts(),"all audio pending");equal(pending.interfaces[0],px.getEsai().hasPendingInterrupts(),"X pending");equal(pending.interfaces[1],py.getEsai().hasPendingInterrupts(),"Y pending");
   for(unsigned vector:{0x18u,0x28u,0x2au,0x2eu,0x30u,0x32u,0x34u,0x36u,0x38u,0x3au,0x3cu,0x3eu,0x60u,0x62u,0x70u,0x72u,0x74u,0x76u,0x78u,0x7au,0x7cu,0x7eu}){bool found=false;for(unsigned i=0;i<native.interrupts.pendingCount();++i)found=found||native.interrupts.pendingAt(i)->vector==vector;equal(found,dsp.hasPendingInterrupt(vector),"per-source pending");}
   sourceRequests+=result.serialResult.requestCount+unsigned(result.digitalResult.request!=0);
  }
  // Test zero's first source is the real X frame-sync interrupt generated
  // above. Run that unchanged vector/body through RTI on both retained banks.
  if(test==0){
   const auto first=native.interrupts.pendingAt(0);if(!first||first->vector!=0x3e)throw std::runtime_error("real X-sync head required");
   virion::ti2::canonical_registers::State registers;registers.m.fill(0xffffff);for(unsigned i=0;i<8;++i){registers.r[i]=0x600+i*3;registers.n[i]=17+i;dsp.writeReg(EReg(Reg_R0+i),TReg24(registers.r[i]));dsp.writeReg(EReg(Reg_N0+i),TReg24(registers.n[i]));dsp.writeReg(EReg(Reg_M0+i),TReg24(registers.m[i]));}
   // Begin a new declared component boundary before changing the fixture's
   // mask. A prelude already observed at the old boundary cannot be rerun
   // with a different mode at the same instruction count.
   dsp.fastForward(1,2);
   registers.x0=23;registers.x1=-45;registers.y0=67;registers.y1=-89;registers.a=-0x123456789abcd;registers.b=0x23456789abcde;
   for(const auto entry:std::array<std::pair<EReg,int>,4>{{{Reg_X0,registers.x0},{Reg_X1,registers.x1},{Reg_Y0,registers.y0},{Reg_Y1,registers.y1}}})dsp.writeReg(entry.first,TReg24(unsigned(entry.second)&0xffffffu));dsp.writeReg(Reg_A,TReg56(std::uint64_t(registers.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(registers.b));dsp.writeReg(Reg_SR,TReg24(0));dsp.writeReg(Reg_SP,TReg24(0));dsp.writeReg(Reg_SC,TReg5(0));
   const auto code=[&](unsigned at)->std::optional<int>{const auto found=codeWords.find(at);return found==codeWords.end()?std::nullopt:std::optional<int>{found->second};};const auto read=[](virion::ti2::wave_cache::Space,unsigned)->std::optional<int>{return {};};
   const auto before=counters();auto actual=context();actual.mode.mask=0;virion::ti2::wave_cache::Writes writes;
   const auto result=engine->dispatchTI2CanonicalAudioInterrupt(native,registers,before,actual,{0x1ef4,0,true,true,true,true},read,code,writes,100);
   if(result.status!=s::dispatch::Status::applied){std::cerr<<"dispatch="<<unsigned(result.status)<<" decision="<<unsigned(result.decision.status)<<" body="<<unsigned(result.handler.status)<<'\n';throw std::runtime_error("native retained sync dispatch");}
   dsp.execInterrupts();for(unsigned step=0;unsigned(dsp.getPC().var)!=0x1ef4;++step){if(step>100)throw std::runtime_error("original sync RTI timeout");dsp.execInterpreter();}
   equal(result.counters.instructions,dsp.getInstructionCounter(),"RTI instruction epoch");equal(result.counters.cycles,dsp.getCycles(),"RTI model cycles");equal(result.handler.returnedPC,dsp.getPC().var,"RTI caller");equal(result.handler.returnedRTI,true,"actual long return");
   TReg24 value;for(unsigned i=0;i<8;++i){dsp.readReg(EReg(Reg_R0+i),value);equal(registers.r[i],value.var,"IRQ R");dsp.readReg(EReg(Reg_N0+i),value);equal(registers.n[i],value.var,"IRQ N");dsp.readReg(EReg(Reg_M0+i),value);equal(registers.m[i],value.var,"IRQ M");}
   for(const auto entry:std::array<std::pair<EReg,int>,4>{{{Reg_X0,registers.x0},{Reg_X1,registers.x1},{Reg_Y0,registers.y0},{Reg_Y1,registers.y1}}}){dsp.readReg(entry.first,value);equal(entry.second,word(value.var),"IRQ data");}
   TReg56 wide;dsp.readReg(Reg_A,wide);equal(registers.a,dsp_lab::sign_extend(wide.var,56),"IRQ A");dsp.readReg(Reg_B,wide);equal(registers.b,dsp_lab::sign_extend(wide.var,56),"IRQ B");
   if(!writes.latest(0x17))throw std::runtime_error("native pointer publication");equal(*writes.latest(0x17),word(memory.get(MemArea_X,0x17)),"IRQ ring pointer");equal(native.ports[0].snapshot().tcr,word(px.getEsai().readTransmitControlRegister()),"IRQ TCR");
   dsp.readReg(Reg_SR,value);equal(result.handler.returnedStatus,value.var,"RTI saved status");dsp.readReg(Reg_SP,value);equal(value.var,0,"RTI stack");++irqReturns;
  }
  px.getEsai().setReadRxCallback({});py.getEsai().setReadRxCallback({});px.getEsai().setWriteTxCallback({});py.getEsai().setWriteTxCallback({});px.getDAX().setCallbackTx({});
 }
 if(!ticks||!serialFrames||!digitalFrames||!received||irqReturns!=1)throw std::runtime_error("Missing active audio-peripheral coverage");
 std::cout<<"PASS native combined ESAI/DAX clocks, real serial/digital words and callback/request order, masked FIFO, declared counter histories and retained actual X-sync IRQ/RTI; not ordinary CPU streaming scenarios=16 steps=16384 ticks="<<ticks<<" serial_frames="<<serialFrames<<" digital_frames="<<digitalFrames<<" received="<<received<<" requests="<<sourceRequests<<" irq_returns="<<irqReturns<<" exact_checks="<<checks<<" max_error=0\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}

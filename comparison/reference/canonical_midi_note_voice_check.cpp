#include "virion/ti2_canonical_midi_note_on.hpp"
#include "virion/ti2_canonical_midi_note_registers.hpp"
#include "virion/ti2_canonical_midi_part_release.hpp"
#include "virion/ti2_canonical_midi_voice_onset.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "virion/ti2_canonical_pending_release.hpp"
#include "virion/ti2_canonical_receiver_services.hpp"
#include "virion/ti2_canonical_source_voice_init.hpp"
#include "dsp56kEmu/dsp.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string_view>

namespace ti2=virion::ti2;
namespace n=ti2::canonical_midi_note_on;
namespace nr=ti2::canonical_midi_note_registers;
namespace cm=ti2::canonical_memory;
namespace arpService=ti2::canonical_arpeggiator;
namespace pendingRelease=ti2::canonical_pending_release;
using namespace dsp56k;
static_assert(!g_useJIT,"Matching interpreter reference required");

namespace {
void require(bool condition,const char* reason) {
 if(!condition)throw std::runtime_error(reason);
}
EMemArea bank(cm::Area area) {
 return area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P;
}
int word(unsigned value) {
 return int(dsp_lab::sign_extend(value&0xffffffu,24));
}
template<class Resource> Resource load(const char* path) {
 std::ifstream stream(path,std::ios::binary);
 const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(stream),{}};
 auto value=Resource::parse(bytes.data(),bytes.size());
 require(bool(value),"source receiver resource");
 return *value;
}
struct RamRead {
 const cm::Owner& memory;
 std::optional<n::Word> operator()(n::Space space,unsigned address)const noexcept {
  return memory.read(space,address);
 }
};
using ReturnStack=ti2::canonical_registers::ReturnStack;
struct ScheduledEvent {
 unsigned entry=0,loopAddress=0;
 ReturnStack stack{};
};
struct RejectMidiCalls {
 unsigned attempted=0;
 template<class Read>
 bool operator()(unsigned,ti2::midi_router::State&,const Read&,n::Journal&,
                 const ReturnStack*,std::optional<unsigned>) noexcept {
  ++attempted;
  return false;
 }
};
struct RejectScheduledCalls {
 unsigned attempted=0;
 template<class Read,class Writes>
 arpService::Status operator()(unsigned,n::Registers&,const Read&,Writes&) noexcept {
  ++attempted;
  return arpService::Status::unsupportedCall;
 }
};
template<class Read>
bool mirrorPublic(n::Registers& registers,const Read& read,n::Journal& writes,
                  const ReturnStack& stack,unsigned la,unsigned entry,
                  n::Word transmitControl,unsigned scene) {
 ti2::midi_router::State state{registers,transmitControl};
 RejectMidiCalls calls;
 const auto routed=ti2::midi_router::process(ti2::midi_router::Entry::mirror5231D,
                                           state,read,writes,calls,512,&stack,la);
 if(routed!=ti2::midi_router::Status::applied){
  std::cerr<<"native intrinsic mirror scene="<<scene<<" entry=0x"<<std::hex<<entry
           <<" status="<<std::dec<<unsigned(routed)<<" external_calls="<<calls.attempted<<'\n';
  return false;
 }
 require(calls.attempted==0&&state.noteCalls==1&&state.noteEntry==entry&&
         state.noteEntryStackKnown&&state.noteEntryLoopAddress==la&&
         state.noteEntryStack.size==2&&state.noteEntryStack.top[0]==0x56061&&
         state.noteEntryStack.top[1]==stack.top[0],"intrinsic mirror caller context");
 registers=state.registers;
 return true;
}
constexpr unsigned stub=0x1ef0,returned=stub+2,physical=0x50,expanded=0x45c80;
constexpr unsigned program=0x79000,heap=0x74000,loaded=0x1f38;
}

int main(int argc,char** argv) {try{
 if(argc!=8&&argc!=9)return 2;
 const bool testScheduled=argc==9&&std::string_view(argv[8])=="scheduled";
 const bool testArp=testScheduled||(argc==9&&std::string_view(argv[8])=="arp");
 const bool testReleaseService=argc==9&&std::string_view(argv[8])=="release-service";
 const bool testRelease=testArp||testReleaseService||(argc==9&&std::string_view(argv[8])=="release");
 const unsigned traceScene=argc==9&&!testRelease?unsigned(std::strtoul(argv[8],nullptr,10)):56u;
 const auto primary=load<ti2::primary_receivers::Resources>(argv[2]);
 const auto metadata=load<virion::ti2_control_receivers::Metadata>(argv[3]);
 const auto lfo=load<ti2::lfo_control::Resources>(argv[4]);
 const auto envelope=load<ti2::part_control::Resources>(argv[5]);
 const auto noise=load<ti2::noise_color::Resources>(argv[6]);
 const auto matrix=load<ti2::matrix_words::Resources>(argv[7]);
 ti2::canonical_control::Receiver receiver;
 require(receiver.initialize({{primary,lfo,envelope},noise},metadata,matrix),"source receiver setup");
 DefaultMemoryValidator validator;
 Peripherals56367 py;
 Peripherals56362 px(&py);
 Memory original(validator,0x100000,0x100000,0x20000);
 auto dspOwner=std::make_unique<DSP>(original,&px,&py);
 auto& dsp=*dspOwner;
 const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
 const auto reg=[&](EReg reg){TReg24 value;dsp.readReg(reg,value);return unsigned(value.var);};
 const auto captureRegisters=[&]{
  n::Registers registers;
  for(unsigned i=0;i<8;++i){
   registers.r[i]=reg(EReg(Reg_R0+i));registers.n[i]=reg(EReg(Reg_N0+i));registers.m[i]=reg(EReg(Reg_M0+i));
  }
  registers.x0=word(reg(Reg_X0));registers.x1=word(reg(Reg_X1));
  registers.y0=word(reg(Reg_Y0));registers.y1=word(reg(Reg_Y1));
  TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);
  registers.a=dsp_lab::sign_extend(a.var,56);registers.b=dsp_lab::sign_extend(b.var,56);
  return registers;
 };
 const auto sameRegisters=[](const n::Registers& a,const n::Registers& b){
  return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&
         a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
 };
 const auto loadRegisters=[&](const n::Registers& registers){
  wr(Reg_SR,0);wr(Reg_SP,0);require(dsp.writeReg(Reg_SC,TReg5(0)),"stack setup");
  for(unsigned i=0;i<8;++i){
   wr(EReg(Reg_R0+i),registers.r[i]);wr(EReg(Reg_M0+i),registers.m[i]);wr(EReg(Reg_N0+i),registers.n[i]);
  }
  wr(Reg_X0,unsigned(registers.x0));wr(Reg_X1,unsigned(registers.x1));
  wr(Reg_Y1,unsigned(registers.y1));wr(Reg_Y0,unsigned(registers.y0));
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(registers.a)&0xffffffffffffffULL));
  dsp.writeReg(Reg_B,TReg56(std::uint64_t(registers.b)&0xffffffffffffffULL));
 };

 std::vector<cm::Seed> firmware;
 std::ifstream stream(argv[1]);
 unsigned area,at,value;
 while(stream>>std::hex>>area>>at>>value)
  firmware.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,at,word(value)});
 require(stream.eof(),"loader parse");
 auto journal=std::make_unique<n::Journal>();
 auto leafJournal=std::make_unique<n::Journal>();
 auto freshJournal=std::make_unique<n::Journal>();
 auto exactJournal=std::make_unique<n::Journal>();
 std::uint64_t checks=0;
 unsigned visits=0,initialized=0,poly=0,held=0,leaves=0,freshPrefixes=0,exhausted=0,mirrored=0,legato=0;
 unsigned releases=0,zeroVelocity=0,mirroredOff=0,restoredHeld=0,compactedHeld=0,queuedOff=0,physicalOff=0;
 std::uint64_t releaseChecks=0;
 unsigned serviceVisits=0,servicedReleases=0,workDecrements=0;
 std::uint64_t serviceChecks=0;
 unsigned arpEvents=0,arpMirrored=0,arpMatrixOn=0,arpMatrixOff=0,arpCompiles=0,arpLatches=0,arpEmit=0;
 std::uint64_t arpChecks=0;
 unsigned scheduledFrames=0,scheduledPulses=0,scheduledNotes=0,scheduledChords=0,scheduledLegato=0,scheduledOffs=0;
 std::uint64_t scheduledChecks=0;
 for(unsigned scene=0;scene<56;++scene){
  const bool mirror=scene>=48;
  const unsigned part=scene&1?0xc40:0x71040,partY=ti2::program_context::partY(part);
  const unsigned count=1+(scene/2)%4;
  const bool mono=mirror?bool(scene&4):bool(scene&8),activeMatrix=scene&16,missingVoice=(scene&32)&&!mirror;
  const unsigned voices=missingVoice?0:count;
  const unsigned pitch=(48+scene%37)*0x10000,velocity=(91+scene%31)*0x10000;
  cm::Owner native;
  require(native.prepare(nullptr,0)==cm::Status::applied,"native memory setup");
  const auto fixture=[&](cm::Area bankArea,unsigned address,int data){
   original.set(bank(bankArea),address,unsigned(data)&0xffffffu);
   require(native.write(bankArea,address,data)==cm::Status::applied,"fixture");
  };
  for(auto bankArea:{cm::Area::x,cm::Area::y,cm::Area::p})
   for(unsigned address=0;address<cm::Owner::externalBegin;++address)fixture(bankArea,address,0);
  for(unsigned address=cm::Owner::externalBegin;address<cm::Owner::end;++address)fixture(cm::Area::x,address,0);
  for(const auto& row:firmware)fixture(row.area,row.address,row.value);
  const auto x=[&](unsigned address,int data){fixture(cm::Area::x,address,data);};
  const auto y=[&](unsigned address,int data){fixture(cm::Area::y,address,data);};
  const RamRead read{native};
  for(unsigned offset=0;offset<0x3f;++offset){x(loaded+offset,0);x(program+offset,0);}
  for(unsigned address=part-0x40;address<part+0x140;++address)x(address,0);
  for(unsigned address=partY-0x40;address<partY+0x140;++address)y(address,0);
  x(part+0x126,program);x(0x54132,program);x(0x54133,program);x(0x54131,program);
  x(loaded+2,0x100000);x(loaded+3,0x50000);x(loaded+0x23,0x8000);x(loaded+0x1a,1490);
  x(loaded+0x38,1);x(loaded+0x3e,part);
  x(0x566b0,0);x(0x48293,0);y(0x16,1);y(0x17,0x10000);
  y(partY+0x116,1);y(partY+0x117,int(count-1)*0x10000);
  y(partY+0x118,mono?0x30000:0);y(partY+0x11b,part+0x11c);
  x(part+0x11a,0x100000);y(partY+0x11a,0x7f0000);
  x(part+0xf,scene&2?0:0x480000);x(part+0x20,0xa92);
  for(unsigned i=0;i<55;++i){
   const unsigned voice=physical+i*0x32,words=expanded+i*0x3b;
   for(unsigned j=0;j<0x32;++j){x(voice+j,0);y(voice+j,0);}
   for(unsigned j=0;j<0x3b;++j)x(words+j,0);
   x(voice+0x2b,words);y(voice+0x2c,missingVoice?0x10000:-0x40000);
  }
  x(0x49235,42);x(0x49236,1);x(0x49237,physical);x(0x485a4,0);
  x(0x53b03,0x53983);x(0x53b04,0x53985);x(0x53b05,0x53b03);x(0x53b06,0x8000);
  x(0x53981,0);x(0x53982,0);x(0x53983,heap);x(0x53984,0x8000);
  for(unsigned address=0x53985;address<0x53b03;++address)x(address,0);
  for(unsigned address=0x53b07;address<=0x53b0d;++address)x(address,0);
  x(0x53c60,0);x(0x53c5c,0);x(0x53c5d,0);
  for(unsigned address:{0x54134u,0x5412eu,0x548d4u,0x54141u,0x548d8u,0x54144u,0x54142u,
                       0x545fcu,0x548cfu,0x548dbu,0x548d5u,0x55248u})x(address,0);
  x(0x55865,0x100000);x(0x55868,scene%3==1?0x120000:0x108000);y(0x2a,64);
  if(scene%6==2)x(0x548d8,0x400000);
  if(scene%6==5)x(0x55248,0x7f1000);
  x(0x49a61,0);x(0x5ccea,0x5cceb);y(0x4848f,0x48490);
  for(unsigned i=0;i<80;++i)x(0x49a62+i,0);
  if(scene&4){
   x(0x49a62,0x11);x(0x49a63,part);x(0x49a64,0x1a101);x(0x49a65,0x2d202);x(0x49a66,0x3c303);
   x(0x49a67,0x11);x(0x49a68,part);x(0x49a69,0x6a004);x(0x49a6a,0x6b005);x(0x49a6b,0x6c006);
  }
  for(unsigned i=0;i<4;++i)x(0x4c000+i,0x24680+int(i*0x1234+scene));
  y(0x46ac1,0);y(0x46ac2,0);y(0x46ac3,0);
  for(unsigned lane=0;lane<3;++lane){
   const unsigned desc=part-0x27+8*lane,descY=partY-0x27+8*lane;
   constexpr std::array<unsigned,3> waveform{{0x4f51a,0x4f525,0x334}};
   x(desc+1,waveform[(scene+lane)%waveform.size()]);x(desc+6,0x1000+int(lane*0x100));
   y(descY+4,0x180000);
  }
  x(part+0xb2,activeMatrix?1:0);y(partY+0xb2,0);
  const int targetDescriptor=int(metadata.binding(10)->descriptor);
  for(unsigned address:{0x481a9u,0xb4fu,0xb50u,0x55fe4u})x(address,0);
  y(0x481a6,0);
  for(unsigned i=0;i<20;++i){
   x(0x481ab+i,0);y(partY+0xc1+i,int(3*i));x(part+0xc1+i,i&1?0x10000:-0x10000);
   x(part+0xd5+3*i,targetDescriptor);x(part+0xd6+3*i,0x400000);x(part+0xd7+3*i,0);
  }
  constexpr std::array<unsigned,6> offsets{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
  for(unsigned i=0;i<offsets.size();++i)x(part+offsets[i],int(matrix.sources[19+(scene+i)%21].callback));
  if(mirror){
   x(part+0x116,0x30000);x(0x48469,part);y(0x48467,scene&2?1:0);y(0x48466,0x30000);
   for(unsigned i=1;i<16;++i){
    const auto other=0x2800u+i*0x140;
    x(0x48469+i,other);x(other+0x116,0x70000);
   }
  }

  n::Registers entry;
  entry.m.fill(0xffffff);
  entry.r[1]=part;entry.r[4]=partY;entry.r[3]=0x45678;entry.r[5]=0x12345;entry.r[6]=0x34567;
  entry.n[5]=0x169;entry.y1=int(pitch);entry.y0=int(velocity);
  if(mirror)entry.b=n::I(word(0x930000))*0x1000000;
  const auto ingress=entry;
  loadRegisters(entry);
  original.set(MemArea_P,stub,0xbf080);original.set(MemArea_P,stub+1,mirror?0x5231d:unsigned(n::Entry::incoming53337));
  dsp.setPC(stub);
  const auto incomingLA=reg(Reg_LA);
  const auto incomingTransmitControl=word(px.read(0xffffc2,Nop));
  unsigned originalCalls=0,steps=0,partCalls=0;
  std::array<unsigned,128> trace{};
  std::optional<nr::Entry> pendingLeaf;
  n::Registers expectedLeaf;
  unsigned leafStack=0,leafLoop=0;
  std::optional<nr::FreshBoundary> pendingFresh;
  n::Registers expectedFresh;
  unsigned freshStack=0,freshLoop=0;
  const auto readOriginal=[&](n::Space space,unsigned address)->std::optional<n::Word>{
   if(address>=cm::Owner::end)return std::nullopt;
   return word(original.get(space==n::Space::x?MemArea_X:MemArea_Y,address));
  };
  const auto checkWrites=[&](const n::Journal& expected){
   for(std::size_t i=0;i<expected.size();++i){
    const auto& placed=*expected.at(i);
    require(readOriginal(n::Space(placed.address>>24),placed.address&0xffffffu)==expected.latest(placed.address),"leaf RAM");
   }
  };
  const std::array<unsigned,35> phasePCs{{0x53379,0x53de9,0x53385,0x533b3,0x533c0,0x533c3,
      0x533c6,0x533d1,0x533d5,0x533d6,0x533d9,0x533dc,0x533de,0x533df,0x533e2,0x533f1,
      0x533f3,0x533f9,0x5340b,0x53419,0x5344d,0x5344f,0x55fe5,0x53465,0x5346a,0x5347d,
      0x5348d,0x53495,0x564cb,0x564cd,0x5650e,0x1a2,0x101,0x53dfa,returned}};
  const auto capture=[&](unsigned pc){
   std::cout<<"return "<<std::hex<<pc;
   for(unsigned i=0;i<8;++i)std::cout<<' '<<reg(EReg(Reg_R0+i));
   for(unsigned i=0;i<8;++i)std::cout<<' '<<reg(EReg(Reg_N0+i));
   for(unsigned i=0;i<8;++i)std::cout<<' '<<reg(EReg(Reg_M0+i));
   for(auto r:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1,Reg_LA,Reg_LC,Reg_SP})std::cout<<' '<<reg(r);
   TReg56 a,b;dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);
   std::cout<<' '<<a.var<<' '<<b.var<<std::dec<<'\n';
  };
  while(unsigned(dsp.getPC().var)!=returned&&steps++<65536){
   const unsigned pc=unsigned(dsp.getPC().var);
   trace[(steps-1)%trace.size()]=pc;
   originalCalls+=pc==0x564cb;
   if(pc==0x53337){
    ++partCalls;
    if(mirror)require(reg(Reg_SP)==2&&reg(Reg_SSH)==0x56061&&reg(Reg_LA)==incomingLA,"original mirrored Note On caller");
   }
   const auto retPhase=pendingLeaf==nr::Entry::phase5305F&&pc==0x5344f;
   const auto retActivation=pendingLeaf==nr::Entry::activation52F8A&&(pc==0x533db||pc==0x533ef);
   const auto retAllocate=pendingLeaf==nr::Entry::work55FE5&&pc==0x53465;
   const auto retWork=pendingLeaf==nr::Entry::afterWork53465&&pc==0x5346a;
   if(retPhase||retActivation||retAllocate||retWork){
    if(!sameRegisters(expectedLeaf,captureRegisters())||reg(Reg_LA)!=leafLoop||
       reg(Reg_SP)+(retWork?0:1)!=leafStack){
     std::cerr<<"leaf return PC="<<std::hex<<pc<<" scene="<<scene<<'\n';return 1;
    }
    checkWrites(*leafJournal);
    pendingLeaf.reset();++leaves;
   }
   if(pc==0x5340b){
    require(!pendingFresh&&steps>1,"unrecognized nested allocation");
    const unsigned caller=trace[(steps-2)%trace.size()];
    require(caller==0x533d5||caller==0x533de||caller==0x533e1,"unexpected allocation caller");
    expectedFresh=captureRegisters();freshJournal->clear();freshStack=reg(Reg_SP);freshLoop=reg(Reg_LA);
    nr::FreshBoundary boundary;
    require(bool(nr::prepareFresh(expectedFresh,readOriginal,*freshJournal,caller+1,boundary)),"native fresh prefix");
    pendingFresh=boundary;
   }
   if(pendingFresh&&(pc==0x55fe5||pc==0x1a7)){
    const bool fresh=pc==0x55fe5;
    if(*pendingFresh!=(fresh?nr::FreshBoundary::work55FE5:nr::FreshBoundary::discardCaller1A2)||
       !sameRegisters(expectedFresh,captureRegisters())||reg(Reg_LA)!=freshLoop||
       reg(Reg_SP)+(fresh?0:1)!=freshStack+(fresh?1:0)){
     std::cerr<<"fresh boundary PC="<<std::hex<<pc<<" scene="<<scene<<'\n';return 1;
    }
    checkWrites(*freshJournal);pendingFresh.reset();++freshPrefixes;exhausted+=!fresh;
   }
   if(pc==0x5305f||pc==0x52f8a||pc==0x55fe5||pc==0x53465){
    require(!pendingLeaf,"unexpected note leaf nesting");
    pendingLeaf=nr::Entry(pc);expectedLeaf=captureRegisters();leafJournal->clear();
    leafLoop=reg(Reg_LA);leafStack=reg(Reg_SP);
    require(bool(nr::process(*pendingLeaf,expectedLeaf,readOriginal,*leafJournal)),"native Note On leaf");
   }
   if(scene==traceScene&&std::find(phasePCs.begin(),phasePCs.end(),pc)!=phasePCs.end())capture(pc);
   dsp.execInterpreter();
  }
  if(scene==traceScene)capture(unsigned(dsp.getPC().var));
  if(unsigned(dsp.getPC().var)!=returned||originalCalls!=voices||partCalls!=1){
   std::cerr<<"original scene="<<scene<<" PC="<<std::hex<<unsigned(dsp.getPC().var)
            <<" calls="<<originalCalls<<" expected="<<voices<<" part_calls="<<partCalls<<'\n';
   for(unsigned i=steps>trace.size()?steps-unsigned(trace.size()):0;i<steps;++i)
    std::cerr<<trace[i%trace.size()]<<' ';
   std::cerr<<'\n';return 1;
  }
  require(!pendingLeaf&&!pendingFresh&&reg(Reg_SP)==0&&!dsp.hasPendingInterrupts(),"original return and interrupt state");
  const auto originalReturn=captureRegisters();

  ti2::note_owner::Dependencies<ti2::canonical_source_init::VoiceOwner<>> owners{};
  require(owners.sources.initialize(receiver,matrix),"voice owner setup");
  owners.resourceManager.configured=true;
  owners.resourceManager.heap={native.initializedSpan(cm::Area::x,heap,0x8000),heap,0x8000};
  n::Result result;
  journal->clear();
  require(owners.synchronize(read,*journal)==ti2::wave_cache::Status::applied,"initial heap receiver state");
  if(!scene){
   const auto readWithoutTimestamp=[&](n::Space s,unsigned address)->std::optional<n::Word>{
    return s==n::Space::x&&address==0x55868?std::nullopt:read(s,address);
   };
   const auto unchanged=[&](const n::Registers& copy,const n::Result& pending){
    return sameRegisters(copy,entry)&&pending.continuation==n::Continuation::atomizer5EF93&&
           pending.atomizerReturn==0x5334e;
   };
   auto copy=entry;
   n::Result pending{n::Continuation::atomizer5EF93,0x5334e};
   require(journal->stage(0xa0000,138),"missing word sentinel");
   require(n::process(n::Entry::incoming53337,copy,readWithoutTimestamp,*journal,pending)==n::Status::missingWord&&
           unchanged(copy,pending)&&journal->size()==1&&journal->latest(0xa0000)==138,"onset missing word rollback");
   journal->clear();
   dsp_lab::runtime::IndexedWriteJournal<n::Word,unsigned,128> full;
   for(unsigned i=0;i<127;++i)require(full.stage(0xa0000+i,int(i)),"capacity sentinel");
   require(n::process(n::Entry::incoming53337,copy,read,full,pending)==n::Status::capacity&&
           unchanged(copy,pending)&&full.size()==127,"onset capacity rollback");
   for(unsigned i=0;i<127;++i)require(full.at(i)->address==0xa0000+i&&full.at(i)->value==int(i),"capacity sentinel rollback");
  }
  if(!mirror){
   require(n::process(n::Entry::incoming53337,entry,read,*journal,result)==n::Status::applied,"native onset");
   require(result.continuation==(mono?n::Continuation::held5347D:n::Continuation::polyphonic53379),"native voice route");
  }
  auto exact=entry;
  *exactJournal=*journal;
  auto exactMemory=native;
  ti2::canonical_registers::ReturnStack stack;
  stack.top[0]=returned;stack.size=1;
  ti2::canonical_receiver_services::detail::VoiceCalls<decltype(read)> exactCalls{{&read,0}};
  nr::Result exactResult;
  if(mirror){
   if(!mirrorPublic(exact,read,*exactJournal,stack,incomingLA,0x53337,incomingTransmitControl,scene))return 1;
  }else exactResult=ti2::canonical_midi_voice_onset::process(result.continuation,exact,read,*exactJournal,exactCalls,stack,incomingLA);
  if(!exactResult||!sameRegisters(exact,originalReturn)){
   std::cerr<<"exact return scene="<<scene<<" status="<<unsigned(exactResult.status)<<" entry="<<std::hex<<exactResult.endpoint<<'\n';
   for(unsigned i=0;i<8;++i){
    if(exact.r[i]!=originalReturn.r[i])std::cerr<<"R"<<i<<' '<<exact.r[i]<<' '<<originalReturn.r[i]<<'\n';
    if(exact.n[i]!=originalReturn.n[i])std::cerr<<"N"<<i<<' '<<exact.n[i]<<' '<<originalReturn.n[i]<<'\n';
    if(exact.m[i]!=originalReturn.m[i])std::cerr<<"M"<<i<<' '<<exact.m[i]<<' '<<originalReturn.m[i]<<'\n';
   }
   std::cerr<<"X0 "<<exact.x0<<' '<<originalReturn.x0<<" X1 "<<exact.x1<<' '<<originalReturn.x1
            <<" Y0 "<<exact.y0<<' '<<originalReturn.y0<<" Y1 "<<exact.y1<<' '<<originalReturn.y1
            <<" A "<<exact.a<<' '<<originalReturn.a<<" B "<<exact.b<<' '<<originalReturn.b<<'\n';return 1;
  }
  require(exactMemory.publish(*exactJournal)==cm::Status::applied,"native exact voice publication");
  if(!scene){
   const auto readWithoutSource=[&](n::Space s,unsigned address)->std::optional<n::Word>{
    return s==n::Space::x&&address==0x53104?std::nullopt:read(s,address);
   };
   const auto pending=*journal;
   const auto* heapWords=owners.resourceManager.heap.data;
   ti2::note_owner::Context output;
   output.r3=138;
   const auto rejected=n::processVoice(result,entry,readWithoutSource,owners,*journal,&output);
   require(rejected==ti2::note_owner::Status::missingWord&&output.r3==138&&
           owners.resourceManager.free.total==0x8000&&owners.resourceManager.heap.data==heapWords&&
           journal->size()==pending.size(),"late source missing word rollback");
   for(std::size_t i=0;i<journal->size();++i)
    require(journal->at(i)->address==pending.at(i)->address&&journal->at(i)->value==pending.at(i)->value,"onset journal rollback");
  }
  if(!mirror){
   const auto status=n::processVoice(result,entry,read,owners,*journal);
   if(status!=ti2::note_owner::Status::applied){
    std::cerr<<"native scene="<<scene<<" status="<<unsigned(status)<<'\n';return 1;
   }
   require(native.publish(*journal)==cm::Status::applied,"native voice publication");
  }
  for(auto memory:{cm::Area::x,cm::Area::y,cm::Area::p})
   for(unsigned address=0;address<(memory==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++address){
    if(memory==cm::Area::p&&(address==stub||address==stub+1))continue;
    const auto expected=word(original.get(bank(memory),address));
    const auto exactWord=*exactMemory.read(memory,address);
    const auto actual=mirror?exactWord:*native.read(memory,address);
    if(expected!=actual||expected!=exactWord){
     std::cerr<<"RAM scene="<<scene<<" bank="<<unsigned(memory)<<" address="<<std::hex<<address
              <<" native="<<actual<<" exact="<<exactWord<<" original="<<expected<<'\n';return 1;
    }
    ++checks;
   }
  const auto free=word(original.get(MemArea_X,0x53b06));
  require((mirror?*exactMemory.read(cm::Area::x,0x53b06):owners.resourceManager.free.total)==free&&
          (voices?(free>0&&free<0x8000):free==0x8000),"native heap admission");
  ++visits;initialized+=originalCalls;poly+=!mono;held+=mono;mirrored+=mirror;
  const bool primedHeld=mono&&!missingVoice&&!mirror;
  if(primedHeld){
   auto next=ingress;
   next.y1+=0x30000;next.y0-=0x100000;
   loadRegisters(next);
   const auto legatoLA=reg(Reg_LA);
   dsp.setPC(stub);unsigned legatoSteps=0,retriggers=0;
   while(unsigned(dsp.getPC().var)!=returned&&legatoSteps++<65536){
    retriggers+=unsigned(dsp.getPC().var)==0x564b4;dsp.execInterpreter();
   }
   require(unsigned(dsp.getPC().var)==returned&&retriggers==count&&!dsp.hasPendingInterrupts(),"original retained onset nonvacuity");
   exactJournal->clear();
   require(n::process(n::Entry::incoming53337,next,read,*exactJournal,result)==n::Status::applied&&
           result.continuation==n::Continuation::held5347D,"native retained onset");
   const auto retained=ti2::canonical_midi_voice_onset::process(result.continuation,next,read,*exactJournal,exactCalls,stack,legatoLA);
   const auto retainedReturn=captureRegisters();
   if(!retained||!sameRegisters(next,retainedReturn)){
    std::cerr<<"retained scene="<<scene<<" status="<<unsigned(retained.status)<<" entry="<<std::hex<<retained.endpoint
             <<" A="<<next.a<<'/'<<retainedReturn.a<<" B="<<next.b<<'/'<<retainedReturn.b<<'\n';return 1;
   }
   require(native.publish(*exactJournal)==cm::Status::applied,"native retained publication");
   for(auto memory:{cm::Area::x,cm::Area::y,cm::Area::p})
    for(unsigned address=0;address<(memory==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++address){
     if(memory==cm::Area::p&&(address==stub||address==stub+1))continue;
     const auto expected=word(original.get(bank(memory),address));
     const auto actual=*native.read(memory,address);
     if(expected!=actual){
      std::cerr<<"retained RAM scene="<<scene<<" bank="<<unsigned(memory)<<" address="<<std::hex<<address
               <<" native="<<actual<<" original="<<expected<<'\n';return 1;
     }
     ++checks;
    }
   ++legato;
  }
  if(testRelease){
   auto& releasedMemory=mirror?exactMemory:native;
   const RamRead releaseRead{releasedMemory};
   const auto releaseFixture=[&](cm::Area area,unsigned address,int data){
    original.set(bank(area),address,unsigned(data)&0xffffffu);
    require(releasedMemory.write(area,address,data)==cm::Status::applied,"release fixture");
   };
   const bool zero=(scene%4)==0,absent=mono&&(scene%7)==1,newest=primedHeld&&!absent&&(scene&2);
   const bool compact=primedHeld&&!absent&&!newest;
   auto off=ingress;
   off.y0=zero?0:0x310000;
   if(newest)off.y1+=0x30000;
   if(absent)off.y1+=0x90000;
   if(mirror)off.b=n::I(word(zero?0x930000:0x830000))*0x1000000;
   const auto releaseLA=reg(Reg_LA);
   const auto releaseTransmitControl=word(px.read(0xffffc2,Nop));
   ti2::canonical_receiver_services::detail::VoiceCalls<decltype(releaseRead)> releaseSources{{&releaseRead,0}};
   if(scene==0)releaseFixture(cm::Area::x,part+0x111,0x20000);
   if(scene==4){
    releaseFixture(cm::Area::x,0x53c5c,program);releaseFixture(cm::Area::x,0x53c55,0x78000);
    releaseFixture(cm::Area::x,0x53c57,0x78800);
   }
   if(scene==6){
    releaseFixture(cm::Area::x,0x566b0,1);releaseFixture(cm::Area::x,0x5eead,program);
    auto rejected=off;
    exactJournal->clear();require(exactJournal->stage(0xa0000,138),"release rollback marker");
    const auto abort=ti2::canonical_midi_part_release::process(rejected,releaseRead,*exactJournal,releaseSources,stack,releaseLA);
    require(abort.status==nr::Status::unsupportedCall&&abort.endpoint==0x5efa0&&sameRegisters(rejected,off)&&
            exactJournal->size()==1&&exactJournal->latest(0xa0000)==138,"active Atomizer rollback");
    releaseFixture(cm::Area::x,0x5eead,program+0x80);
   }
   if(scene==7)releaseFixture(cm::Area::y,physical+0x2c,0x30000);
   loadRegisters(off);
   original.set(MemArea_P,stub+1,mirror?0x5231d:zero?0x53337:0x53548);
   dsp.setPC(stub);
   unsigned releaseSteps=0,retainedCallbacks=0,releaseFronts=0;
   bool observedPhysical=false,observedQueue=false,observedCompact=false;
   while(unsigned(dsp.getPC().var)!=returned&&releaseSteps++<65536){
    const auto pc=unsigned(dsp.getPC().var);
    if(pc==0x53548){
     ++releaseFronts;
     if(mirror)require(reg(Reg_SP)==2&&reg(Reg_SSH)==0x56061,"original mirrored Note Off caller");
    }
    retainedCallbacks+=pc==0x564b4;
    observedPhysical|=pc==0x5356b;observedQueue|=pc==0x53d44;observedCompact|=pc==0x5353d;
    dsp.execInterpreter();
   }
   if(unsigned(dsp.getPC().var)!=returned||reg(Reg_SP)!=0||dsp.hasPendingInterrupts()||releaseFronts!=1||
      retainedCallbacks!=(newest?count:0)||observedCompact!=compact||observedQueue!=(scene==4)){
    std::cerr<<"original release scene="<<scene<<" PC="<<std::hex<<unsigned(dsp.getPC().var)
             <<" front="<<releaseFronts<<" retriggers="<<retainedCallbacks<<" expected="<<(newest?count:0)
             <<" compact="<<observedCompact<<" queued="<<observedQueue<<'\n';return 1;
   }
   exactJournal->clear();
   nr::Result releaseResult;
   if(mirror){
    if(!mirrorPublic(off,releaseRead,*exactJournal,stack,releaseLA,zero?0x53337:0x53548,releaseTransmitControl,scene))return 1;
   }else{
    if(zero)require(n::process(n::Entry::incoming53337,off,releaseRead,*exactJournal,result)==n::Status::applied&&
                   result.continuation==n::Continuation::release53548,"native zero-velocity release");
    releaseResult=ti2::canonical_midi_part_release::process(off,releaseRead,*exactJournal,releaseSources,stack,releaseLA);
   }
   const auto originalOff=captureRegisters();
   if(!releaseResult||!sameRegisters(off,originalOff)){
    std::cerr<<"native release scene="<<scene<<" status="<<unsigned(releaseResult.status)<<" entry="<<std::hex<<releaseResult.endpoint
             <<" A="<<off.a<<'/'<<originalOff.a<<" B="<<off.b<<'/'<<originalOff.b<<'\n';return 1;
   }
   require(releasedMemory.publish(*exactJournal)==cm::Status::applied,"native release publication");
   for(auto memory:{cm::Area::x,cm::Area::y,cm::Area::p})
    for(unsigned address=0;address<(memory==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++address){
     if(memory==cm::Area::p&&(address==stub||address==stub+1))continue;
     const auto expected=word(original.get(bank(memory),address));
     const auto actual=*releasedMemory.read(memory,address);
     if(expected!=actual){
      std::cerr<<"release RAM scene="<<scene<<" bank="<<unsigned(memory)<<" address="<<std::hex<<address
               <<" native="<<actual<<" original="<<expected<<'\n';return 1;
     }
     ++releaseChecks;
    }
   ++releases;zeroVelocity+=zero;mirroredOff+=mirror;restoredHeld+=newest;compactedHeld+=compact;
   queuedOff+=observedQueue;physicalOff+=observedPhysical;
   if(testReleaseService){
    // Enter the frame's release consumer from the retained Note Off return.
    // Only the scratch JSR changes. The physical, expanded, work and queue
    // records and original register state all come from the actual event.
    original.set(MemArea_P,stub+1,unsigned(pendingRelease::Entry::service53632));
    for(unsigned pass=0;pass<2;++pass){
     dsp.setPC(stub);
     unsigned steps=0,originalReleases=0,originalWorkDecrements=0;
     while(unsigned(dsp.getPC().var)!=returned&&steps++<65536){
      const auto pc=unsigned(dsp.getPC().var);
      originalReleases+=pc==0x53045;
      originalWorkDecrements+=pc==0x5651d;
      dsp.execInterpreter();
     }
     if(unsigned(dsp.getPC().var)!=returned||reg(Reg_SP)||dsp.hasPendingInterrupts()){
      std::cerr<<"original release service scene="<<scene<<" pass="<<pass
               <<" pc="<<std::hex<<unsigned(dsp.getPC().var)<<std::dec<<'\n';return 1;
     }
     exactJournal->clear();
     pendingRelease::Result serviced;
     const auto status=pendingRelease::process(pendingRelease::Entry::service53632,
                                               off,releaseRead,*exactJournal,serviced);
     if(status!=pendingRelease::Status::applied||!sameRegisters(off,captureRegisters())||
        serviced.releases!=originalReleases||serviced.workDecrements!=originalWorkDecrements){
      std::cerr<<"release service scene="<<scene<<" pass="<<pass<<" status="<<unsigned(status)
               <<" releases="<<serviced.releases<<'/'<<originalReleases
               <<" work="<<serviced.workDecrements<<'/'<<originalWorkDecrements<<'\n';return 1;
     }
     require(releasedMemory.publish(*exactJournal)==cm::Status::applied,"pending release publication");
     for(auto memory:{cm::Area::x,cm::Area::y,cm::Area::p})
      for(unsigned address=0;address<(memory==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++address){
       if(memory==cm::Area::p&&(address==stub||address==stub+1))continue;
       const auto expected=word(original.get(bank(memory),address));
       const auto actual=*releasedMemory.read(memory,address);
       if(expected!=actual){
        std::cerr<<"release service RAM scene="<<scene<<" pass="<<pass<<" bank="<<unsigned(memory)
                 <<" address="<<std::hex<<address<<" native="<<actual<<" original="<<expected<<std::dec<<'\n';
        return 1;
       }
       ++serviceChecks;
      }
     ++serviceVisits;servicedReleases+=serviced.releases;workDecrements+=serviced.workDecrements;
    }
   }
  }
  if(testArp){
   auto& arpMemory=mirror?exactMemory:native;
   const RamRead arpRead{arpMemory};
   const auto arpWord=[&](cm::Area area,unsigned address,int data){
    original.set(bank(area),address,unsigned(data)&0xffffffu);
    require(arpMemory.write(area,address,data)==cm::Status::applied,"ARP fixture");
   };
   const auto arpX=[&](unsigned at,int word){arpWord(cm::Area::x,at,word);};
   const auto arpY=[&](unsigned at,int word){arpWord(cm::Area::y,at,word);};
   const unsigned keyBase=part+0xa1,velocityBase=partY+0xa1,pattern=0x78000;
   const std::array<unsigned,7> modes{{0x51608,0x51622,0x515cb,0x51607,0x51600,0x51601,0x515e6}};
   const unsigned mode=modes[scene%modes.size()];
   const unsigned oldKeys=scene%8==7?16:scene%3==0?0:2;
   const bool scheduledScene=testScheduled&&scene>=28&&scene<49;
   const bool hold=scene&8,sustain=scene&2,phaseStart=scene&4;
   const bool latched=hold&&(scene&16);
   const int arpPitch=0x4a0000+int(scene%11)*0x10000;
   arpX(part+0x95,mode);arpX(part+0x96,1);arpY(partY+0x96,0);
   arpX(part+0x97,keyBase);arpY(partY+0x97,keyBase+oldKeys);
   arpX(part+0x98,0);arpY(partY+0x98,0x51608);
   arpX(part+0x99,0);arpY(partY+0x99,hold?0x10000:0);arpY(partY+0x95,sustain?0x10000:0);
   arpX(part+0x9a,int(oldKeys));arpX(part+0x9b,0);arpY(partY+0x9b,0);
   arpX(part+0x9c,0);arpY(partY+0x9c,*arpRead(n::Space::x,0x48576+scene%17)*64);
   arpX(part+0x9d,pattern);arpY(partY+0x9d,0);
   arpX(part+0x9e,96);arpY(partY+0x9e,pattern);
   arpX(part+0x9f,0);arpY(partY+0x9f,0x600000);
   arpX(part+0xa0,0x400000);arpY(partY+0xa0,0x400000);
   arpY(partY+0x118,scheduledScene&&mono&&mode!=0x51600?0x30000:0);
   arpX(part+0x111,0);arpX(part+0xb1,0);arpX(part+0x93,0);
   arpX(0x566b0,0);arpX(0x48113,0);arpX(0x46eae,keyBase);arpX(0x46eb0,0x640004);
   arpX(0x53eba,phaseStart?1:0);arpX(0x53c5c,0);arpX(0x53c5d,0);arpX(0x53c60,0);
   arpY(0x53eb7,0);arpY(0x53eb8,0);arpY(0x53ec0,0);arpY(0x54145,0x10000);arpY(0x55865,0x10000);
   arpX(pattern,(!scheduledScene&&mode==0x51600&&oldKeys)?-4:0x640004);
   arpX(pattern+1,-3);arpX(pattern+2,-0x10000);
   const std::array<int,7> patternSource{{0x400000,0x10000,0x640000,0x400000,0x20000,0x580000,-0x10000}};
   for(unsigned i=0;i<patternSource.size();++i)arpX(pattern+0x81+i,patternSource[i]);
   for(unsigned i=0;i<=16;++i){
    arpX(keyBase+i,i==0?arpPitch:0x310000+int(i)*0x10000);
    arpY(velocityBase+i,i<oldKeys?0x460000+(latched?1:0):0);
   }
   ti2::canonical_receiver_services::detail::VoiceCalls<decltype(arpRead)> arpSources{{&arpRead,0}};
   const auto compareArpRam=[&](bool scheduled,unsigned phase){
    for(auto memory:{cm::Area::x,cm::Area::y,cm::Area::p}){
     for(unsigned address=0;address<(memory==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++address){
      if(memory==cm::Area::p&&(address==stub||address==stub+1))continue;
      const auto expected=word(original.get(bank(memory),address));
      const auto actual=*arpMemory.read(memory,address);
      if(expected!=actual){
       std::cerr<<"ARP RAM scene="<<scene<<" scheduled="<<scheduled<<" phase="<<phase
                <<" bank="<<unsigned(memory)<<" address="<<std::hex<<address
                <<" native="<<actual<<" original="<<expected<<'\n';return false;
      }
      ++(scheduled?scheduledChecks:arpChecks);
     }
    }
    return true;
   };
   const auto verifyScheduled=[&](n::Registers current,unsigned loopAddress){
    RejectScheduledCalls callbacks;
    const unsigned stop=0x56330;
    ReturnStack frameStack=stack;
    frameStack.top[1]=frameStack.top[0];frameStack.top[0]=stop;++frameStack.size;
    for(unsigned frame=0;frame<6;++frame){
     arpY(0x53eb7,int(0x1000+2*frame));arpY(0x53eb8,0);
     arpY(0x53eba,1);arpY(0x53ec0,0);
     arpX(0x48113,0);
     loadRegisters(current);
     original.set(MemArea_P,stub+1,0x5632e);
     dsp.setPC(stub);
     std::array<ScheduledEvent,16> expected{};
     unsigned steps=0,count=0,originalPulses=0,originalOffs=0,previous=0;
     while(unsigned(dsp.getPC().var)!=stop&&steps++<65536){
      const auto pc=unsigned(dsp.getPC().var);
      if(pc==0x514fd)++originalPulses;
      if(pc==0x53569&&previous==0x515c9)++originalOffs;
      if((pc==0x53379&&(previous==0x515b8||previous==0x515bb))||(pc==0x5348d&&previous==0x515bd)){
       require(count<expected.size(),"scheduled original note count");
       auto& event=expected[count++];
       event={pc,reg(Reg_LA),{}};
       event.stack.size=reg(Reg_SP);
       require(event.stack.size>0&&event.stack.size<=15,"scheduled original note stack");
       for(unsigned i=0;i<event.stack.size;++i)
        event.stack.top[i]=hiword(dsp.readRegs().ss[(event.stack.size-i)&0xfu]).var;
      }
      if(dsp.hasPendingInterrupts())return false;
      previous=pc;
      dsp.execInterpreter();
     }
     TReg5 sc;
     if(unsigned(dsp.getPC().var)!=stop||dsp.hasPendingInterrupts()||reg(Reg_SP)!=1||
        !dsp.readReg(Reg_SC,sc)||sc.var!=1||reg(Reg_SSH)!=returned||reg(Reg_LA)!=loopAddress){
      std::cerr<<"original scheduled ARP scene="<<scene<<" frame="<<frame
               <<" pc="<<std::hex<<unsigned(dsp.getPC().var)<<'\n';return false;
     }
     exactJournal->clear();arpService::Result scheduled;
     if(count&&scheduledNotes==0){
      auto rejected=current;
      auto invalidStack=frameStack;invalidStack.size=64;
      arpService::Result unchanged;unchanged.pulses=73;
      const auto status=arpService::process(arpService::Entry::programs560A6,rejected,arpRead,
                                            *exactJournal,callbacks,unchanged,4096,&invalidStack,loopAddress);
      require(status==arpService::Status::invalidInput&&sameRegisters(current,rejected)&&
              !exactJournal->size()&&!callbacks.attempted&&unchanged.pulses==73,"scheduled ARP invalid-context rollback");
     }
     const auto status=arpService::process(arpService::Entry::programs560A6,current,arpRead,*exactJournal,
                                           callbacks,scheduled,4096,&frameStack,loopAddress);
     if(status!=arpService::Status::applied||!sameRegisters(current,captureRegisters())||
        callbacks.attempted||count!=scheduled.noteOns||scheduled.pulses!=originalPulses||scheduled.noteOffs!=originalOffs){
      std::cerr<<"native scheduled ARP scene="<<scene<<" frame="<<frame<<" status="<<unsigned(status)
               <<" notes="<<scheduled.noteOns<<'/'<<count<<" pulses="<<scheduled.pulses<<'/'<<originalPulses
               <<" offs="<<scheduled.noteOffs<<'/'<<originalOffs<<'\n';return false;
     }
     if(count){
      const auto& note=scheduled.onset;
      const auto& expectedNote=expected[count-1];
      if(note.entry!=expectedNote.entry||note.entryLoopAddress!=expectedNote.loopAddress||
         !note.entryStackKnown||note.entryStack.size!=expectedNote.stack.size||
         !std::equal(note.entryStack.top.begin(),note.entryStack.top.begin()+note.entryStack.size,
                     expectedNote.stack.top.begin())){
       std::cerr<<"scheduled ARP final note context scene="<<scene<<" frame="<<frame<<'\n';return false;
      }
     }
     for(unsigned i=0;i<count;++i){
      scheduledChords+=expected[i].stack.top[0]==0x51554;
      scheduledLegato+=expected[i].entry==0x5348d;
     }
     require(arpMemory.publish(*exactJournal)==cm::Status::applied,"native scheduled ARP publication");
     if(!compareArpRam(true,frame))return false;
     ++scheduledFrames;scheduledPulses+=originalPulses;scheduledNotes+=count;scheduledOffs+=originalOffs;
    }
    return true;
   };
   for(const bool pressed:{true,false}){
    auto arp=ingress;arp.y1=arpPitch;arp.y0=pressed?0x640000:0x230000;
    if(mirror)arp.b=n::I(word(pressed?0x930000:0x830000))*0x1000000;
    const auto arpLA=reg(Reg_LA);
    const auto arpTransmitControl=word(px.read(0xffffc2,Nop));
    loadRegisters(arp);original.set(MemArea_P,stub+1,mirror?0x5231d:pressed?0x53337:0x53548);
    dsp.setPC(stub);unsigned stepsArp=0,keyEntries=0;
    while(unsigned(dsp.getPC().var)!=returned&&stepsArp++<65536){
     const auto pc=unsigned(dsp.getPC().var);
     keyEntries+=pc==(pressed?0x516a4u:0x51768u);
     arpMatrixOn+=pc==0x53372;arpMatrixOff+=pc==0x5355f&&mode==0x51607;
     arpCompiles+=pc==0x5186a;arpLatches+=pc==0x517bc;
     arpEmit+=pc==0x53379&&mode!=0x51607;
     dsp.execInterpreter();
    }
    if(unsigned(dsp.getPC().var)!=returned||reg(Reg_SP)||dsp.hasPendingInterrupts()||keyEntries!=1){
     std::cerr<<"original ARP scene="<<scene<<" pressed="<<pressed<<" PC="<<std::hex<<unsigned(dsp.getPC().var)
              <<" key_entries="<<keyEntries<<'\n';return 1;
    }
    exactJournal->clear();
    namespace release=ti2::canonical_midi_part_release;
    nr::Result arpResult;
    if(mirror){
     if(!mirrorPublic(arp,arpRead,*exactJournal,stack,arpLA,pressed?0x53337:0x53548,arpTransmitControl,scene))return 1;
    }else{
     if(pressed)require(n::process(n::Entry::incoming53337,arp,arpRead,*exactJournal,result)==n::Status::applied&&
                        result.continuation==n::Continuation::arp516A4,"native ARP Note On");
     const auto endpoint=pressed?release::Entry::arpNoteOn516A4:release::Entry::noteOff53548;
     arpResult=release::process(endpoint,arp,arpRead,*exactJournal,arpSources,stack,arpLA);
    }
    const auto originalArp=captureRegisters();
    if(!arpResult||!sameRegisters(arp,originalArp)){
     std::cerr<<"native ARP scene="<<scene<<" pressed="<<pressed<<" status="<<unsigned(arpResult.status)
              <<" entry="<<std::hex<<arpResult.endpoint<<" A="<<arp.a<<'/'<<originalArp.a<<" B="<<arp.b<<'/'<<originalArp.b<<'\n';
     for(unsigned i=0;i<8;++i){
      if(arp.r[i]!=originalArp.r[i])std::cerr<<"R"<<i<<' '<<arp.r[i]<<' '<<originalArp.r[i]<<'\n';
      if(arp.n[i]!=originalArp.n[i])std::cerr<<"N"<<i<<' '<<arp.n[i]<<' '<<originalArp.n[i]<<'\n';
      if(arp.m[i]!=originalArp.m[i])std::cerr<<"M"<<i<<' '<<arp.m[i]<<' '<<originalArp.m[i]<<'\n';
     }
     std::cerr<<"X0 "<<arp.x0<<'/'<<originalArp.x0<<" X1 "<<arp.x1<<'/'<<originalArp.x1
              <<" Y0 "<<arp.y0<<'/'<<originalArp.y0<<" Y1 "<<arp.y1<<'/'<<originalArp.y1<<'\n';return 1;
    }
    require(arpMemory.publish(*exactJournal)==cm::Status::applied,"native ARP publication");
    if(!compareArpRam(false,pressed))return 1;
    ++arpEvents;arpMirrored+=mirror;
    if(scheduledScene&&pressed&&!verifyScheduled(arp,arpLA))return 1;
   }
  }
 }
 std::cout<<"PASS uncut P53337 physical/work allocation and P564CB source initialization"
          <<" visits="<<visits<<" poly="<<poly<<" held="<<held<<" initialized="<<initialized
          <<" register_leaves="<<leaves<<" fresh_prefixes="<<freshPrefixes<<" exhausted_prefixes="<<exhausted
          <<" mirrored="<<mirrored<<" legato="<<legato<<" full_register_returns="<<visits+legato
          <<" exact_compared_words="<<checks<<" max_error=0\n";
 if(testRelease)std::cout<<"PASS uncut P53548 and zero-velocity P53337 release"
     <<" releases="<<releases<<" zero_velocity="<<zeroVelocity<<" mirrored="<<mirroredOff
     <<" restored_held="<<restoredHeld<<" compacted_held="<<compactedHeld<<" queued="<<queuedOff
     <<" physical="<<physicalOff<<" full_register_returns="<<releases<<" exact_compared_words="<<releaseChecks
     <<" max_error=0\n";
 if(testReleaseService){
  require(serviceVisits==2*releases&&servicedReleases&&workDecrements,"missing retained physical/work release paths");
  std::cout<<"PASS retained Note On/Off through later P53632 release consumption"
           <<" visits="<<serviceVisits<<" physical_releases="<<servicedReleases<<" work_decrements="<<workDecrements
           <<" exact_compared_words="<<serviceChecks<<" max_error=0\n";
 }
 if(testArp){
  require(arpMatrixOn&&arpMatrixOff&&arpCompiles&&arpLatches&&arpEmit,"missing original ARP input paths");
  std::cout<<"PASS uncut P516A4/P51768 ARP input and real voice destinations"
      <<" key_events="<<arpEvents<<" mirrored="<<arpMirrored<<" matrix_on="<<arpMatrixOn<<" matrix_off="<<arpMatrixOff
      <<" compiles="<<arpCompiles<<" latch_cleanup="<<arpLatches<<" nonmatrix_ordinary="<<arpEmit
      <<" full_register_returns="<<arpEvents<<" exact_compared_words="<<arpChecks<<" max_error=0\n";
 }
 if(testScheduled){
  require(scheduledFrames==126&&scheduledPulses&&scheduledNotes&&scheduledChords&&scheduledLegato&&scheduledOffs,
          "missing original scheduled ARP paths");
  std::cout<<"PASS retained input to P5632E/P560A6 scheduled ARP and exact final note-call context"
           <<" frames="<<scheduledFrames<<" pulses="<<scheduledPulses<<" notes="<<scheduledNotes
           <<" chord="<<scheduledChords<<" legato="<<scheduledLegato<<" releases="<<scheduledOffs
           <<" exact_compared_words="<<scheduledChecks<<" max_error=0\n";
 }
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

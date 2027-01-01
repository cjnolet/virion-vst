#pragma once
#include "ti2_canonical_memory.hpp"
#include <dsp_lab/runtime_addressing.hpp>
#include "ti2_canonical_registers.hpp"
#include "ti2_program_context.hpp"
#include "ti2_primary_word_ingress.hpp"

namespace virion::ti2::canonical_primary {
using Word=wave_cache::Word;using I=wave_cache::I;using Area=canonical_memory::Area;using Journal=program_context::Journal;using Registers=canonical_registers::State;
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedCode,unsupportedAddressing};
struct Result {Registers registers;unsigned frames=0,crossings=0,secondCrossings=0,skips=0;bool silent=false;};
// One actual P430 source visit in an explicit ordinary or alternate code epoch. Geometry, sample atlas, interpolation
// tables, physical histories, global scratch and code patches remain canonical.
// Register identity is explicit: the present semantic loop contract requires
// actual linear M0..M5 and actual M6=frames-1, never guessed default modifiers.
template<class Read,class WriteJournal=Journal>class Memory {
public:
 const Read& original;WriteJournal& journal;Status status=Status::applied;
 bool cold=false,spectralSecond=false,sync=false;std::optional<unsigned> returnedN2{},returnedN6{};
 Word get(Area area,unsigned at)noexcept {
  if(status!=Status::applied)return 0;const auto key=canonical_memory::Owner::key(area,at);if(!key){status=Status::invalidAddress;return 0;}
  auto v=journal.latest(*key);if(!v)v=original(area,at);if(!v||!wave_cache::word(*v)){status=Status::missingWord;return 0;}return *v;
 }
 void put(Area area,unsigned at,Word value)noexcept {
  if(status!=Status::applied)return;const auto key=canonical_memory::Owner::key(area,at);if(!key){status=Status::invalidAddress;return;}
  if(!wave_cache::word(value)){status=Status::invalidInput;return;}if(!journal.stage(*key,value))status=Status::capacity;
 }
 Word readX(int at)noexcept{return get(Area::x,unsigned(at)&0xffffffu);}Word readY(int at)noexcept{return get(Area::y,unsigned(at)&0xffffffu);}
 void writeX(int at,Word v)noexcept{put(Area::x,unsigned(at)&0xffffffu,v);}void writeY(int at,Word v)noexcept{put(Area::y,unsigned(at)&0xffffffu,v);}
 void code(unsigned target,unsigned source)noexcept{const auto value=get(Area::p,source);put(Area::p,target,value);}
 void observeSource(unsigned kind,int r2,I fraction)noexcept {
  if(kind==0){put(Area::y,0x46a58,Word(dsp_lab::sign_extend(unsigned(r2)&0xffffffu,24)));put(Area::y,0x46a59,Word(fraction));}
  else if(kind==1){put(Area::p,0x4c3,0);put(Area::p,0x4f864,0);}
  else if(kind==2&&!cold){
   if(sync)put(Area::p,spectralSecond?0x508:0x4f7,0);
   else if(spectralSecond)put(Area::p,0x4ec,0);
   else if(readY(0x46a60)<=0x100000)put(Area::p,0x498,0);
  }else if(kind==3){if(readY(0x46a5f)<=0x100000){put(Area::p,0x478,0);put(Area::p,0x4f82c,0);}}
  else if(kind==4)returnedN2=unsigned(r2)&0xffffffu;
  else if(kind==5)returnedN6=2;
 }
 template<class Loop>void firstCallback(Loop& loop,bool saw)noexcept {
  if(saw){loop.x0=readY(0xb20);writeX(0xb20,Word(loop.x0));code(0x472,0x5a6);code(0x478,0x5a8);code(0x4f82c,0x5a8);}
  else {code(0x472,0x5a7);code(0x4c3,0x5a9);code(0x4f864,0x5a9);}
 }
 template<class Loop>void secondCallback(Loop& loop)noexcept {
  code(0x48c,spectralSecond?0x5ab:0x5aa);if(spectralSecond)put(Area::p,0x4da,0);else code(0x4da,0x5b2);
  loop.a=I(readY(0x46a4d))*classic_detail::Q;sync=loop.a!=0;
  if(sync){
   put(Area::p,spectralSecond?0x4ec:0x498,0);if(spectralSecond)put(Area::p,0x507,0);
   code(0x481,0x5b0);code(0x4cf,0x5b0);
   if(spectralSecond)code(0x508,0x5af);else {code(0x507,0x5b1);code(0x4f7,0x5ae);}
  }else {put(Area::p,0x481,0);put(Area::p,0x4cf,0);code(spectralSecond?0x4ec:0x498,spectralSecond?0x5ad:0x5ac);}
 }
};
template<class Read,class WriteJournal>Status process(const primary_word::Visit& visit,const Registers& input,
        const Read& original,WriteJournal& writes,Result& output)noexcept {
 using namespace classic_detail;
 for(unsigned i=0;i<8;++i)if(input.r[i]>0xffffffu||input.n[i]>0xffffffu||input.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(input.x0)||!wave_cache::word(input.x1)||!wave_cache::word(input.y0)||!wave_cache::word(input.y1)||input.a!=wrap(input.a)||input.b!=wrap(input.b))return Status::invalidInput;
 if(!visit.qualityCode)return Status::unsupportedCode;
 const bool alternate=*visit.qualityCode==quality_owner::OscillatorCode::alternate;
 if(!alternate&&*visit.qualityCode!=quality_owner::OscillatorCode::ordinary)return Status::unsupportedCode;
 if(input.r[0]<0x50||input.r[0]>=0x20000-50||input.r[6]!=0xc00||input.n[0]!=0x17||visit.frames55FD9<64||visit.frames55FD9>512||visit.exponent55FDA<6||visit.exponent55FDA>9||visit.frames55FD9!=(1u<<visit.exponent55FDA)||!wave_cache::word(visit.partTargetYD))return Status::invalidInput;
 for(unsigned i=0;i<6;++i)if(input.m[i]>0xffffff||(input.m[i]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
 if(input.m[6]!=visit.frames55FD9-1)return Status::unsupportedAddressing;
 auto pending=writes;Memory<Read,WriteJournal> memory{original,pending};
 const auto frames=memory.get(Area::y,0x55fd9),exponent=memory.get(Area::y,0x55fda),unit=memory.get(Area::y,0x16);
 if(memory.status!=Status::applied)return memory.status;
 if(frames!=Word(visit.frames55FD9)||exponent!=Word(visit.exponent55FDA)||unit!=1)return Status::invalidInput;
 const auto first=memory.readY(0x46a50),second=memory.readY(0x46a51),inner=memory.readY(0x46a5c),outer=memory.readY(0x46a5d);
 if(memory.status!=Status::applied)return memory.status;
 if((first!=0x54a&&first!=0x559)||(second!=0x564&&second!=0x584)||(alternate?(inner!=2||outer<64):(inner<64||outer!=1)))return Status::unsupportedCode;
 memory.spectralSecond=second==0x584;memory.sync=memory.readY(0x46a4d)!=0;
 memory.put(Area::y,0x46a5c,alternate?inner:frames);memory.put(Area::y,0x46a5d,alternate?frames:outer);
 primary_word::detail::SourceLoop<Memory<Read,WriteJournal>> loop(memory);
 const int physical=int(input.r[0]);loop.r={physical+0x17,0xb20,first,physical+0x1a,0xb1c,physical+0x1a,0xc00,0};
 loop.r[7]=int(input.r[7]);loop.a=input.a;loop.b=input.b;loop.x0=input.x0;loop.x1=frames;loop.y0=input.y0;loop.y1=input.y1;
 const bool cold=memory.readY(0x46a4f)!=0,saw=first==0x54a;
 if(cold){
  memory.cold=true;memory.put(Area::y,0x46a4f,0);memory.writeY(0x46a49,memory.readY(0x46a47));memory.writeY(0x46a4a,memory.readY(0x46a48));
  loop.initializeFirstPitch();memory.firstCallback(loop,saw);loop.r[2]=second;
  ++loop.r[0];loop.r[5]+=6;loop.r[0]+=6;loop.r[1]+=3;memory.secondCallback(loop);loop.deferredSecondPitchUpdate();
  loop.r[5]-=6;loop.r[1]-=3;loop.r[0]-=7;
  for(unsigned at:{0x4f7u,0x498u,0x508u,0x4ecu})memory.put(Area::p,at,0);
  memory.cold=false;
 }else {memory.firstCallback(loop,saw);loop.r[2]=second;memory.secondCallback(loop);}
 const bool coupled=memory.readY(0x46a52)!=0;
 if(visit.splitSources&&(alternate||!coupled))return Status::unsupportedCode;
 if((coupled||alternate)&&(visit.couplingMode!=0x685&&visit.couplingMode!=0x6a0&&visit.couplingMode!=0x6aa&&visit.couplingMode!=0x6bc))return Status::unsupportedCode;
 Result result;result.registers=input;result.frames=visit.frames55FD9;
 const I gate=I(memory.readY(physical+0x23))+memory.readX(0xb1f)+memory.readY(0x46a53);
 result.silent=!coupled&&gate>=-1&&gate<=1;
 if(memory.status!=Status::applied)return memory.status;
 const auto capture=[&](const auto& core){
  for(unsigned i=0;i<8;++i)result.registers.r[i]=unsigned(core.r[i])&0xffffffu;
  result.registers.r[6]=input.r[6];result.registers.a=core.a;result.registers.b=core.b;
  result.registers.x0=Word(core.x0);result.registers.x1=Word(core.x1);result.registers.y0=Word(core.y0);result.registers.y1=Word(core.y1);
 };
 if(result.silent){
  for(unsigned i=0;i<result.frames;++i)memory.writeY(0xc00+i,0);
  capture(loop);result.registers.a=gate*Q;result.registers.b=0;result.registers.x0=unit;result.registers.y0=frames;
 }else {
  if(coupled||alternate){memory.writeX(0xb21,memory.readY(physical+0x1f));memory.writeY(0xb1e,memory.readY(physical+0x23));}
  else memory.writeY(0xb1d,memory.readY(physical+0x23));
  const auto prime=[&](auto& core){
   core.a=I(memory.readX(physical+0x1a))*Q;
   core.b=I(memory.readX(physical+0x17))*Q+2*I(memory.readY(0xb1c))*memory.readY(physical+0x17);
   core.e=ext(core.b);if(core.e)core.b+=I(memory.readY(0xb1b))*Q;
   core.x0=memory.readY(physical+0x18);core.x1=memory.readX(physical+0x18);core.y0=frames;core.y1=memory.readY(physical+0x23);core.init=true;
  };
  if(coupled||alternate){
   PrimaryCoupledLoop<Memory<Read,WriteJournal>> both(memory);both.r=loop.r;prime(both);both.pendingSecond=!cold;both.spectralSecond=memory.spectralSecond;
   both.saw=saw;both.splitSources=visit.splitSources;both.sourceMix=visit.partTargetYD;both.sync=memory.sync;both.ring=visit.ringModulation;
   const auto amount=memory.readY(0x46a4b);both.modulationAddress=memory.readY(0x46a4c);
   both.modulationMode=!amount?0:visit.couplingMode==0x6bc?4:visit.couplingMode==0x6a0?1:visit.couplingMode==0x6aa?2:both.sync?3:0;
   if(alternate)both.renderAlternate(result.frames);else both.render(result.frames);result.crossings=both.crosses;result.secondCrossings=both.secondCrosses;result.skips=both.skips;capture(both);
  }else {prime(loop);loop.sourceMix=visit.partTargetYD;loop.saw=saw;loop.render(result.frames);result.crossings=loop.crosses;result.skips=loop.skips;capture(loop);}
  result.registers.y0=memory.readY(int(result.registers.r[4]));result.registers.x0=memory.readY(0xb23);
  if(coupled||alternate){result.registers.a=I(memory.readY(0x46a5c))*Q;result.registers.x0=2;result.registers.r[0]=unsigned(memory.readX(2))&0xffffffu;}
 }
 result.registers.n[0]=6;result.registers.n[1]=2;result.registers.n[4]=2;result.registers.n[5]=6;
 if(memory.returnedN2)result.registers.n[2]=*memory.returnedN2;
 if(memory.returnedN6)result.registers.n[6]=*memory.returnedN6;
 if(alternate&&!result.silent){
  // Actual P4F7D2 instruction order, including overlapping source/output reads.
  const auto transfer=[](I value){return Word(dsp_lab::runtime::floorShiftClampI64x2<24,24>({value,0})[0]);};
  auto& r=result.registers;
  const auto advance=[&](unsigned index){
   const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],Word(dsp_lab::sign_extend(r.n[index],24)),r.m[index],dsp_lab::runtime::AddressDirection::add);
   if(!next){memory.status=Status::unsupportedAddressing;return;}r.r[index]=*next;
  };
  r.n[0]=result.frames/2-1;
  r.b=wrap((I(0x7fffff)-std::max(memory.readY(0x46a55),memory.readY(0x46a56)))*Q);
  const auto rate=memory.readX(0x48167);r.a=wrap(I(rate)*Q+r.b);r.x1=transfer(r.a);
  r.a=std::max<I>(0,wrap(I(rate)*Q-r.b));r.y1=transfer(r.a);
  r.r[2]=(r.r[6]+1)&0xffffffu;r.n[2]=r.n[6];r.x0=memory.readX(int(r.r[0]+0x23));
  r.y0=memory.readY(int(r.r[6]));r.a=wrap(I(r.y0)*Q-2*I(r.x1)*r.x0);
  r.a=wrap(r.a+2*I(r.y1)*r.y0);r.x0=memory.readY(int(r.r[2]));r.b=I(r.x0)*Q;
  r.b=wrap(r.b-2*I(r.x1)*r.y0);memory.writeY(int(r.r[6]),transfer(r.a));advance(6);
  r.b=wrap(r.b+2*I(r.x0)*r.y1);r.y0=memory.readY(int(r.r[6]));r.a=I(r.y0)*Q;
  for(unsigned i=0;i<r.n[0];++i){
   r.a=wrap(r.a-2*I(r.x1)*r.x0);memory.writeY(int(r.r[2]),transfer(r.b));advance(2);
   r.a=wrap(r.a+2*I(r.y1)*r.y0);r.x0=memory.readY(int(r.r[2]));r.b=I(r.x0)*Q;
   r.b=wrap(r.b-2*I(r.x1)*r.y0);memory.writeY(int(r.r[6]),transfer(r.a));advance(6);
   r.b=wrap(r.b+2*I(r.x0)*r.y1);r.y0=memory.readY(int(r.r[6]));r.a=I(r.y0)*Q;
  }
  memory.writeY(int(r.r[2]),transfer(r.b));advance(2);memory.writeX(int(r.r[0]+0x23),r.x0);
 }
 if(memory.status!=Status::applied)return memory.status;writes=pending;output=result;return Status::applied;
}
// Source-word interface for a native caller which does not retain firmware
// volatile registers. Only actual AGU modifiers and the alternate output's N6
// are incoming execution dependencies. P430 establishes its own physical R0,
// C00 output cursor and N0=$17; loop arithmetic overwrites the other local
// scratch before it can affect canonical memory. No returned register claim.
struct WordContext {std::array<unsigned,8> modifiers{};unsigned alternateN6=0;};
struct WordResult {unsigned frames=0,crossings=0,secondCrossings=0,skips=0;bool silent=false;};
template<class Read,class WriteJournal>Status processWords(const primary_word::Visit& visit,const WordContext& context,
        const Read& read,WriteJournal& writes,WordResult& output)noexcept {
 Memory<Read,WriteJournal> memory{read,writes};const auto physical=memory.readX(2);
 if(memory.status!=Status::applied)return memory.status;
 Registers entry;entry.r[0]=unsigned(physical)&0xffffffu;entry.r[6]=visit.sourceR6;entry.n[0]=0x17;
 entry.n[6]=context.alternateN6;entry.m=context.modifiers;
 Result result;const auto status=process(visit,entry,read,writes,result);
 if(status!=Status::applied)return status;
 output={result.frames,result.crossings,result.secondCrossings,result.skips,result.silent};return Status::applied;
}

// The joined native voice observes the final P430 image only. Its preceding
// control transaction still forwards every write into the source. P430 has
// no external I/O, so repeated inner-loop phase/history stores can coalesce
// before appending the final image to the caller's ordered journal.
template<class Read,class WriteJournal>Status processWordImage(const primary_word::Visit& visit,const WordContext& context,
        const Read& read,WriteJournal& writes,WordResult& output)noexcept {
 dsp_lab::runtime::LatestWriteJournal<Word,unsigned,8192> image;
 const auto forwarded=[&](Area area,unsigned address)->std::optional<Word>{
  const auto key=canonical_memory::Owner::key(area,address);
  if(!key)return {};
  const auto previous=writes.latest(*key);
  return previous?previous:read(area,address);
 };
 WordResult result;
 const auto status=processWords(visit,context,forwarded,image,result);
 if(status!=Status::applied)return status;
 auto pending=writes;
 for(std::size_t i=0;i<image.size();++i){
  const auto* store=image.at(i);
  if(!pending.stage(store->address,store->value))return Status::capacity;
 }
 writes=pending;output=result;return Status::applied;
}
} // namespace virion::ti2::canonical_primary

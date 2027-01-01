#pragma once
#include <virion/ti2_canonical_activation.hpp>
#include <virion/ti2_canonical_remaining_controls.hpp>
#include <virion/ti2_canonical_frame_service.hpp>
#include <virion/ti2_canonical_voice_initialization.hpp>
#include <virion/ti2_canonical_note_release.hpp>
#include <virion/ti2_canonical_midi_echo.hpp>
#include <virion/ti2_canonical_note_on.hpp>
#include <utility>
namespace virion::ti2::canonical_arpeggiator {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedCall,budgetExceeded,missingContext};
enum class Entry:unsigned {service5148C=0x5148c,pulse514FD=0x514fd,noteWords51569=0x51569,retrigger51585=0x51585,align51597=0x51597,on5159F=0x5159f,on515A3=0x515a3,off515BF=0x515bf,played515CB=0x515cb,random515E6=0x515e6,chord51600=0x51600,direction51601=0x51601,up51607=0x51607,up51608=0x51608,findUp51610=0x51610,down51622=0x51622,findDown5162A=0x5162a,wrapUp5163B=0x5163b,wrapDown5166F=0x5166f,compact517DD=0x517dd,compile5186A=0x5186a,user5191F=0x5191f,programs560A6=0x560a6};
struct Result {unsigned pulses=0,noteOns=0,noteOffs=0,callbacks=0,programs=0,echoes=0;canonical_note_release::Result released{};canonical_note_on::Statistics onset{};};
namespace detail {
template<class Read,class Writes,class Calls>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;Calls&calls;unsigned remaining;Result result{};Status issue=Status::applied;canonical_registers::ReturnStack actualStack{};bool stackKnown=false;std::optional<unsigned> actualLoopAddress=std::nullopt;
 static constexpr I q=0x1000000;
 bool good()const noexcept{return io.status==canonical_clock::Status::applied&&issue==Status::applied;}
 Status outcome()const noexcept {using S=canonical_clock::Status;switch(io.status){case S::applied:return issue;case S::missingWord:return Status::missingWord;case S::invalidAddress:return Status::invalidAddress;case S::capacity:return Status::capacity;case S::invalidInput:return Status::invalidInput;default:return Status::unsupportedCall;}}
 static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}
 static I left(I value,unsigned count=1)noexcept{return canonical_clock::detail::shift(value,count);}
 template<unsigned N>static I right(I value)noexcept{return dsp_lab::runtime::detail::floorShiftI64<N>(value);}
 static Word transfer(I value)noexcept{return wave_cache::transfer(value);}
 static Word word(I value)noexcept{return canonical_clock::detail::raw(value);}
 static Word low(I value)noexcept{return word(value);}static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 Word get(Space s,unsigned at)noexcept{return io.get(s,at);}
 void put(Space s,unsigned at,Word value)noexcept{io.put(s,at,value);}
 unsigned at(unsigned index,int displacement=0)noexcept {
  if(!good())return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],displacement,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!next){issue=Status::unsupportedAddressing;return 0;}return *next;
 }
 void step(unsigned index,int displacement=1)noexcept{r.r[index]=at(index,displacement);}
 Word take(unsigned index,int displacement=1,Space s=Space::x)noexcept{const auto value=get(s,r.r[index]);step(index,displacement);return value;}
 Word px(int offset)noexcept{return get(Space::x,at(1,offset));}Word py(int offset)noexcept{return get(Space::y,at(4,offset));}
 void sx(int offset,Word value)noexcept{put(Space::x,at(1,offset),value);}void sy(int offset,Word value)noexcept{put(Space::y,at(4,offset),value);}
 bool spend()noexcept {if(!good())return false;if(!remaining){issue=Status::budgetExceeded;return false;}--remaining;return true;}
 bool valid()noexcept {
  for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu){issue=Status::invalidInput;return false;}
  for(auto value:{r.x0,r.x1,r.y0,r.y1})if(!wave_cache::word(value)){issue=Status::invalidInput;return false;}
  if(r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55)){issue=Status::invalidInput;return false;}return good();
 }
 template<class Function>bool within(unsigned returned,Function&&function)noexcept {
  if(!good())return false;if(!stackKnown)return function();if(actualStack.size==63){issue=Status::invalidInput;return false;}
  for(unsigned i=actualStack.size;i>0;--i)actualStack.top[i]=actualStack.top[i-1];actualStack.top[0]=returned;++actualStack.size;const bool applied=function();--actualStack.size;for(unsigned i=0;i<actualStack.size;++i)actualStack.top[i]=actualStack.top[i+1];return applied;
 }
 bool primitive(unsigned entry)noexcept {
  if(!good())return false;
  if(entry==0x4fe7e){canonical_voice_initialization::Reject reject;const auto status=canonical_voice_initialization::process(entry,r,io.original,io.writes,reject);using S=canonical_voice_initialization::Status;if(status.status!=S::applied)issue=status.status==S::missingWord?Status::missingWord:status.status==S::capacity?Status::capacity:status.status==S::invalidAddress?Status::invalidAddress:Status::unsupportedCall;return good();}
  const auto status=entry==0x102?canonical_frame_service::process(entry,r,io.original,io.writes):canonical_remaining_controls::process(entry,r,io.original,io.writes);if(status!=canonical_clock::Status::applied)io.status=status;return good();
 }
 bool admit()noexcept {
  if(!good())return false;const auto status=canonical_activation::process(canonical_activation::Entry::admit5419E,r,io.original,io.writes);using S=canonical_activation::Status;
  if(status!=S::applied)issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return good();
 }
 bool retrigger()noexcept {r.a=0;r.r[5]=bits(py(0x9e));sx(0x9d,word(r.r[5]));sx(0x9c,0);sy(0x9d,0);sy(0x96,0);sx(0x98,0);r.x1=0x51608;sy(0x98,r.x1);return good();}
 bool noteWords()noexcept {
  r.r[2]=bits(px(0x97));if(!primitive(0x1df))return false;r.x1=py(0x96);r.x0=0xc0000;r.a=wrap(2*I(r.x1)*r.x0);r.y1=get(Space::x,r.r[2]);r.a=right<1>(r.a);r.y0=get(Space::y,at(2,int(r.n[2])));r.a=I(low(r.a))*q;r.a=wrap(r.a+I(r.y1)*q);r.x0=0x10000;r.y1=transfer(r.a);r.b=I(get(Space::x,0x46eb0))*q;
  const bool less=r.b<I(r.x0)*q;r.x1=r.y0;if(less)r.b=0;r.y0=transfer(r.b);if(less||!good())return good();r.b=wrap(r.b+I(r.x1)*q);r.x0=0x10000;r.b=wrap(r.b-I(0x640000)*q);if(r.b<=0)r.b=I(r.x0)*q;r.y0=transfer(r.b);return good();
 }
 bool echo(bool onset)noexcept {
  if(!spend())return false;const auto status=canonical_midi_echo::process(onset?canonical_midi_echo::Entry::on523EB:canonical_midi_echo::Entry::off523ED,r,io.original,io.writes);if(status!=canonical_clock::Status::applied)io.status=status;else ++result.echoes;return good();
 }
 bool on(bool conditional)noexcept {
  if(conditional){r.x0=px(0x9f);if(bits(r.x0)&4u)return good();}
  r.a=I(r.y0)*q;if(!r.a||!good())return good();r.x0=get(Space::x,0x46eb0);sy(0x9a,r.x0);r.a=I(px(0x95))*q;if(r.a==I(0x51607)*q)return good();r.a=I(get(Space::x,0x48113))*q;if(r.a&&!echo(true))return false;
  r.a=I(py(0x118))*q;r.x0=0x50000;++result.noteOns;
  if(!spend())return false;canonical_receiver_services::detail::VoiceCalls<Read> sources{{&io.original,0}};canonical_note_on::Statistics onset;
  const auto applied=canonical_note_on::process(!r.a||r.a==I(r.x0)*q?canonical_note_on::Entry::on53379:canonical_note_on::Entry::legato5348D,r,io.original,io.writes,sources,onset,stackKnown?&actualStack:nullptr,actualLoopAddress,remaining);using S=canonical_note_on::Status;
  if(!applied){issue=applied.status==S::missingWord?Status::missingWord:applied.status==S::capacity?Status::capacity:applied.status==S::unsupportedAddressing?Status::unsupportedAddressing:applied.status==S::invalidAddress?Status::invalidAddress:applied.status==S::missingContext?Status::missingContext:applied.status==S::invalidInput?Status::invalidInput:Status::unsupportedCall;return false;}
  if(!onset.returned||onset.continuation){issue=Status::invalidInput;return false;}result.onset.entryStack=onset.entryStack;result.onset.entryStackKnown=onset.entryStackKnown;result.onset.entryLoopAddress=onset.entryLoopAddress;result.onset.entry=onset.entry;result.onset.allocations+=onset.allocations;result.onset.initialized+=onset.initialized;result.onset.queued+=onset.queued;result.onset.skippedAllocations+=onset.skippedAllocations;return good();
 }
 bool off()noexcept {
  r.a=I(px(0x95))*q;if(r.a==I(0x51607)*q||!good())return good();r.a=I(get(Space::x,0x48113))*q;if(r.a&&!echo(false))return false;++result.noteOffs;
  if(!spend())return false;canonical_note_release::Result released;const auto status=canonical_note_release::process(canonical_note_release::Entry::queued53569,r,io.original,io.writes,released);using S=canonical_note_release::Status;
  if(status!=S::applied){issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::invalidAddress?Status::invalidAddress:status==S::budgetExceeded?Status::budgetExceeded:Status::invalidInput;return false;}
  result.released.releases+=released.releases;result.released.transients+=released.transients;result.released.queued=result.released.queued||released.queued;result.released.physical=result.released.physical||released.physical;return good();
 }
 bool compact()noexcept {
  for(;;){if(!spend())return false;r.b=I(get(Space::x,0x46eae))*q;r.a=I(py(0x97))*q-q;r.r[2]=bits(transfer(r.b));if(r.b>r.a)return good();r.y0=transfer(r.a);if(!primitive(0x1df))return false;r.n[5]=r.n[2];bool removed=false;
   do {if(!spend())return false;r.y1=-0x10000;r.a=I(get(Space::y,at(2,int(r.n[2]))))*q;r.b=I(word(r.r[2]))*q;
    if(r.a==I(r.y1)*q){removed=true;break;}const bool less=r.b<I(r.y0)*q;step(2);if(!less)return good();
   }while(good());if(!good()||!removed)return good();
   r.r[5]=at(2,1);r.x0=word(r.r[2]);r.r[0]=bits(px(0x97));r.a=I(word(r.r[0]))*q;const bool before=r.a<I(r.x0)*q;r.x0=get(Space::x,0x46eae);
   if(!before&&r.a!=I(r.x0)*q){step(0,-1);sx(0x97,word(r.r[0]));}
   do {if(!spend())return false;r.x0=get(Space::y,at(5,int(r.n[5])));r.x1=take(5);put(Space::y,at(2,int(r.n[2])),r.x0);put(Space::x,r.r[2],r.x1);step(2);r.b=I(word(r.r[2]))*q;}while(good()&&r.b<=I(r.y0)*q);
   step(2,-1);sy(0x97,word(r.r[2]));
  }
 }
 bool played()noexcept {
  r.r[2]=bits(px(0x97));r.x1=get(Space::x,0x46eae);r.x0=py(0x97);step(2);r.a=I(word(r.r[2]))*q;const bool wrapped=r.a>=I(r.x0)*q;if(wrapped)r.a=I(r.x1)*q;sx(0x97,transfer(r.a));if(!wrapped||!good())return good();r.a=I(py(0x96))*q;r.x0=1;r.a=wrap(r.a+q);r.x0=px(0x96);if(r.a>I(r.x0)*q)r.a=0;sy(0x96,transfer(r.a));return good();
 }
 bool random()noexcept {
  if(!primitive(0x4fe7e))return false;if(r.a<0)r.a=wrap(-r.a);r.x1=get(Space::x,0x46eae);r.b=wrap(I(py(0x97))*q-I(r.x1)*q);r.y1=transfer(r.a);r.a=I(r.x1)*q;r.y0=transfer(r.b);r.a=wrap(r.a+2*I(r.y1)*r.y0);sx(0x97,transfer(r.a));
  if(!primitive(0x4fe7e))return false;if(r.a<0)r.a=wrap(-r.a);r.y1=px(0x96);r.y0=transfer(r.a);r.a=wrap(2*I(r.y1)*r.y0);r.x0=1;r.a=wrap(r.a+2*I(r.y0)*r.x0);sy(0x96,transfer(r.a));return good();
 }
 bool find(bool ascending)noexcept {
  r.r[2]=bits(get(Space::x,0x46eae));if(ascending)r.r[5]=r.r[2];r.y1=px(0x98);r.x1=py(0x97);if(!ascending)r.r[5]=r.r[2];r.b=I(ascending?0x7f0000:0)*q;
  do {if(!spend())return false;r.a=I(take(2))*q;const bool eligible=ascending?r.a>I(r.y1)*q:r.a<I(r.y1)*q;
   if(eligible&&(ascending?r.a<r.b:r.a>r.b)){r.b=r.a;r.r[5]=r.r[2];}
   r.a=I(word(r.r[2]))*q;r.x0=ascending?0x7f0000:0;
  }while(good()&&r.a<I(r.x1)*q);return good();
 }
 bool sorted(bool ascending,bool mayWrap=true)noexcept {
  if(!find(ascending))return false;const bool end=r.b==I(r.x0)*q;step(5,-1);if(end)return mayWrap?wrapSelection(ascending):good();sx(0x97,word(r.r[5]));sx(0x98,transfer(r.b));return good();
 }
 bool wrapSelection(bool ascending)noexcept {
  r.a=I(py(0x96))*q;r.x0=1;r.a=wrap(r.a+(ascending?q:-q));r.x1=0x51601;r.b=I(px(0x95))*q;r.x0=px(0x96);const bool bounce=r.b==I(r.x1)*q;
  if(ascending){const bool beyond=r.a>I(r.x0)*q;r.r[2]=bits(get(Space::x,0x46eae));if(!bounce&&beyond)r.a=0;sy(0x96,transfer(r.a));
   if(bounce&&beyond){sy(0x96,r.x0);r.x1=0x51622;sy(0x98,r.x1);return sorted(false,false);}
  }else {const bool below=r.a<0;r.r[2]=bits(get(Space::x,0x46eae));if(!bounce&&below)r.a=I(r.x0)*q;sy(0x96,transfer(r.a));
   if(bounce&&below){r.x0=0;sy(0x96,0);r.x1=0x51608;sy(0x98,r.x1);return sorted(true,false);}
  }
  r.x1=py(0x97);r.b=I(ascending?0x7f0000:0)*q;
  do {if(!spend())return false;r.a=I(take(2))*q;if(ascending?r.a<r.b:r.a>r.b){r.b=r.a;r.r[5]=r.r[2];}r.a=I(word(r.r[2]))*q;}while(good()&&r.a<I(r.x1)*q);
  step(5,-1);sx(0x97,word(r.r[5]));sx(0x98,transfer(r.b));return good();
 }
 bool choose(unsigned entry)noexcept {
  if(!spend())return false;
  switch(entry){case 0x51600:return good();case 0x515cb:return played();case 0x515e6:return random();case 0x51607:case 0x51608:return sorted(true);case 0x51622:return sorted(false);case 0x51601:r.r[5]=bits(py(0x98));return choose(r.r[5]);default:issue=Status::unsupportedCall;return false;}
 }
 static I rounded(I value)noexcept{return I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({value,0})[0])*q;}
 static I lslWord(I value)noexcept{const auto u=std::uint64_t(value);return wrap(I((u&0xff000000ffffffULL)|(((((u>>24)&0xffffffu)<<1)&0xffffffu)<<24)));}
 bool compile()noexcept {
  sx(0x9f,r.y1);r.b=wrap(I(py(0x9e))*q+0x81*q);r.a=I(word(bits(r.y1)&0xff0000u))*q;r.r[2]=bits(transfer(r.b));
  if(r.a){r.a=wrap(I(0x47b0d)*q+256*I(r.y1));r.x0=0x47b4c;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.r[2]=bits(transfer(r.a));r.r[2]=bits(get(Space::x,r.r[2]));}
  r.b=0;r.r[5]=bits(py(0x9e));
  for(;;){if(!spend())return false;r.y0=py(0x9c);r.x0=py(0x9f);r.a=left(wrap(2*I(r.y0)*r.x0));r.x0=-0x10000;r.y1=transfer(r.a);r.a=I(take(2))*q;if(r.a==I(r.x0)*q)break;
   r.x0=transfer(r.a);r.a=rounded(wrap(2*I(r.x0)*r.y1));r.x0=1;if(!r.a)r.a=I(r.x0)*q;put(Space::x,0xe,transfer(r.a));r.x0=take(2);r.a=I(r.x0)*q;put(Space::y,0xe,r.x0);r.x1=0x20000;
   while(good()&&r.a>=I(r.x1)*q){if(!spend())return false;r.a=wrap(r.a-I(r.x1)*q);r.b=wrap(r.b+I(r.x1)*q);}
   r.y1=transfer(r.a);r.a=right<1>(lslWord(right<16>(r.b)));r.x0=-8388608;r.a=I(low(r.a))*q;if(r.a>0)r.a=wrap(r.a+I(r.x0)*q);r.a=right<7>(wrap(-r.a));if(r.a>I(r.y1)*q)r.a=0;
   r.b=wrap(r.b+r.a);put(Space::x,0xb30,transfer(r.a));r.a=wrap(r.a-I(r.y1)*q);r.x0=0;r.a=wrap(-r.a);r.x1=0x10000;r.y0=transfer(r.b);r.b=wrap(r.b+r.a);put(Space::x,0xb31,transfer(r.a));put(Space::x,0xb32,0);
   if(r.a>=I(r.x1)*q){r.a=wrap(r.a-I(r.x1)*q);put(Space::x,0xb31,r.x1);put(Space::x,0xb32,transfer(r.a));}
   r.x1=px(0xa0);r.x0=py(0xa0);if(bits(r.y0)&0x10000u){r.x1=py(0xa0);r.x0=px(0xa0);}
   r.y0=get(Space::x,0xb30);r.a=wrap(2*I(r.y0)*r.x0);r.y0=get(Space::x,0xb31);r.a=wrap(r.a+2*I(r.x1)*r.y0);r.y0=get(Space::x,0xb32);r.a=left(wrap(r.a+2*I(r.y0)*r.x0));r.x0=transfer(r.a);
   r.a=I(word(bits(get(Space::y,0xe))&0xfe0000u))*q;r.a=wrap(r.a+I(r.x0)*q);r.y0=py(0x9c);r.x0=transfer(r.a);r.a=rounded(wrap(2*I(r.y0)*r.x0));r.y1=get(Space::x,0xe);r.x1=transfer(r.a);r.a=I(r.y1)*q;if(r.a>I(r.x1)*q)r.a=I(r.x1)*q;r.y1=transfer(r.a);r.a=wrap(r.a-I(r.x1)*q);r.y0=transfer(r.a);r.a=I(take(2))*q;r.a=wrap(r.a+I(r.y1)*q);put(Space::x,r.r[5],transfer(r.a));step(5);put(Space::x,r.r[5],r.y0);step(5);
  }
  if(!good())return false;put(Space::x,r.r[5],transfer(r.a));step(5);r.x0=transfer(r.b);r.y0=py(0x9c);r.b=wrap(2*I(r.y0)*r.x0);r.y0=px(0x9e);sx(0x9e,transfer(r.b));r.y1=transfer(r.b);r.r[2]=bits(py(0x9e));r.r[5]=r.r[2];r.b=wrap(I(py(0x9d))*q-I(r.y0)*q);
  for(unsigned i=0;i<16;++i)if(r.b<0)r.b=wrap(r.b+I(r.y1)*q);sy(0x9d,transfer(r.b));
  for(;;){if(!spend())return false;r.a=I(take(5,1,Space::y))*q;r.x0=-0x10000;if(r.a==I(r.x0)*q){r.r[5]=r.r[2];continue;}
   r.x1=transfer(r.a);if(r.a<0)r.a=wrap(-r.a);r.x0=0xffff;r.a=I(word(bits(transfer(r.a))&bits(r.x0)))*q;r.b=wrap(r.b-r.a);r.a=I(r.x1)*q;if(r.b>=0)continue;break;
  }
  r.b=wrap(-r.b);sx(0x9d,word(r.r[5]));sx(0x9c,transfer(r.b));r.n[1]=0xa1;if(r.a>0||!good())return good();r.r[5]=at(1,int(r.n[1]));r.b=I(word(r.r[5]))*q;r.x0=py(0x97);put(Space::x,0x46eae,word(r.r[5]));return r.b==I(r.x0)*q?good():release();
 }
 bool user()noexcept {
  sx(0x9f,r.y1);r.b=wrap(I(py(0x9e))*q+0x81*q);r.r[0]=0x47e51;r.r[2]=bits(transfer(r.b));put(Space::y,0x34,transfer(r.b));r.a=I(get(Space::x,0x47e4f))*q;r.x0=0x1f0000;r.x1=0x10000;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.a=right<14>(wrap(r.a+I(r.x1)*q));r.b=right<1>(r.a);r.a=wrap(r.a+r.b+I(0x47e51)*q);put(Space::x,0x51913,transfer(r.a));r.n[0]=2;r.n[3]=2;r.r[3]=r.r[0];
  for(;;){if(!spend())return false;r.y0=get(Space::y,0x16);r.a=I(r.y0)*q;r.x0=get(Space::x,0x51913);for(unsigned i=0;i<3;++i)step(3,int(r.n[3]));
   for(;;){if(!spend())return false;r.b=I(word(r.r[3]))*q;if(r.b>=I(r.x0)*q)break;step(3,int(r.n[3]));step(3,int(r.n[3]));r.x1=take(3,int(r.n[3]));if(!(bits(r.x1)&0x10000u)){r.a=wrap(r.a+I(r.y0)*q);continue;}for(unsigned i=0;i<3;++i)step(3,-int(r.n[3]));break;}
   r.y0=transfer(r.a);r.y1=0x10000;r.x1=take(0,int(r.n[0]));r.a=wrap(2*I(r.y1)*r.x1);r.x1=transfer(r.a);r.a=wrap(2*I(r.x1)*r.y0);r.b=wrap(2*I(r.y1)*r.y0);r.a=right<1>(r.a);r.b=right<1>(r.b);put(Space::x,r.r[2],low(r.a));step(2);put(Space::y,r.r[2],low(r.b));step(2);
   r.a=I(take(0,int(r.n[0])))*q;r.x0=0x10000;if(!r.a)r.a=I(r.x0)*q;r.x1=take(0,int(r.n[0]));if(!(bits(r.x1)&0x10000u))r.a=0;put(Space::x,r.r[2],transfer(r.a));step(2);r.r[0]=r.r[3];r.x0=get(Space::x,0x51913);r.b=I(word(r.r[0]))*q;if(r.b>=I(r.x0)*q)break;
  }
  r.x0=-0x10000;put(Space::x,r.r[2],r.x0);r.r[2]=bits(get(Space::y,0x34));r.a=0;r.x0=4;r.b=I(get(Space::x,at(2,2)))*q;if(!r.b)r.a=I(r.x0)*q;r.y1=transfer(r.a);return compile();
 }
 bool release()noexcept {
  r.a=I(px(0x95))*q;if(r.a==I(0x51600)*q)return chord(false);return noteWords()&&off()&&compact();
 }
 bool chord(bool onset)noexcept {
  r.x1=get(Space::x,0x46eae);sx(0x97,r.x1);
  for(;;){if(!spend()||!noteWords())return false;r.x0=py(0x97);step(2);r.a=I(word(r.r[2]))*q;if(r.a>I(r.x0)*q)return onset?good():wrapSelection(true)&&compact();sx(0x97,transfer(r.a));
   if(onset){put(Space::x,1,word(r.r[1]));put(Space::y,1,word(r.r[4]));if(!within(0x51554,[&](){return on(false);}))return false;r.r[1]=bits(get(Space::x,1));r.r[4]=bits(get(Space::y,1));}
   else if(!off())return false;
  }
 }
 bool pulse()noexcept {
  ++result.pulses;r.a=I(px(0x9c))*q;r.b=I(py(0x9d))*q;r.b=wrap(r.b+q);r.a=wrap(r.a-q);r.r[5]=bits(px(0x9d));sx(0x9c,transfer(r.a));sy(0x9d,transfer(r.b));if(r.a>0||!good())return good();
  for(;;){if(!spend())return false;r.a=I(take(5))*q;r.x0=-0x10000;r.r[2]=bits(py(0x9e));if(r.a==I(r.x0)*q){r.r[5]=r.r[2];r.b=0;continue;}
   put(Space::x,0x46eb0,transfer(r.a));const bool positive=r.a>0,negative=r.a<0;r.x0=0xffff;
   if(positive)r.a=I(word(bits(transfer(r.a))&bits(r.x0)))*q;else if(negative)r.a=wrap(-r.a);
   sx(0x9d,word(r.r[5]));sx(0x9c,transfer(r.a));sy(0x9d,transfer(r.b));if(!good())return false;
   if(positive){if(!compact())return false;r.x0=get(Space::x,0x46eae);r.a=I(py(0x97))*q;if(r.a==I(r.x0)*q)return good();r.a=I(px(0x95))*q;
    if(r.a==I(0x51600)*q)return chord(true);r.r[2]=bits(px(0x95));return choose(r.r[2])&&noteWords()&&on(false);
   }
   if(!release())return false;if(negative)return good();r.r[5]=bits(px(0x9d));r.b=I(py(0x9d))*q;
  }
 }
 bool service()noexcept {
  r.a=I(get(Space::y,0x35))*q;r.a=wrap(I((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(get(Space::y,0x36))));r.y0=get(Space::y,0x37);r.x0=py(0x9b);r.b=wrap(2*I(r.y0)*r.x0);r.b=right<7>(r.b);r.a=wrap(r.a+r.b);r.b=I(px(0x9b))*q;
  r.a=left(wrap(I(std::uint64_t(r.a)&~(std::uint64_t(1)<<46))));r.x0=get(Space::y,0x16);r.b=wrap(r.b-I(r.x0)*q);const bool less=r.a<r.b;if(less)r.b=r.a;else {r.b=wrap(r.b+I(r.x0)*q);r.b=wrap(r.b+I(r.x0)*q);}
  const bool tick=r.a>=r.b;r.y0=low(r.a);if(tick)r.b=r.a;r.a=I(r.x0)*q;if(!tick){r.b=wrap(r.b-I(r.x0)*q);r.a=0;}
  sx(0x9b,transfer(r.b));put(Space::x,0x46eb1,transfer(r.a));
  if(tick){r.x0=get(Space::x,0x53ebd);r.a=right<10>(wrap(2*I(r.y0)*r.x0));r.b=right<10>(I(get(Space::y,0x55865))*q);r.b=wrap(r.b-r.a);r.x0=py(0x9b);r.b=left(wrap(r.b+I(r.x0)*q),10);put(Space::y,0x54145,word(I(std::uint64_t(r.b)>>24)));}
  r.b=I(py(0x9b))*q;r.y1=get(Space::y,0x5586b);r.x1=16;
  if(r.b>I(r.y1)*q){r.b=wrap(r.b-I(r.x1)*q);if(r.b<I(r.y1)*q)r.b=I(r.y1)*q;}else {r.b=wrap(r.b+I(r.x1)*q);if(r.b>I(r.y1)*q)r.b=I(r.y1)*q;}sy(0x9b,transfer(r.b));
  r.r[5]=at(1,int(r.n[1]));put(Space::x,0x46eae,word(r.r[5]));r.y1=px(0x9f);const bool user=bool(bits(r.y1)&2u);r.y1=word(bits(r.y1)&~2u);if(user&&!this->user())return false;
  r.y1=px(0x9f);const bool pattern=bool(bits(r.y1)&1u);r.y1=word(bits(r.y1)&~1u);if(pattern&&!compile())return false;
  r.r[4]=bits(get(Space::y,0));r.r[1]=bits(get(Space::x,0));r.a=0;r.b=I(get(Space::x,0x46eae))*q;r.x0=py(0x97);if(r.b==I(r.x0)*q)return primitive(0x535af);
  r.b=I(px(0x99))*q;r.x0=1;const I previous=r.b;if(previous<0)r.b=wrap(-r.b);if(previous>0)r.b=0;sx(0x115,r.x0);sx(0x99,transfer(r.b));put(Space::x,0x46eaf,transfer(r.b));if(r.b&&!retrigger())return false;
  if(!primitive(0x24c)||!admit())return false;r.r[4]=bits(get(Space::y,0));r.r[5]=r.r[1];r.r[1]=bits(get(Space::x,0));r.a=I(py(0x99))*q;r.x0=get(Space::y,0x17);if(!r.a)put(Space::y,at(5,0x13),r.x0);
  r.b=I(get(Space::x,0x46eb1))*q;if(!r.b||!good())return good();return pulse();
 }
 bool programs()noexcept {
  r.r[1]=0;
  for(;;){if(!spend()||!primitive(0x102))return false;if(!r.a)return good();r.a=I(px(3))*q;r.x0=0x50000;put(Space::x,0x54138,word(r.r[1]));if(r.a>I(r.x0)*q)continue;r.a=I(px(2))*q;if(r.a<I(0x100000)*q)continue;
   r.y1=get(Space::y,0x53eb7);r.y0=get(Space::y,0x53eb8);r.x1=get(Space::y,0x53ec0);put(Space::y,0x35,r.y1);put(Space::y,0x36,r.y0);put(Space::y,0x37,r.x1);r.a=I(get(Space::y,0x53eba))*q;
   if(!r.a){r.a=I(px(3))*q;r.x0=0x40000;if(r.a<=I(r.x0)*q){r.b=I(px(0x3c))*q;r.a=I(px(0x3a))*q;r.a=wrap(I((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(px(0x3b))));put(Space::y,0x37,transfer(r.b));r.b=right<24>(r.b);r.a=wrap(r.a+r.b);put(Space::y,0x35,transfer(r.a));put(Space::y,0x36,low(r.a));}}
   if(!primitive(0x257))return false;r.a=I(px(0x95))*q;r.n[1]=0xa1;put(Space::x,0,word(r.r[1]));put(Space::y,0,word(r.r[4]));if(r.a){++result.programs;if(!within(0x560d5,[&](){return service();}))return false;}r.r[1]=bits(get(Space::x,0x54138));
  }
 }
 bool run(Entry entry)noexcept {
  switch(entry){case Entry::service5148C:return service();case Entry::programs560A6:return programs();case Entry::pulse514FD:return pulse();case Entry::noteWords51569:return noteWords();case Entry::retrigger51585:return retrigger();case Entry::compact517DD:return compact();case Entry::on5159F:return on(true);case Entry::on515A3:return on(false);case Entry::off515BF:return off();case Entry::played515CB:return played();case Entry::random515E6:return random();case Entry::chord51600:case Entry::direction51601:case Entry::up51607:case Entry::up51608:case Entry::down51622:return choose(unsigned(entry));case Entry::findUp51610:return find(true);case Entry::findDown5162A:return find(false);case Entry::wrapUp5163B:return wrapSelection(true);case Entry::wrapDown5166F:return wrapSelection(false);case Entry::align51597:r.x0=get(Space::y,0x48573);sy(0x9d,r.x0);r.y1=px(0x9f);return compile();case Entry::compile5186A:return compile();case Entry::user5191F:return user();}issue=Status::invalidInput;return false;
 }

};
}
template<class Read,class Writes,class Calls>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes,Calls&calls,Result&result,unsigned maximumVisits=4096,const canonical_registers::ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualLoopAddress=std::nullopt)noexcept {
 if((actualEntryStack&&!actualEntryStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return Status::invalidInput;
 auto next=registers;auto pending=writes;auto dependency=calls;detail::Machine<Read,Writes,Calls> machine{next,{read,pending},dependency,maximumVisits};if(actualEntryStack){machine.actualStack=*actualEntryStack;machine.stackKnown=true;}machine.actualLoopAddress=actualLoopAddress;if(!machine.valid()||!machine.run(entry))return machine.outcome();registers=next;writes=pending;calls=std::move(dependency);result=machine.result;return Status::applied;
}
}

#pragma once
#include "ti2_canonical_clock.hpp"
namespace virion::ti2::canonical_midi_dump {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedEntry,exhausted};
struct Result {Status status=Status::applied;unsigned endpoint=0;explicit operator bool()const noexcept{return status==Status::applied;}};
template<class Read,class Writes>class Machine {
public:
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;Result issue{};unsigned remaining;
 Machine(const Read&read,Writes&w,Registers&r,unsigned budget):r(r),io{read,w},remaining(budget){}
 static constexpr I q=0x1000000;
 static I wrap(I a)noexcept{return canonical_clock::detail::wrap(a);}
 static Word word(unsigned a)noexcept{return canonical_clock::detail::raw(a);}
 static unsigned bits(Word a)noexcept{return unsigned(a)&0xffffffu;}
 static Word transfer(I a)noexcept{return wave_cache::transfer(a);}
 static I shift(I a,unsigned n)noexcept{return wrap(I(std::uint64_t(a)<<n));}
 Result result()const noexcept{using S=canonical_clock::Status;const auto s=io.status;return s==S::applied?issue:Result{s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress?Status::invalidAddress:Status::invalidInput,issue.endpoint};}
 bool good()const noexcept{return bool(result());}
 Word x(unsigned a)noexcept{return io.get(Space::x,a);}Word y(unsigned a)noexcept{return io.get(Space::y,a);}
 void sx(unsigned a,Word v)noexcept{io.put(Space::x,a,v);}void sy(unsigned a,Word v)noexcept{io.put(Space::y,a,v);}
 unsigned at(unsigned i,int delta)noexcept{if(!good())return 0;const auto a=dsp_lab::runtime::advanceDsp56300Address24(r.r[i],delta,r.m[i],dsp_lab::runtime::AddressDirection::add);if(!a){issue={Status::unsupportedAddressing,0};return 0;}return *a;}
 void step(unsigned i,int delta)noexcept{r.r[i]=at(i,delta);}Word take(unsigned i)noexcept{const auto v=x(r.r[i]);step(i,1);return v;}
 bool tx()noexcept{return good()&&canonical_clock::detail::transmit(r,io)&&good();}
 bool consume(unsigned endpoint)noexcept{if(!good())return false;if(!remaining){issue={Status::exhausted,endpoint};return false;}--remaining;return true;}
 void controller523FF()noexcept{
  r.a=I(x(0x482be))*q;const bool disabled=r.a<0;r.a=I(y(0x48467))*q;if(disabled||!good())return;const bool global=r.a!=0;r.a=I(y(0x48466))*q;r.x1=x(at(1,0x116));if(!global)r.a=I(r.x1)*q;r.x0=0xf0000;
  r.a=wrap(I((std::uint64_t(r.a)&0xff000000ffffffULL)|(std::uint64_t((std::uint64_t(r.a)>>24)&bits(r.x0))<<24)));r.a=wrap(r.a+r.b);r.b=dsp_lab::runtime::detail::floorShiftI64<4>(r.b);r.b=wrap(I((std::uint64_t(r.b)&0xff000000ffffffULL)|(std::uint64_t((std::uint64_t(r.b)>>24)&0xf0000u)<<24)));r.x1=transfer(r.a);r.a=shift(I(x(0x480cb))*q,4);r.b=I(word(unsigned(std::uint64_t(r.b)>>24)))*q;const auto oldB=r.b;r.b=I(r.x1)*q;r.a=wrap(r.a+oldB);sy(0x34,r.y0);r.y0=transfer(r.a);if(!tx())return;r.y0=transfer(r.b);if(!tx())return;r.y0=r.y1;if(!tx())return;r.y0=y(0x34);tx();
 }
 void sysex52484()noexcept{
  r.a=I(x(0x482be))*q;if(r.a<0||!good())return;r.a=I(y(0x48467))*q;r.b=I(y(0x482e7))*q;r.x0=0x400000;if(r.a)r.b=I(r.x0)*q;sy(0x482e7,transfer(r.b));r.a=shift(I(x(0x480cb))*q,4);r.a=wrap(r.a+I(0x40000)*q);r.y0=transfer(r.a);sy(0x34,r.y0);if(!tx())return;
  r.y0=word(0xf00000);if(!tx())return;r.y0=0;if(!tx())return;r.y0=0x200000;if(!tx())return;r.y0=y(0x34);if(!tx())return;r.y0=0x330000;if(!tx())return;r.y0=0x10000;if(!tx())return;r.y0=y(0x482ed);if(!tx())return;r.y0=y(0x34);if(!tx())return;r.y0=y(0x482e8);if(!tx())return;r.y0=y(0x482e7);if(!tx())return;r.y0=y(0x482e9);if(!tx())return;r.a=wrap(I(y(0x34))*q+I(0x20000)*q);r.y0=transfer(r.a);if(!tx())return;r.y0=y(0x482ea);if(!tx())return;r.y0=word(0xf70000);if(!tx())return;r.y0=0;tx();
 }
 void serialize52453(bool guarded=false)noexcept{
  if(guarded){r.a=I(y(0x481a8))*q;if(!r.a||!good())return;r.a=I(x(0x48145))*q;if(!r.a||!good())return;}
  while(consume(0x52453)){
   r.a=I(y(0x482e8))*q;
   if(r.a==I(0x700000)*q||r.a==I(0x710000)*q){const bool pressure=r.a==I(0x710000)*q;r.a=I(x(pressure?0x48111:0x4810f))*q;r.r[1]=bits(y(0x482e6));if(r.a){r.b=I(word(pressure?0xa00000:0xb00000))*q;r.y1=y(0x482e9);r.y0=y(0x482ea);controller523FF();return;}}
   else if(r.a>I(0x720000)*q){r.r[2]=0x48195;r.y1=y(0x482e9);r.n[2]=2;bool redirect=false;for(unsigned row=0;row<2&&good();++row){r.a=I(take(2))*q;if(r.a==I(r.y1)*q){r.y0=take(2);sy(0x482e8,r.y0);r.y0=x(r.r[2]);sy(0x482e9,r.y0);r.a=I(x(0x48145))*q;if(!r.a||!good())return;redirect=true;break;}step(2,int(word(r.n[2])));}if(redirect)continue;}
   sysex52484();return;
  }
 }
 void dump524D1()noexcept{
  r.a=I(x(0x482e3))*q;r.x0=0x10000;
  if(r.a<0){r.a=I(x(0x482bf))*q;if(r.a||!good())return;r.x0=x(0x48169);sx(0x482e3,r.x0);r.x0=0x47b51;sy(0x482e5,r.x0);r.x0=0x700000;sy(0x482e8,r.x0);r.x0=-0x10000;sy(0x482e9,r.x0);}
  else{if(bits(x(0xffffc2))&2u||!good())return;r.a=wrap(r.a-I(r.x0)*q);r.x0=x(0x48169);if(r.a<0)r.a=0;sx(0x482e3,transfer(r.a));if(r.a>0||!good())return;sx(0x482e3,r.x0);}
  while(consume(0x524e0)){
   r.r[2]=bits(y(0x482e5));r.a=I(y(0x482e9))*q;r.x0=0x10000;r.a=wrap(r.a+I(r.x0)*q);r.x0=0x7f0000;r.b=I(word(r.r[2]))*q;if(r.a>I(r.x0)*q){r.x0=0x710000;if(r.b>=I(0x47d51)*q){r.x0=0x6e0000;if(r.b>=I(0x47e51)*q)r.x0=0x6f0000;}r.a=0;sy(0x482e8,r.x0);}sy(0x482e9,transfer(r.a));r.y0=take(2);step(2,1);sy(0x482e5,word(r.r[2]));step(2,-1);r.b=I(x(r.r[2]))*q;step(2,-1);sy(0x482ea,r.y0);
   constexpr std::array<unsigned,9> targets{{0x52f89,0x519b0,0x519b2,0x519b4,0x519b5,0x5049a,0x504a5,0x535a3,0x52d8d}};bool skipped=false;
   for(unsigned i=0;i<targets.size();++i){r.x0=int(targets[i]);const bool same=r.b==I(r.x0)*q;if(i+1<targets.size())r.x0=int(targets[i+1]);if(same){if(!i){r.x0=0;sx(0x482e3,0);return;}skipped=true;break;}}
   if(skipped)continue;r.a=I(y(0x48467))*q;if(!r.a){r.r[2]=0x48195;r.y1=y(0x482e8);r.y0=y(0x482e9);bool suppressed=false;for(unsigned row=0;row<2&&good();++row){r.x1=take(2);r.a=I(take(2))*q;const bool page=r.a==I(r.y1)*q;r.a=I(take(2))*q;if(page&&r.a==I(r.y0)*q){suppressed=true;break;}}if(suppressed)return;}serialize52453();return;
  }
 }
 void execute(unsigned entry)noexcept{switch(entry){case 0x524d1:dump524D1();break;case 0x52453:serialize52453();break;case 0x5244b:serialize52453(true);break;case 0x523ff:controller523FF();break;case 0x52484:sysex52484();break;default:issue={Status::unsupportedEntry,entry};}}
};
template<class Read,class Writes=Journal>Result process(unsigned entry,Registers&r,const Read&read,Writes&w,unsigned maximumVisits=1024)noexcept{
 if(!maximumVisits)return {Status::invalidInput};for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.n[i]>0xffffffu||r.m[i]>0xffffffu)return {Status::invalidInput};if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};auto returned=r;auto pending=w;Machine<Read,Writes>machine{read,pending,returned,maximumVisits};machine.execute(entry);const auto result=machine.result();if(!result)return result;r=returned;w=pending;return result;
}
}

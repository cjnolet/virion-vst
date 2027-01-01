#pragma once
#include "ti2_canonical_clock.hpp"
namespace virion::ti2::canonical_input_mixer {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=std::int64_t;using Space=wave_cache::Space;using Status=canonical_clock::Status;
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers& r;canonical_clock::detail::IO<Read,Writes> io;static constexpr I unit=0x1000000;
 static I wrap(I a)noexcept{return canonical_clock::detail::wrap(a);}
 static I shift(I a,unsigned n)noexcept{return canonical_clock::detail::shift(a,n);}
 static Word transfer(I a)noexcept{return wave_cache::transfer(a);}
 static Word word(I a)noexcept{return canonical_clock::detail::raw(a);}
 static unsigned bits(Word v)noexcept{return unsigned(v)&0xffffffu;}
 Word get(Space s,unsigned at)noexcept{return io.get(s,at);}
 void put(Space s,unsigned at,Word v)noexcept{io.put(s,at,v);}
 bool move(unsigned index,int n)noexcept{
  if(io.status!=Status::applied)return false;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],n,r.m[index],dsp_lab::runtime::AddressDirection::add);
  if(!next){io.status=Status::invalidAddress;return false;}r.r[index]=*next;return true;
 }
 Word fetch(unsigned index,int n,Space s=Space::x)noexcept{const auto v=get(s,r.r[index]);move(index,n);return v;}
 static I rounded(I a)noexcept{return I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({a,0})[0])*unit;}
 static bool extended(I a)noexcept{return a<-(I(1)<<47)||a>=(I(1)<<47);}
 bool variable(I& a,Word count,bool left)noexcept{
  const int n=int(dsp_lab::sign_extend(unsigned(count)&0x3fu,6));
  const int direction=left?n:-n;if(direction>=0)a=shift(a,unsigned(direction));else for(int i=0;i< -direction;++i)a=canonical_clock::detail::half(a);
  return io.status==Status::applied;
 }
 void context()noexcept{
  // P18E, caller supplies B and the actual address/modulo state.
  r.b=wrap(shift(r.b,3)+I(0x4f000)*unit);r.r[0]=0x20;r.r[1]=bits(transfer(r.b));
  for(unsigned i=0;i<7&&io.status==Status::applied;++i){r.x0=fetch(1,1,Space::y);put(Space::y,r.r[0],r.x0);move(0,1);}
 }
 bool setup(unsigned entry)noexcept{
  if(entry==0x55435){
   const auto argument=dsp_lab::runtime::advanceDsp56300Address24(r.r[1],1,r.m[1],dsp_lab::runtime::AddressDirection::add);if(!argument){io.status=Status::invalidAddress;return false;}
   r.a=I(get(Space::x,*argument))*unit;r.y0=get(Space::y,0x16);r.b=I(r.y0)*unit;r.x0=get(Space::y,0x27);r.b=shift(r.b,1);r.n[4]=bits(r.y0);r.a=wrap(r.a+I(r.x0)*unit);r.n[6]=bits(r.y0);put(Space::y,0x34,transfer(r.b));r.r[4]=r.r[6]=bits(transfer(r.a));r.y0=0x40;return io.status==Status::applied;
  }
  if(entry!=0x55440){io.status=Status::unsupportedCall;return false;}
  r.x1=get(Space::x,r.r[1]+1);r.y0=0x20;r.y1=get(Space::y,0x55247);r.b=I(r.y0)*unit;r.x0=get(Space::y,0x16);r.b=shift(r.b,1);r.n[4]=bits(r.y0);r.a=2*I(r.x0)*r.y1;
  r.a=wrap(r.a+2*I(r.x1)*r.x0);r.x0=get(Space::y,0x27);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.n[6]=bits(r.y0);r.a=shift(r.a,23);put(Space::y,0x34,transfer(r.b));r.r[4]=r.r[6]=bits(transfer(r.a));r.a=I(0x4a000)*unit+I(r.x1)*unit;r.y0=0x100;return io.status==Status::applied;
 }
 bool mixer()noexcept{
  r.r[1]=bits(fetch(3,1));r.r[2]=bits(fetch(3,1));r.n[5]=bits(fetch(3,1));r.r[0]=bits(fetch(3,1));r.n[0]=bits(get(Space::y,0x27));r.r[5]=bits(get(Space::x,r.r[1]));r.n[1]=bits(get(Space::y,0x24));r.n[2]=bits(get(Space::y,0x26));move(0,int(r.n[0]));
  if(!setup(r.r[5]))return false;
  r.b=I(get(Space::x,r.r[1]+3))*unit;r.x0=get(Space::x,r.r[2]);r.r[2]=bits(get(Space::x,r.r[1]+2));const bool add=r.b!=0;
  r.y0=get(Space::x,r.r[2]);r.a=rounded(2*I(r.y0)*r.x0);r.x0=get(Space::y,0x20);if(!add)put(Space::y,r.r[1]+3,r.x0);
  r.b=I(get(Space::x,r.r[3]))*unit;put(Space::x,r.r[3],transfer(r.a));move(3,1);r.a=-r.a;r.r[5]=bits(fetch(3,1));r.b=-r.b;if(extended(r.a))r.b=r.a;
  r.a=wrap(r.a-r.b);if(add){r.x1=fetch(4,int(r.n[4]),Space::y);}else move(4,int(r.n[4]));
  if(r.a){
   if(!variable(r.a,r.x0,false))return false;
   r.x0=fetch(0,1);r.y1=transfer(r.b);r.b=wrap(r.b+r.a);r.y0=transfer(r.a);r.a=I(word(r.n[5]))*unit;const bool shifted=r.a!=0;
   const auto firstOutput=r.x1;
   if(add){
    r.a=shifted?wrap(-2*I(r.x0)*r.y1):wrap(I(firstOutput)*unit-2*I(r.x0)*r.y1);
    if(shifted){r.r[1]=0x34;r.y1=word(r.n[5]);put(Space::y,0x34,r.y1);if(!variable(r.a,r.y1,true))return false;r.a=wrap(r.a+I(firstOutput)*unit);}
    r.x1=fetch(4,int(r.n[4]),Space::y);
   }else{
    r.a=wrap(-2*I(r.x0)*r.y1);if(shifted){r.x1=word(r.n[5]);if(!variable(r.a,r.x1,true))return false;}
   }
   const unsigned count=r.n[1]&0xffffu;if(!count){io.status=Status::invalidInput;return false;}
   for(unsigned i=0;i<count&&io.status==Status::applied;++i){
    r.x0=fetch(0,1);r.y1=transfer(r.b);r.b=wrap(r.b+I(r.y0)*unit);const auto previous=r.a;
    r.a=wrap(-2*I(r.x0)*r.y1);put(add&&shifted?Space::x:Space::y,r.r[6],transfer(previous));move(6,int(r.n[6]));
    if(shifted){if(add)r.y1=get(Space::y,r.r[1]);if(!variable(r.a,add?r.y1:r.x1,true))return false;}
    if(add){r.a=wrap(r.a+I(r.x1)*unit);r.x1=fetch(4,int(r.n[4]),Space::y);}
   }
   put(Space::y,r.r[6],transfer(r.a));return io.status==Status::applied;
  }
  // P553CA/P55413: constant-gain stereo path with its actual ES branch.
  r.n[1]=2;r.r[1]=r.r[0];r.n[6]=bits(get(Space::y,0x34));r.n[0]=r.n[1];r.n[4]=r.n[6];r.x1=word(r.n[5]);r.x0=fetch(1,int(r.n[1]));r.y1=transfer(r.b);if(!variable(r.b,r.x1,true))return false;
  const bool scaled=extended(r.b);if(!scaled)r.y1=transfer(r.b);
  r.a=wrap(-2*I(r.x0)*r.y1);if(add)r.y0=get(Space::y,r.r[6]);r.x0=fetch(0,1);
  if(scaled&&!variable(r.a,r.x1,true))return false;if(add)r.a=wrap(r.a+I(r.y0)*unit);
  r.x0=fetch(0,int(r.n[0]));if(add)r.y0=get(Space::y,r.r[4]);r.b=wrap(-2*I(r.x0)*r.y1);r.x0=fetch(1,int(r.n[1]));
  if(scaled&&!variable(r.b,r.x1,true))return false;if(add)r.b=wrap(r.b+I(r.y0)*unit);
  const unsigned count=r.n[2]&0xffffu;if(!count){io.status=Status::invalidInput;return false;}
  if(!add){
   for(unsigned i=0;i<count&&io.status==Status::applied;++i){
    const auto previousA=r.a;r.a=wrap(-2*I(r.x0)*r.y1);r.x0=fetch(0,int(r.n[0]));put(Space::y,r.r[6],transfer(previousA));move(6,int(r.n[6]));if(scaled&&!variable(r.a,r.x1,true))return false;
    const auto previousB=r.b;r.b=wrap(-2*I(r.x0)*r.y1);r.x0=fetch(1,int(r.n[1]));put(Space::y,r.r[4],transfer(previousB));move(4,int(r.n[4]));if(scaled&&!variable(r.b,r.x1,true))return false;
   }
   put(Space::y,r.r[6],transfer(r.a));put(Space::y,r.r[4],transfer(r.b));return io.status==Status::applied;
  }
  put(Space::y,r.r[6],transfer(r.a));move(6,int(r.n[6]));
  for(unsigned i=0;i<count&&io.status==Status::applied;++i){
   r.a=wrap(-2*I(r.x0)*r.y1);r.x0=fetch(0,int(r.n[0]));if(add)r.y0=get(Space::y,r.r[6]);if(scaled&&!variable(r.a,r.x1,true))return false;if(add)r.a=wrap(r.a+I(r.y0)*unit);put(Space::y,r.r[4],transfer(r.b));move(4,int(r.n[4]));
   r.b=wrap(-2*I(r.x0)*r.y1);r.x0=fetch(1,int(r.n[1]));if(add)r.y0=get(Space::y,r.r[4]);if(scaled&&!variable(r.b,r.x1,true))return false;if(add)r.b=wrap(r.b+I(r.y0)*unit);put(Space::y,r.r[6],transfer(r.a));move(6,int(r.n[6]));
  }
  put(Space::y,r.r[4],transfer(r.b));return io.status==Status::applied;
 }
 bool run(unsigned entry)noexcept{
  if(entry==0x55435)return setup(entry);
  if(entry==0x55395){unsigned next=entry;for(unsigned i=0;i<64&&next==0x55395&&io.status==Status::applied;++i){if(!mixer())return false;next=r.r[5];}if(next!=0x101){io.status=Status::unsupportedCall;return false;}return io.status==Status::applied;}
  if(entry!=0x55948){io.status=Status::unsupportedEntry;return false;}
  if(r.a>=I(0x7e0000)*unit){r.x0=r.a==I(0x7e0000)*unit?0x101:0x5596a;put(Space::x,0x5595e,r.x0);return io.status==Status::applied;}
  r.x0=0;put(Space::x,0x55865,0);put(Space::x,0x55868,0);r.b=I(get(Space::x,0x48293))*unit;if(r.b)return io.status==Status::applied;
  r.b=I(get(Space::y,0x16))*unit;context();r.r[3]=0x5593c;
  unsigned continuation=0x55395;
  for(unsigned calls=0;continuation==0x55395&&calls<64&&io.status==Status::applied;++calls){if(!mixer())return false;continuation=r.r[5];}
  if(continuation!=0x101){io.status=Status::unsupportedCall;return false;}
  r.b=I(6)*unit;context();return io.status==Status::applied;
 }
};
}
template<class Read,class Writes>Status process(unsigned entry,Registers& registers,const Read& read,Writes& writes)noexcept{
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> m{next,{read,pending}};
 if(!m.run(entry))return m.io.status;registers=next;writes=pending;return Status::applied;
}
}

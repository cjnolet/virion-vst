#pragma once
#include "ti2_canonical_retirement.hpp"

namespace virion::ti2::canonical_aligned_allocation {
using namespace canonical_retirement;
using Status=canonical_release::Status;
namespace detail {
template<class Read,class Writes>class Machine:public canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;
public:
 using Base::r;using Base::q;using Base::status;using Base::x;using Base::get;using Base::put;using Base::at;using Base::step;using Base::bits;using Base::word;using Base::transfer;
 Machine(const Read&read,Writes&w,Registers&r):Base{read,w,r}{}
 static I wrap(I value)noexcept{return dsp_lab::sign_extend(std::uint64_t(value)&0xffffffffffffffULL,56);}
 Word takeBack()noexcept{const auto value=x(r.r[0]);step(0,-1);return value;}
 bool good()const noexcept{return status==Status::applied;}
 void finish()noexcept{r.r[3]=bits(x(0x53b07));}
 void run()noexcept{
  r.a=I(x(0x53b06))*q;r.a=wrap(r.a*2);put(0x53b07,word(r.r[3]));r.r[3]=0x53b03;r.y1=0;
  if(!good())return;if(r.a<I(r.y0)*q){r.a=0;finish();return;}
  r.b=I(get(Space::y,0x16))*q;
  unsigned alignment=0;
  do{if(!good())return;if(alignment++==64){status=Status::invalidChain;return;}r.b=wrap(r.b*2);}while(r.b<I(r.y0)*q);
  r.r[0]=bits(x(at(3,1)));r.x0=x(at(3,0));r.b=wrap(-r.b);step(0,-1);r.x1=transfer(r.b);
  for(unsigned row=0;row<4096&&good();++row){
   r.b=I(word(r.r[0]))*q;r.y1=0;if(r.b<=I(r.x0)*q){r.a=0;finish();return;}
   r.b=I(takeBack())*q;r.a=I(takeBack())*q;if(r.b<I(r.y0)*q)continue;
   const auto start=transfer(r.a);r.b=wrap(r.b-I(r.y0)*q);r.y1=start;r.a=wrap(r.a+r.b);
   r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xff000000ffffffULL)|(((std::uint64_t(r.a)>>24)&bits(r.x1))<<24),56);
   r.a=wrap(r.a-2*q);if(r.a<I(r.y1)*q)continue;
   step(0,1);step(0,1);const auto candidate=transfer(r.a);r.a=wrap(r.a-I(r.y1)*q);r.y1=candidate;
   const auto prefix=transfer(r.a);r.b=wrap(r.b-r.a);put(r.r[0],prefix);step(0,-1);r.b=wrap(r.b-2*q);if(!good())return;
   if(r.b){
    r.x1=transfer(r.b);r.b=I(x(r.r[0]))*q;r.b=wrap(r.b+r.a);r.b=wrap(r.b+I(r.y0)*q);r.b=wrap(r.b+2*q);
    if(!r.a){put(r.r[0],transfer(r.b));step(0,1);put(r.r[0],r.x1);}
    else{
     r.r[0]=bits(x(at(3,1)));r.a=I(word(r.r[0]))*q;r.a=wrap(r.a+2*q);step(0,-1);put(at(3,1),transfer(r.a));r.x0=x(at(3,2));if(!good())return;if(r.a>I(r.x0)*q){status=Status::capacity;return;}
     bool inserted=false;
     for(unsigned shift=0;shift<4096&&good();++shift){r.x0=takeBack();r.a=I(takeBack())*q;if(r.a<r.b){put(at(0,4),r.x1);put(at(0,3),transfer(r.b));inserted=true;break;}put(at(0,4),r.x0);put(at(0,3),transfer(r.a));}
     if(!good())return;if(!inserted){status=Status::invalidChain;return;}
    }
   }
   r.r[0]=bits(r.y1);r.b=I(r.y0)*q;r.x0=x(r.r[6]);r.b=wrap(r.b+2*q);put(r.r[6],r.y1);
   bool verified=false;
   for(unsigned retry=0;retry<4096&&good();++retry){put(r.r[0],transfer(r.b));step(0,1);put(r.r[0],r.x0);step(0,1);r.y1=word(r.r[0]);r.a=I(r.y1)*q;step(0,-1);step(0,-1);r.x1=x(r.r[0]);if(r.b==I(r.x1)*q){verified=true;break;}}
   if(!good())return;if(!verified){status=Status::invalidChain;return;}
   r.b=I(x(0x53b06))*q;r.b=wrap(r.b-I(r.y0)*q);r.b=wrap(r.b-2*q);put(0x53b06,transfer(r.b));finish();return;
  }
  if(good())status=Status::invalidChain;
 }
};
}
// Literal P5C422 full data/address state. The authenticated arithmetic-mode
// projection is explicit; unknown CCR bits are neither inferred nor returned.
// A checked-null allocation is applied, including the actual scratch/R3 stores.
// Unknown words, DEBUG exhaustion, capacity or bounded corrupt-chain rejection
// leave the caller's state/journal unchanged. No allocation or firmware runs.
template<class Read,class Writes=Journal>Status process(unsigned actualArithmeticModeWord,Registers&r,const Read&read,Writes&w)noexcept{
 if(actualArithmeticModeWord>0xffffffu||(actualArithmeticModeWord&0x326c00u))return Status::invalidInput;
 auto next=r;auto pending=w;detail::Machine<Read,Writes>machine{read,pending,next};if(!machine.valid())return machine.status;machine.run();if(machine.status!=Status::applied)return machine.status;r=next;w=pending;return Status::applied;
}
}

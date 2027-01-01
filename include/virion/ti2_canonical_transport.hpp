#pragma once
#include <virion/ti2_canonical_clock.hpp>
#include <dsp_lab/runtime_integer.hpp>
namespace virion::ti2::canonical_transport {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_clock::Status;
enum class Entry:unsigned {smooth53F92=0x53f92,reset53FEB=0x53feb,phase53FEE=0x53fee,start540D3=0x540d3,pulse540D6=0x540d6,restart5F3CD=0x5f3cd,reconfigure5F3D1=0x5f3d1,clear5F410=0x5f410,start5F563=0x5f563,stop5F570=0x5f570};
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;static constexpr I q=0x1000000;
 static I wrap(I a)noexcept{return canonical_clock::detail::wrap(a);}static I left(I a,unsigned n)noexcept{return canonical_clock::detail::shift(a,n);}static I half(I a)noexcept{return canonical_clock::detail::half(a);}static Word transfer(I a)noexcept{return wave_cache::transfer(a);}static Word raw(I a)noexcept{return canonical_clock::detail::raw(a);}static unsigned bits(Word a)noexcept{return unsigned(a)&0xffffffu;}
 static I rounded(I a)noexcept{return I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({wrap(a),0})[0])*q;}
 static I magnitude(I a)noexcept{return a<0?-a:a;}
 bool good()const noexcept{return io.status==Status::applied;}
 Word x(unsigned at)noexcept{return io.get(Space::x,at);}Word y(unsigned at)noexcept{return io.get(Space::y,at);}void put(unsigned at,Word a)noexcept{io.put(Space::x,at,a);}void sy(unsigned at,Word a)noexcept{io.put(Space::y,at,a);}
 void lowB(Word a)noexcept{r.b=wrap(I((std::uint64_t(r.b)&0xffffffff000000ULL)|bits(a)));}
 bool divide(Word divisor)noexcept {if(!good())return false;const auto result=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffULL,false,false,false},divisor,24);if(!result){io.status=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(result->accumulator,56);return good();}
 void step4(int delta)noexcept {if(!good())return;const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[4],delta,r.m[4],dsp_lab::runtime::AddressDirection::add);if(!at)io.status=Status::invalidAddress;else r.r[4]=*at;}
 bool smooth()noexcept {
  r.x0=y(0x53ec6);r.y1=y(0x53ebd);r.a=I(r.y1)*q;r.y0=y(0x53ebc);r.a=wrap(r.a-2*I(r.x0)*r.y1);r.a=rounded(wrap(r.a+2*I(r.y0)*r.x0));
  const auto previous=transfer(r.a);r.a=wrap(r.a-I(r.y0)*q);r.y0=previous;r.y1=y(0x53ebe);r.a=wrap(r.a+I(r.y1)*q);sy(0x53ebd,r.y0);r.a=rounded(wrap(r.a-2*I(r.x0)*r.y1));r.x1=transfer(r.a);sy(0x53ebe,transfer(r.a));
  r.a=left(I(y(0x16))*q,15);if(!divide(r.y0))return false;r.b=I(y(0x53eb3))*q;lowB(y(0x53eb4));r.y1=raw(r.a);const auto quotient=raw(r.a);r.a=wrap(2*I(r.y1)*r.x1);sy(0x53ebf,quotient);r.a=dsp_lab::runtime::detail::floorShiftI64<15>(r.a);r.b=wrap(r.b-r.a);r.x0=0;sy(0x53ebb,r.x0);sy(0x53eb5,transfer(r.b));sy(0x53eb6,raw(r.b));
  r.x0=y(0x53ebd);r.a=wrap(I(y(0x53ec9))*q-I(r.x0)*q);sy(0x53ec9,r.x0);r.y1=y(0x53ec6);r.x1=y(0x53ec8);r.y0=y(0x53ec7);const auto comparison=magnitude(r.a)-magnitude(I(r.y0)*q);r.b=I(r.y1)*q;
  if(comparison<0)r.b=wrap(r.b+2*I(r.y1)*r.x1);if(comparison>0){r.b=wrap(r.b-2*I(r.y1)*r.x1);r.b=wrap(r.b-2*I(r.y1)*r.x1);}
  r.a=wrap(magnitude(r.a));r.x0=y(0x53eca);r.a=wrap(r.a+I(r.x0)*q);r.a=rounded(wrap(r.a-2*I(r.x0)*r.y1));r.x0=y(0x53ecb);sy(0x53eca,transfer(r.a));r.y0=transfer(r.a);r.a=wrap(I(r.x0)*q-2*I(r.x0)*r.y1);r.x0=y(0x53ebe);r.a=rounded(wrap(r.a+2*I(r.x0)*r.y1));sy(0x53ecb,transfer(r.a));r.a=half(r.a);r.x0=y(0x17);
  if(magnitude(r.a)>magnitude(I(r.y0)*q))r.b=I(r.x0)*q;r.a=left(r.a,1);if(magnitude(r.a)>magnitude(I(r.y0)*q))for(unsigned i=0;i<4;++i)r.b=wrap(r.b+2*I(r.y1)*r.x1);r.a=left(r.a,1);if(magnitude(r.a)>magnitude(I(r.y0)*q))for(unsigned i=0;i<6;++i)r.b=wrap(r.b+2*I(r.y1)*r.x1);sy(0x53ec6,transfer(r.b));return good();
 }
 bool reset(bool coefficient)noexcept {
  if(coefficient){r.x0=y(0x17);sy(0x53ec6,r.x0);}for(unsigned at:{0x53eb7u,0x53eb5u,0x53eb3u}){sy(at,transfer(r.a));sy(at+1,raw(r.a));}
  r.x0=y(0x53ebd);sy(0x53ebc,r.x0);r.x0=0;for(unsigned at:{0x53ebeu,0x53ec9u,0x53ecau,0x53ecbu})sy(at,r.x0);return good();
 }
 bool clear()noexcept {r.a=0;r.r[4]=0x5f1a6;for(unsigned i=0;i<64&&good();++i){put(r.r[4],transfer(r.a));step4(1);}r.r[4]=0x5f225;for(unsigned i=0;i<48&&good();++i){put(r.r[4],transfer(r.a));step4(-1);}return good();}
 bool reconfigure()noexcept {
  r.x0=3;put(0x5f22b,r.x0);r.x0=0x33cc4;r.y1=y(0x45);r.b=wrap(2*I(r.x0)*r.y1);r.x0=x(0x53ebf);put(0x5f22c,r.x0);r.y0=transfer(r.b);r.b=wrap(2*I(r.y0)*r.x0);r.x0=transfer(r.b);r.a=left(I(0x18)*q,7);if(!divide(r.x0))return false;put(0x5f22d,raw(r.a));r.a=wrap(I(x(0x5f22f))*q+I(0x200000)*q);put(0x5f22f,transfer(r.a));r.b=0;r.x0=8;put(0x5f22e,r.x0);put(0x5f231,transfer(r.b));return clear();
 }
 bool pulse()noexcept {
  r.a=I(y(0x53eba))*q;r.b=I(y(0x53ebb))*q;if(r.a){if(r.b<I(0x158)*q||!good())return good();r.x0=0;sy(0x53eba,r.x0);}if(r.b<I(0x89)*q||!good())return good();
  r.x0=0x20;sy(0x53ec7,r.x0);r.a=wrap(I(y(0x53eb3))*q+I(0x18)*q);sy(0x53eb3,transfer(r.a));sy(0x53eb4,raw(r.a));r.x0=y(0x53ebb);r.b=left(wrap(2*I(0xaaaab)*r.x0),13);sy(0x53ebc,transfer(r.b));r.a=I(y(0x53ec5))*q;const bool active=r.a!=0;r.y1=transfer(r.b);r.b=I(y(0x53ecc))*q;r.x0=0x53f00;if(active)r.b=I(r.x0)*q;sy(0x53ecc,transfer(r.b));r.a=I(y(0x53ebd))*q;if(!active)r.a=half(r.a);r.b=left(r.a,1);r.a=wrap(r.a+r.b);r.x0=0;const bool retain=r.a>=I(r.y1)*q;sy(0x53ec5,r.x0);
  if(retain)return smooth()&&reconfigure();r.a=0;r.x0=0x10000;sy(0x53ec5,r.x0);r.x0=0x101;sy(0x53ecc,r.x0);if(!reset(true))return false;r.x0=0;put(0xb57,r.x0);r.x0=-0x10000;sy(0xb57,r.x0);if(!smooth())return false;r.x0=0x10000;put(0x5f4a5,r.x0);return good();
 }
 bool stop()noexcept {r.x0=0;put(0x5f15a,r.x0);r.b=I(x(0x5f159))*q;r.a=I(x(0x5f158))*q;if(r.b)r.a=0;r.b=0;put(0x5f158,transfer(r.a));put(0x5f159,transfer(r.b));return good();}
 bool start()noexcept {if(!r.a)return stop();if(!pulse())return false;r.a=I(x(0x5f159))*q;if(r.a)return stop();r.x0=0x158;put(0x5f15a,r.x0);return good();}
 bool run(Entry entry)noexcept {switch(entry){case Entry::smooth53F92:return smooth();case Entry::reset53FEB:return reset(true);case Entry::phase53FEE:return reset(false);case Entry::start540D3:case Entry::start5F563:return start();case Entry::pulse540D6:return pulse();case Entry::restart5F3CD:r.x0=0x10000;put(0x5f4a5,r.x0);return good();case Entry::reconfigure5F3D1:return reconfigure();case Entry::clear5F410:return clear();case Entry::stop5F570:return r.a?good():stop();}io.status=Status::invalidInput;return false;}
};
}
// Actual unscaled/convergent transport bodies with live caller-owned RAM.
// No firmware, external callback, allocation, host-time advance or fabricated
// register context. State and ordered writes commit together on success only.
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes)noexcept {auto next=registers;auto pending=writes;const auto valid=canonical_clock::process(0x101,next,read,pending);if(valid!=Status::applied)return valid;detail::Machine<Read,Writes>machine{next,{read,pending}};if(!machine.run(entry))return machine.io.status;registers=next;writes=pending;return Status::applied;}
}

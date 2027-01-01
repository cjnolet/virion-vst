#pragma once
#include <virion/ti2_canonical_boot_defaults.hpp>
namespace virion::ti2::canonical_special_keyboard {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;using Status=canonical_boot_defaults::Status;
enum class Entry:unsigned {on5EF93=0x5ef93,off5EFA0=0x5efa0,reset5F00E=0x5f00e,flags5F071=0x5f071};
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;Status issue=Status::applied;static constexpr I q=0x1000000;
 bool good()const noexcept{return issue==Status::applied&&io.status==canonical_clock::Status::applied;}
 Status status()const noexcept{return io.status==canonical_clock::Status::applied?issue:canonical_boot_defaults::detail::convert(io.status);}
 static I wrap(I v)noexcept{return canonical_clock::detail::wrap(v);}static I left(I v,unsigned n)noexcept{return canonical_clock::detail::shift(v,n);}static Word stored(unsigned v)noexcept{return canonical_clock::detail::raw(v);}static Word transfer(I v)noexcept{return wave_cache::transfer(v);}
 Word get(unsigned at)noexcept{return io.get(Space::x,at);}Word y(unsigned at)noexcept{return io.get(Space::y,at);}void put(unsigned at,Word v)noexcept{io.put(Space::x,at,v);}void sy(unsigned at,Word v)noexcept{io.put(Space::y,at,v);}
 void restore(unsigned at)noexcept{r.y1=get(at);r.y0=y(at);}
 bool flags()noexcept {
  r.x0=get(0x5f04a);r.b=wrap(I(get(0x5f04b))*q+I(r.x0)*q);r.x1=y(0x17);const bool zero=r.b==0;
  const auto conditions=dsp_lab::runtime::classifyDsp56300Accumulator56(std::uint64_t(r.b)&0xffffffffffffffULL,dsp_lab::runtime::Dsp56300Scaling::none);
  if(!conditions){issue=Status::invalidInput;return false;}if(!conditions->extension)r.b=0;if(zero)r.b=I(r.x1)*q;
  if(r.b)r.a=0;else r.a=I(r.x1)*q;put(0x5f04c,transfer(r.b));put(0x5f04d,transfer(r.a));return good();
 }
 bool reset()noexcept {r.x0=-0x800000;put(0x5eeb1,r.x0);r.x0=0;put(0x5eeaf,r.x0);put(0x5eeb0,r.x0);r.a=0;r.y1=y(0x17);put(0x5eeb6,r.y1);put(0x5eeb5,transfer(r.a));return good();}
 bool finish()noexcept{restore(3);return good();}
 bool release()noexcept{r.a=I(get(0x5eeb1))*q;if(r.a==I(r.y1)*q&&!reset())return false;return finish();}
 bool activate()noexcept {r.a=I(get(0x5eeb1))*q;put(0x5eeb1,r.y1);if(r.a>=0)return finish();r.x0=get(0x5eeac);put(0x5eeaf,r.x0);put(0x5eeb0,r.x0);r.x0=y(0x16);put(0x5eeb3,r.x0);r.a=0;r.y1=y(0x17);put(0x5eeb5,r.y1);put(0x5eeb6,transfer(r.a));return finish();}
 bool lower(bool onset)noexcept {
  r.x0=0x240000;if(r.a==I(r.x0)*q){r.y0=onset?0x10000:0;r.a=I(r.y0)*q;const auto out=canonical_transport::process(canonical_transport::Entry::start540D3,r,io.original,io.writes);using S=canonical_transport::Status;if(out!=S::applied)issue=out==S::missingWord?Status::missingWord:out==S::capacity?Status::capacity:out==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return good()&&finish();}
  r.x0=0x260000;if(r.a==I(r.x0)*q){r.x0=onset?0x10000:0;put(0x5eeb2,r.x0);return finish();}
  if(!onset)r.x1=y(0x17);
  r.x0=0x250000;const bool first=r.a==I(r.x0)*q;r.b=I(get(0x5f04a))*q;if(first)r.b=onset?0:I(r.x1)*q;put(0x5f04a,transfer(r.b));if(first&&!flags())return false;
  r.x0=0x270000;const bool second=r.a==I(r.x0)*q;r.b=I(get(0x5f04b))*q;if(second)r.b=onset?0:I(r.x1)*q;put(0x5f04b,transfer(r.b));if(second&&!flags())return false;return finish();
 }
 bool on(bool onset)noexcept {
  r.a=I(get(0x5eead))*q;r.x0=get(0x54132);const bool selected=r.a==I(r.x0)*q;r.a=I(r.y1)*q;if(!selected)return good();r.x0=0x280000;if(r.a<I(r.x0)*q)return lower(onset);r.x0=0x300000;if(!onset)return release();
  if(r.a<I(r.x0)*q){r.b=6*q;constexpr unsigned factors[]{48,24,16,12,8,6,4,3};for(unsigned i=0;i<8;++i){r.x0=Word(0x280000+0x10000*i);r.x1=Word(factors[i]);if(r.a==I(r.x0)*q)r.b=I(r.x1)*q;}r.x1=transfer(r.b);r.a=0x10000*q;r.x0=get(0x53ec1);const auto divided=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a),false,false,false},r.x0,24);if(!divided){issue=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(divided->accumulator,56);r.x0=stored(unsigned(std::uint64_t(r.a)&0xffffffu));r.a=left(2*I(r.x1)*r.x0,14);put(0x5eeb4,transfer(r.a));}
  else {put(0xe,r.y1);sy(0xe,r.y0);r.a=wrap(r.a+I(stored(0xdd0f86))*q-0x240000*q);r.y0=y(0x43);r.a=wrap(r.a+I(r.y0)*q);r.y0=y(0x17);r.y1=stored(0xd55556);r.x1=0x17;canonical_boot_defaults::Cursor cursor;canonical_registers::ReturnStack stack;canonical_boot_defaults::detail::Machine<Read,Writes> curve{io.original,io.writes,r,cursor,stack,std::nullopt};if(!curve.rateCurve()){issue=curve.status();return false;}r.a=canonical_clock::detail::half(left(r.a,1));put(0x5eeb4,transfer(r.a));restore(0xe);}
  return good()&&activate();
 }
 bool run(Entry entry)noexcept{switch(entry){case Entry::on5EF93:return on(true);case Entry::off5EFA0:return on(false);case Entry::reset5F00E:return reset();case Entry::flags5F071:return flags();}issue=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes)noexcept{auto next=registers;auto pending=writes;if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)return Status::invalidInput;detail::Machine<Read,Writes> machine{next,{read,pending}};if(!machine.run(entry))return machine.status();registers=next;writes=pending;return Status::applied;}
}

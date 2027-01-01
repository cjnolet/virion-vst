#pragma once
#include <virion/ti2_canonical_key_reset.hpp>
#include <virion/ti2_canonical_clock.hpp>
#include <dsp_lab/runtime_accumulator_flags.hpp>
namespace virion::ti2::canonical_key_scale {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,budgetExceeded};
enum class Entry:unsigned {initialize53285=0x53285,on53292=0x53292,off532AF=0x532af,amounts53301=0x53301,control53319=0x53319};
namespace detail {
template<class Read,class Writes>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;unsigned remaining;Status issue=Status::applied;
 static constexpr I q=0x1000000;
 static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}static I left(I value,unsigned n=1)noexcept{return canonical_clock::detail::shift(value,n);}
 template<unsigned N>static I right(I value)noexcept{return dsp_lab::runtime::detail::floorShiftI64<N>(value);}
 static Word transfer(I value)noexcept{return wave_cache::transfer(value);}static Word word(I value)noexcept{return canonical_clock::detail::raw(value);}static Word high(I value)noexcept{return word(I(std::uint64_t(value)>>24));}static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 bool good()const noexcept{return issue==Status::applied&&io.status==canonical_clock::Status::applied;}
 Status outcome()const noexcept{using S=canonical_clock::Status;return io.status==S::applied?issue:io.status==S::missingWord?Status::missingWord:io.status==S::capacity?Status::capacity:io.status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;}
 bool spend()noexcept{if(!good())return false;if(!remaining){issue=Status::budgetExceeded;return false;}--remaining;return true;}
 Word x(unsigned at)noexcept{return io.get(Space::x,at);}Word y(unsigned at)noexcept{return io.get(Space::y,at);}void put(unsigned at,Word value)noexcept{io.put(Space::x,at,value);}void sy(unsigned at,Word value)noexcept{io.put(Space::y,at,value);}
 unsigned at(unsigned index,int delta=0)noexcept{if(!good())return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],delta,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!next){issue=Status::unsupportedAddressing;return 0;}return *next;}
 void step(unsigned index,int delta=1)noexcept{r.r[index]=at(index,delta);}Word take(unsigned index)noexcept{const auto value=x(r.r[index]);step(index);return value;}
 bool variable(bool l,I&value,Word count)noexcept{std::optional<std::uint64_t>shifted;if(l){const auto state=dsp_lab::runtime::shiftLeftDsp56300AccumulatorVariable56(std::uint64_t(value)&0xffffffffffffffULL,bits(count));if(state)shifted=state->accumulator;}else shifted=dsp_lab::runtime::shiftRightDsp56300AccumulatorVariable56(std::uint64_t(value)&0xffffffffffffffULL,bits(count));if(!shifted){issue=Status::invalidInput;return false;}value=wrap(I(*shifted));return good();}
 bool clear()noexcept {const auto status=canonical_key_reset::process(canonical_key_reset::Entry::clear5332B,r,io.original,io.writes);using S=canonical_key_reset::Status;if(status!=S::applied){issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return false;}return good();}
 bool initialize()noexcept {
  r.a=0;r.x0=0x10000;r.r[0]=0x49ab2;
  for(unsigned i=0;i<128&&good();++i){put(r.r[0],transfer(r.a));step(0);r.a=wrap(r.a+I(r.x0)*q);}r.a=0;r.r[0]=0x49b32;
  for(unsigned i=0;i<12&&good();++i){put(r.r[0],0);step(0);}return good()&&clear();
 }
 bool amounts()noexcept {
  r.r[5]=0x49b50;r.r[2]=0x49b32;r.b=I(x(0x485a6))*q;r.x1=x(0x485a4);
  for(unsigned i=0;i<12&&good();++i){r.y0=take(5);r.a=left(wrap(2*I(r.x1)*r.y0),16);r.x0=0x51eb85;r.y0=transfer(r.a);r.a=right<6>(wrap(2*I(r.y0)*r.x0));r.x0=x(r.r[2]);const bool enabled=bool(bits(high(r.b))&1u);if(!enabled)r.a=I(r.x0)*q;r.b=right<1>(r.b);put(r.r[2],transfer(r.a));step(2);}return good();
 }
 bool refresh()noexcept {
  r.y1=transfer(r.a);r.b=0;r.x1=1;
  for(;;){if(!spend())return false;if(bits(high(r.a))&1u)break;r.a=right<1>(r.a);r.b=wrap(r.b+I(r.x1)*q);}
  r.n[5]=bits(transfer(r.b));r.a=right<1>(r.a);r.x0=0x561;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.r[2]=0x485a8;r.b=0;r.n[2]=bits(transfer(r.a));
  for(unsigned i=0;i<11&&good();++i){if(bits(high(r.a))&1u)r.b=wrap(r.b+I(r.x1)*q);r.a=right<1>(r.a);}r.n[0]=bits(transfer(r.b));r.a=I(x(at(2,word(r.n[2]))))*q;r.b=I(x(0x485a6))*q;const bool added=r.b<I(r.y1)*q;put(0x485a6,r.y1);r.b=I(x(0x485a7))*q;
  if(!good()||(!added&&r.b>=0))return good();
  r.r[0]=0x48b03;put(0x485a7,transfer(r.a));if(!good()||r.a<0)return good();
  r.r[2]=bits(x(at(0,word(r.n[0]))));r.n[2]=bits(transfer(r.a));r.r[5]=0x49b50;r.m[5]=11;step(2,word(r.n[2]));step(5,word(r.n[5]));
  for(unsigned i=0;i<12&&good();++i){r.x0=take(2);put(r.r[5],r.x0);step(5);}r.m[5]=r.m[0];return good()&&amounts();
 }
 bool key(bool on)noexcept {
  put(3,r.y1);sy(3,r.y0);
  if(on){r.a=I(x(0x485a3))*q;r.x0=-0x10000;put(0x485a3,r.x0);if(r.a>=0&&!initialize())return false;}
  r.a=I(r.y1)*q;r.x0=0xc0000;
  while(r.a>=I(r.x0)*q){if(!spend())return false;r.a=wrap(r.a-I(r.x0)*q);}
  r.a=right<16>(r.a);r.r[2]=0x49b3e;r.n[2]=bits(transfer(r.a));r.x0=transfer(r.a);r.a=I(x(0x485a6))*q;if(!variable(false,r.a,r.x0))return false;
  r.a=wrap(I(on?(std::uint64_t(r.a)|(std::uint64_t(1)<<24)):(std::uint64_t(r.a)&~(std::uint64_t(1)<<24))));
  if(!variable(true,r.a,r.x0))return false;r.b=wrap(I(x(at(2,word(r.n[2]))))*q+(on?q:-q));if(!on&&r.b<0)r.b=0;put(at(2,word(r.n[2])),transfer(r.b));
  if(on?r.b<=q:r.b<=0){if(!on&&!r.a)put(0x485a6,transfer(r.a));else if(!refresh())return false;}
  r.y1=x(3);r.y0=y(3);return good();
 }
 bool control()noexcept {
  r.x0=-8388608;r.a=left(wrap(-wrap(r.a+I(r.x0)*q)));put(0x485a5,transfer(r.a));r.a=left(I(r.y0)*q);r.b=I(x(0x485a4))*q;r.x0=1;if(r.b)r.a=wrap(r.a+I(r.x0)*q);put(0x485a4,transfer(r.a));if(!good())return false;return r.a?amounts():clear();
 }
 bool run(Entry entry)noexcept{switch(entry){case Entry::initialize53285:return initialize();case Entry::on53292:return key(true);case Entry::off532AF:return key(false);case Entry::amounts53301:return amounts();case Entry::control53319:return control();}issue=Status::invalidInput;return false;}
};
}
template<class Read,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,Writes&writes,unsigned maximumVisits=4096)noexcept {
 auto next=registers;auto pending=writes;if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)return Status::invalidInput;detail::Machine<Read,Writes> machine{next,{read,pending},maximumVisits};if(!machine.run(entry))return machine.outcome();registers=next;writes=pending;return Status::applied;
}
}

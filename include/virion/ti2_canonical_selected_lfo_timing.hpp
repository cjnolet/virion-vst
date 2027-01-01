#pragma once
#include <virion/ti2_canonical_clock.hpp>
#include <dsp_lab/runtime_accumulator_flags.hpp>
namespace virion::ti2::canonical_selected_lfo_timing {
using Registers=canonical_registers::State;using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=program_context::Journal;using Status=canonical_clock::Status;
enum class Entry:unsigned {indirect25D=0x25d,selected4F1DC=0x4f1dc,first4F13B=0x4f13b,second4F154=0x4f154,third4F165=0x4f165,enable4F16D=0x4f16d,transport4F17C=0x4f17c,gated4F1C4=0x4f1c4,input4F233=0x4f233,ring4F23B=0x4f23b,ring4F248=0x4f248,ring4F255=0x4f255,patched4F262=0x4f262,patched4F26A=0x4f26a,levels4F272=0x4f272,phase4F2C8=0x4f2c8,external4F2EF=0x4f2ef,decay4F2FE=0x4f2fe,load4F319=0x4f319,select4F33B=0x4f33b,pulse531E9=0x531e9};
namespace detail {
template<class Read,class Program,class Writes>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;const Program&program;
 static constexpr I q=0x1000000;
 bool good()const noexcept{return io.status==Status::applied;}
 static I wrap(I v)noexcept{return canonical_clock::detail::wrap(v);}
 static I left(I v,unsigned n=1)noexcept{return canonical_clock::detail::shift(v,n);}
 template<unsigned N>static I right(I v)noexcept{return dsp_lab::runtime::detail::floorShiftI64<N>(v);}
 static Word transfer(I v)noexcept{return wave_cache::transfer(v);}
 static Word word(I v)noexcept{return canonical_clock::detail::raw(v);}
 static Word high(I v)noexcept{return word(I(std::uint64_t(v)>>24));}
 static Word low(I v)noexcept{return word(v);}
 static unsigned bits(Word v)noexcept{return unsigned(v)&0xffffffu;}
 static I lslWord(I v)noexcept{const auto u=std::uint64_t(v);return wrap(I((u&0xff000000ffffffULL)|(((((u>>24)&0xffffffu)<<1)&0xffffffu)<<24)));}
 Word get(Space s,unsigned at)noexcept{return io.get(s,at);}
 void put(Space s,unsigned at,Word value)noexcept{io.put(s,at,value);}
 Word code(unsigned at)noexcept {
  if(!good())return 0;const auto key=canonical_memory::Owner::key(canonical_memory::Area::p,at);if(!key){io.status=Status::invalidAddress;return 0;}
  auto value=io.writes.latest(*key);if(!value)value=program(at);if(!value||!wave_cache::word(*value)){io.status=Status::missingWord;return 0;}return *value;
 }
 void patch(unsigned source,unsigned target)noexcept {
  r.x0=code(source);if(!good())return;const auto key=canonical_memory::Owner::key(canonical_memory::Area::p,target);if(!key){io.status=Status::invalidAddress;return;}if(!io.writes.stage(*key,r.x0))io.status=Status::capacity;
 }
 unsigned at(unsigned index,int displacement)noexcept {
  if(!good())return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],displacement,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!next){io.status=Status::invalidAddress;return 0;}return *next;
 }
 bool primitive(unsigned entry)noexcept {
  if(!good())return false;const auto status=canonical_clock::process(entry,r,io.original,io.writes);if(status!=Status::applied)io.status=status;return good();
 }
 void rate()noexcept {r.y0=transfer(r.a);r.x0=get(Space::x,0x480b7);r.b=right<12>(wrap(-2*I(r.y0)*r.x0));r.b=wrap(r.b-q);}
 bool normal(bool second)noexcept {
  rate();const auto area=second?Space::y:Space::x;r.x0=get(area,0xb10);const bool unchanged=r.b==I(r.x0)*q;put(area,0xb10,transfer(r.b));if(!good()||unchanged)return good();patch(second?0x4f1bc:0x4f1ba,second?0x5e:0x5a);return good();
 }
 bool enabled()noexcept {
  rate();put(Space::x,0xb11,transfer(r.b));const auto control=get(Space::x,0xffff8f);// This journal publishes physical post-write state. The actual BSET reads
  // TOF/TCF and writes them back as ones, clearing both latched flags.
  put(Space::x,0xffff8f,word((bits(control)&~0x300000u)|2u));patch(0x4f1bd,0x56);return good();
 }
 bool transport()noexcept {
  r.x1=get(Space::y,0x53eb7);r.x0=0x55555;r.a=wrap(2*I(r.x1)*r.x0);r.b=right<1>(r.a);r.a=right<1>(lslWord(r.a));r.b=right<1>(lslWord(r.b));r.x0=low(r.a);r.y0=low(r.b);
  r.a=wrap(2*I(r.x0)*r.x0);r.a=wrap(r.a-I(r.x0)*q);r.a=wrap(r.a-I(r.x0)*q);r.x1=-8388608;r.a=wrap(r.a-I(r.x1)*q);
  r.b=wrap(2*I(r.y0)*r.y0);r.b=wrap(r.b-I(r.y0)*q);r.b=wrap(r.b-I(r.y0)*q);r.b=wrap(r.b-I(r.x1)*q);r.x0=transfer(r.a);r.y0=transfer(r.b);
  r.a=wrap(2*I(r.x0)*r.x0);r.b=wrap(2*I(r.y0)*r.y0);r.y0=get(Space::x,0x480bb);r.x1=transfer(r.a);r.y1=transfer(r.b);
  r.b=I(get(Space::x,0x5f22f))*q;if(r.b<I(r.y0)*q)r.b=I(r.y0)*q;r.x0=0xccccd;r.y0=transfer(r.b);r.a=I(r.x0)*q;r.a=wrap(r.a-2*I(r.y0)*r.x0);r.a=wrap(r.a-2*I(r.y0)*r.x0);if(r.a<0)r.a=0;
  r.b=left(I(r.y0)*q);r.b=I(high(r.b))*q;if(r.b<0)r.b=wrap(-r.b);put(Space::y,0x34,r.y0);r.y0=transfer(r.b);r.b=wrap(2*I(r.y0)*r.x0);r.y0=transfer(r.b);
  r.a=wrap(r.a+2*I(r.y1)*r.y0);const auto previousB=I(get(Space::y,0x34))*q;r.a=wrap(r.a+2*I(r.y1)*r.y0);r.b=left(previousB);r.y1=-8388608;r.b=wrap(r.b+I(r.y1)*q);if(r.b<0)r.b=0;
  r.y0=transfer(r.b);r.b=wrap(2*I(r.y0)*r.x0);r.y0=transfer(r.b);r.a=wrap(r.a+2*I(r.x1)*r.y0);r.a=wrap(r.a+2*I(r.x1)*r.y0);return enabled();
 }
 bool first()noexcept {r.b=I(get(Space::y,0x48293))*q;if(!good())return false;if(r.b)return normal(false);r.b=I(get(Space::x,0x4806d))*q;return good()&&(r.b?enabled():normal(false));}
 bool third()noexcept {r.b=I(get(Space::y,0x48293))*q;if(!good())return false;if(r.b)return transport();r.b=I(get(Space::x,0x4806d))*q;return good()&&(r.b?normal(false):enabled());}
 bool selected()noexcept {
  r.r[1]=bits(get(Space::y,0x48468));if(!primitive(0x1d6))return false;
  constexpr std::array<int,3> offsets{{-0x26,-0x1e,-0x16}};
  for(unsigned i=0;i<3&&good();++i){r.a=I(get(i==1?Space::y:Space::x,i==2?0xb0f:0xb0e))*q;r.x0=get(Space::y,at(4,offsets[i]));
   if(bits(r.x0)&0x20000u){r.b=I(get(Space::x,at(1,offsets[i])))*q;r.x0=0x4f549;const bool below=r.b<I(r.x0)*q;r.x0=0x400000;if(below)r.a=wrap(r.a-I(r.x0)*q);}
   r.a=left(r.a);r.y0=transfer(r.a);r.a=wrap(I(0x46935)*q+16*I(r.y0));if(!primitive(0x1a8))return false;if(!(i==0?first():i==1?normal(true):third()))return false;
  }return good();
 }
 void step(unsigned index,int displacement)noexcept{r.r[index]=at(index,displacement);}
 bool meter(bool second)noexcept {
  const unsigned source=second?r.r[4]:r.r[2],counter=second?0x4829b:0x4829a;
  r.a=I(get(Space::x,counter))*q;
  if(r.a<=0){
   r.b=0;r.r[0]=source;r.a=0;
   for(unsigned i=0;i<64&&good();++i){r.a=wrap(r.a+r.b);r.b=I(get(Space::x,r.r[0]))*q;step(0,int(r.n[0]));if(r.b<0)r.b=wrap(-r.b);}
   r.a=right<4>(wrap(r.a+r.b));if(!(second?normal(true):first()))return false;
   r.a=0;r.r[0]=source;
   for(unsigned i=0;i<64&&good();++i){r.b=I(get(Space::x,r.r[0]))*q;step(0,int(r.n[0]));const I magnitude=r.b<0?wrap(-r.b):r.b;if(magnitude>=I(r.x1)*q)r.a=I(r.x1)*q;}
   if(!good()||r.a==0)return good();r.x0=0x9600;put(Space::x,counter,r.x0);
   // BSGT after BSLE consumes the returned positive TST condition, so a
   // clipped measurement also executes the countdown in this same visit.
  }
  r.b=wrap(I(get(Space::x,counter))*q-64*q);r.a=I(0x7f0000)*q;
  const auto value=bits(high(r.b));if(!(value&0x800u))r.a=0;if(!(value&0x400u))r.a=0;
  put(Space::x,counter,transfer(r.b));return second?normal(true):first();
 }
 bool levels()noexcept{r.x1=0x700000;if(!meter(false)||!meter(true))return false;r.a=0;return third();}
 bool input(Entry entry)noexcept {
  if(entry==Entry::input4F233){put(Space::x,0xb52,word(r.r[1]));r.r[2]=0x4c200;r.r[4]=0x4c240;r.n[0]=1;}
  else if(entry==Entry::patched4F262||entry==Entry::patched4F26A){put(Space::x,0xb53,word(r.r[1]));r.r[2]=bits(code(entry==Entry::patched4F262?0x4f265:0x4f26d));r.r[4]=bits(code(entry==Entry::patched4F262?0x4f267:0x4f26f));r.n[0]=1;}
  else {r.r[2]=bits(get(Space::y,0x55247));r.n[2]=entry==Entry::ring4F23B?12:entry==Entry::ring4F248?13:14;r.r[4]=r.r[2];r.n[4]=r.n[2]+16;r.n[0]=32;step(2,int(r.n[2]));step(4,int(r.n[4]));}
  return good()&&levels();
 }
 bool phase()noexcept {
  r.y1=get(Space::y,0x53eb7);r.y0=get(Space::y,0x53eb8);r.x1=0x55555;r.x0=0x555555;
  r.a=wrap(2*I(bits(r.x0))*bits(r.y0));r.a=wrap(right<24>(r.a)+2*I(r.x1)*bits(r.y0));
  r.a=wrap(r.a+2*I(r.y1)*bits(r.x0));r.a=wrap(right<24>(r.a)+2*I(r.x1)*r.y1);
  r.a=right<1>(lslWord(r.a));r.x0=low(r.a);r.a=wrap(2*I(r.x0)*r.x0);r.a=wrap(r.a-I(r.x0)*q);r.a=wrap(r.a-I(r.x0)*q);r.x1=-8388608;r.a=wrap(r.a-I(r.x1)*q);
  r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.x0);r.x0=transfer(r.a);r.y0=r.x0;r.a=wrap(2*I(r.x0)*r.x0);r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.x0);
  r.b=I(get(Space::y,0x5f158))*q;r.y1=get(Space::x,0x5f22f);
  if(r.b){r.x1=transfer(r.a);r.a=I(r.y0)*q;r.a=wrap(r.a-2*I(r.y1)*r.y0);r.a=wrap(r.a+2*I(r.y1)*r.x1);}return first();
 }
 bool external()noexcept {
  if(!phase())return false;r.a=left(I(get(Space::x,0x5f162))*q,4);r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.x0);r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.x0);if(!third())return false;r.a=0;return normal(true);
 }
 bool gated()noexcept {
  r.r[1]=bits(get(Space::y,0x48468));if(!primitive(0x1d6))return false;r.a=I(get(Space::x,at(1,0x111)))*q;r.x0=get(Space::x,at(1,0x93));r.a=wrap(r.a+I(r.x0)*q);
  r.x0=get(Space::y,at(4,0x32));r.a=wrap(r.a+I(r.x0)*q);r.x0=get(Space::y,at(4,9));r.a=wrap(r.a+I(r.x0)*q);r.x0=get(Space::x,at(1,0x32));r.a=wrap(r.a+I(r.x0)*q);
  if(!good())return false;if(r.a)return input(Entry::input4F233);r.a=I(get(Space::x,0x5f158))*q;return good()&&(r.a?external():selected());
 }
 bool decay()noexcept {
  r.y0=get(Space::x,0xb0f);r.a=I(r.y0)*q;r.x0=0x30000;r.a=wrap(r.a-2*I(r.y0)*r.x0);put(Space::x,0xb0f,transfer(r.a));if(!primitive(0x1cc))return false;r.y1=transfer(r.a);if(!first())return false;r.a=I(r.y1)*q;if(!normal(true))return false;r.a=0;if(!third())return false;r.x0=get(Space::x,at(0,0));r.a=I(get(Space::x,0xb0f))*q;if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;put(Space::x,0xb0f,transfer(r.a));return good();
 }
 bool pulse()noexcept {
  for(unsigned i=0;i<2&&good();++i){r.b=I(get(Space::y,0x53eba))*q;const bool stopped=r.b<=0;r.a=I(get(Space::y,0x53ebe))*q;if(stopped)r.a=left(r.a,3);r.a=right<14>(r.a);if(i)r.a=wrap(-r.a);r.a=wrap(r.a-q);const auto shifted=dsp_lab::runtime::shiftLeftDsp56300AccumulatorVariable56(std::uint64_t(r.a)&0xffffffffffffffULL,24);if(!shifted){io.status=Status::invalidInput;return false;}r.a=wrap(I(shifted->accumulator));if(shifted->negative!=shifted->overflow)r.a=0;r.y0=transfer(r.a);r.a=wrap(I(0x4692d)*q+16*I(r.y0));if(!primitive(0x1a8)||!(i?normal(true):first()))return false;}return good();
 }
 bool load()noexcept {
  r.x0=get(Space::y,0xb11);r.a=I(0x4f319)*q;if(r.a!=I(r.x0)*q)return good();
  const auto status=canonical_budget::process(canonical_budget::Entry::ringMeter55267,r,io.original,io.writes);if(status!=canonical_budget::Status::applied){io.status=status==canonical_budget::Status::missingWord?Status::missingWord:status==canonical_budget::Status::capacity?Status::capacity:Status::invalidAddress;return false;}
  r.x0=transfer(r.a);r.y0=0x200;r.a=left(wrap(2*I(r.y0)*r.x0));r.a=wrap(r.a-I(r.y0)*q);put(Space::y,0x48294,transfer(r.a));r.x0=transfer(r.a);r.y0=0x555555;r.a=left(wrap(2*I(r.y0)*r.x0),14);
  r.b=I(0x7fffff)*q;r.x0=transfer(r.a);if(r.a<0)r.a=0;r.a=left(r.a);r.b=wrap(r.b+I(r.x0)*q);r.x0=0x400000;r.b=left(wrap(r.b-I(r.x0)*q));if(r.b<0)r.b=0;
  r.y1=transfer(r.b);if(!first())return false;r.a=I(r.y1)*q;if(!normal(true))return false;r.a=0;return third()&&select();
 }
 bool select()noexcept {
  r.a=wrap(I(0x4693e)*q+256*I(r.y0));r.x0=0x46948;r.r[2]=bits(transfer(r.a));if(r.a>I(r.x0)*q||!good())return good();r.x0=get(Space::y,r.r[2]);put(Space::y,0xb11,r.x0);return good();
 }
 bool run(Entry entry)noexcept {
  switch(entry){
  case Entry::indirect25D:r.r[2]=bits(get(Space::y,0xb11));if(!good())return false;if(r.r[2]==0x25d){io.status=Status::unsupportedCall;return false;}return run(Entry(r.r[2]));
  case Entry::selected4F1DC:return selected();case Entry::first4F13B:return first();case Entry::second4F154:return normal(true);case Entry::third4F165:return third();case Entry::enable4F16D:return enabled();case Entry::transport4F17C:return transport();
  case Entry::gated4F1C4:return gated();case Entry::input4F233:case Entry::ring4F23B:case Entry::ring4F248:case Entry::ring4F255:case Entry::patched4F262:case Entry::patched4F26A:return input(entry);
  case Entry::levels4F272:return levels();case Entry::phase4F2C8:return phase();case Entry::external4F2EF:return external();case Entry::decay4F2FE:return decay();case Entry::load4F319:return load();case Entry::select4F33B:return select();case Entry::pulse531E9:return pulse();
  }io.status=Status::unsupportedCall;return false;
 }

};
}
// Actual selected-part LFO timing publication and interrupt-vector patches.
// Program words and X I/O controls are caller-owned current memory, not constants.
template<class Read,class Program,class Writes=Journal>Status process(Entry entry,Registers&registers,const Read&read,const Program&program,Writes&writes)noexcept {
 auto next=registers;auto pending=writes;const auto valid=canonical_clock::process(0x101,next,read,pending);if(valid!=Status::applied)return valid;
 detail::Machine<Read,Program,Writes> machine{next,{read,pending},program};if(!machine.run(entry))return machine.io.status;registers=next;writes=pending;return Status::applied;
}
}

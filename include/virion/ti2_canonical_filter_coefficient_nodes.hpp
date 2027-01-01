#pragma once
#include "ti2_canonical_clock.hpp"
#include "ti2_biquad_denominator.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
namespace virion::ti2::canonical_filter_coefficient_nodes {
using Word=wave_cache::Word;using I=std::int64_t;using Space=wave_cache::Space;using Journal=program_context::Journal;
enum class Entry:unsigned {coordinate=0x5aaad,firstOrder=0x594a8,biquad=0x595bd};
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedAddressing,unsupportedCallback};
struct Context {unsigned r3=0;std::array<unsigned,8> modifiers{};};
struct FirstOrderCoordinates {unsigned index=0;Word fraction=0,x0=0,x1=0;};
struct Result {unsigned r3=0,nextEntry=0;FirstOrderCoordinates firstOrder{};};
namespace detail {
template<class Read,class Writes>struct Machine {
 canonical_clock::detail::IO<Read,Writes> io;static constexpr I unit=0x1000000;Status issue=Status::applied;
 FirstOrderCoordinates firstOrder{};
 static I wrap(I v)noexcept{return canonical_clock::detail::wrap(v);}static I shift(I v,unsigned n)noexcept{return canonical_clock::detail::shift(v,n);}static I half(I v)noexcept{return canonical_clock::detail::half(v);}
 static Word transfer(I v)noexcept{return wave_cache::transfer(v);}static unsigned bits(Word v)noexcept{return unsigned(v)&0xffffffu;}
 Word get(Space s,unsigned at)noexcept{return io.get(s,at);}void put(Space s,unsigned at,Word v)noexcept{io.put(s,at,v);}
 Status status()const noexcept{using S=canonical_clock::Status;return io.status==S::applied?issue:io.status==S::missingWord?Status::missingWord:io.status==S::capacity?Status::capacity:io.status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;}
 static I rounded(I v)noexcept{return I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({wrap(v),0})[0])*unit;}
 I interpolate(unsigned base,Word coordinate)noexcept{const unsigned index=unsigned(coordinate)/65536;const auto fraction=Word((unsigned(coordinate)%65536)*128);const auto a=get(Space::y,base+index),b=get(Space::y,base+index+1);return rounded(dsp_lab::runtime::interpolateSigned24Accumulator(a,b,fraction));}
 struct Table {Machine* machine;unsigned base,count;Word operator[](std::size_t i)const noexcept{if(i>=count){machine->issue=Status::invalidAddress;return 0;}return machine->get(Space::y,base+unsigned(i));}};
 struct Tables {Table resonance,frequency;};
 void coordinate(const std::array<Word,7>&a)noexcept{
  const auto x=get(Space::x,bits(a[0])),y=get(Space::x,bits(a[1])),z=get(Space::x,bits(a[2]));
  const auto b=wrap(-2*I(x)*0x400000+2*I(y)*x);const auto phase=transfer(b);
  const auto coordinate=wrap(I(0x5a75f)*unit+dsp_lab::runtime::detail::floorShiftI64<17>(b));
  const auto at=dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);if(at<0||at>=0xbffff){issue=Status::invalidAddress;return;}
  const auto first=get(Space::y,unsigned(at)),second=get(Space::y,unsigned(at)+1);
  const auto value=dsp_lab::runtime::interpolateSigned24Accumulator(first,second,Word((std::uint64_t(coordinate)&0xffffffu)>>1));
  put(Space::x,bits(a[5]),transfer(wrap(2*I(phase)*a[3]+I(z)*unit)));put(Space::x,bits(a[4]),transfer(value));
 }
 void first(const std::array<Word,7>&a,unsigned next)noexcept{
  const auto frequency=get(Space::x,bits(a[0])),gain=get(Space::x,bits(a[1])),rate=get(Space::y,0x43);
  const auto coordinate=std::max<Word>(0,transfer((I(frequency)+rate)*unit));put(Space::y,0x34,gain);
  I aa=interpolate(0x5988e,coordinate),bb=interpolate(0x5988e + 129,coordinate);const auto x1=transfer(aa),x0=transfer(bb);
  firstOrder={unsigned(coordinate)/65536,Word((unsigned(coordinate)%65536)*128),x0,x1};
  put(Space::y,0x38,x1);put(Space::y,0x39,x0);const auto feedback=transfer(wrap(aa-bb));put(Space::y,0x3a,feedback);
  const unsigned callback=bits(a[2]);if(!(callback&0x400000u)||(callback&~0x400000u)==next)return;
  switch(callback&~0x400000u){
  case 0x594c8:aa=bb=2*I(x0)*gain;break;
  case 0x594cd:aa=2*I(gain)*x1;bb=-aa;break;
  case 0x594d2:aa=-2*I(feedback)*gain;bb=2*I(gain)*0x400000;break;
  case 0x594d8:aa=shift(2*I(x0)*gain,4);bb=aa;aa=wrap(aa+I(x0)*(I(1)<<19));bb=wrap(bb+I(x0)*(I(1)<<19));aa=wrap(aa+I(x1)*(I(1)<<19));bb=wrap(bb-I(x1)*(I(1)<<19));break;
  case 0x594e3:aa=shift(2*I(gain)*x1,4);bb=shift(-2*I(gain)*x1,4);aa=wrap(aa+I(x1)*(I(1)<<19));bb=wrap(bb-I(x1)*(I(1)<<19));aa=wrap(aa+I(x0)*(I(1)<<19));bb=wrap(bb+I(x0)*(I(1)<<19));break;
  case 0x594ee:aa=bb=shift(2*I(x0)*gain,4);break;
  case 0x594f5:aa=shift(2*I(gain)*x1,4);bb=shift(-2*I(gain)*x1,4);break;
  default:issue=Status::unsupportedCallback;return;
  }
  put(Space::y,0x38,transfer(aa));put(Space::y,0x39,transfer(bb));
 }
 void biquad(const std::array<Word,7>&a,unsigned next)noexcept{
  const auto frequency=get(Space::x,bits(a[0])),resonance=get(Space::x,bits(a[1])),gain=get(Space::x,bits(a[2])),rate=get(Space::y,0x43);
  put(Space::y,0x34,gain);Tables tables{{this,0x59990,26*129},{this,0x5a6aa,129}};
  // The original fetches the upper resonance row even at a zero fraction.
  // At the last row those discarded reads reach the adjacent frequency curve.
  const auto r=std::clamp<Word>(resonance-0x100000,0,0x640000);
  if(!(unsigned(r)&0x3ffffu)){const auto f=std::max<Word>(0,transfer((I(frequency)+rate)*unit));const unsigned high=0x59990+(unsigned(r)/262144)*129+unsigned(f)/65536+129;get(Space::y,high);get(Space::y,high+1);}
  const auto result=ti2_filterbank::denominatorWith(frequency,resonance,gain,rate,tables);if(!result){issue=Status::invalidInput;return;}
  const auto f1=result->f1,f2=result->f2;put(Space::y,0x3c,f2);put(Space::y,0x3b,f1);
  const unsigned callback=bits(a[3]);if(!(callback&0x400000u)||(callback&~0x400000u)==next)return;I aa=0,bb=0;
  switch(callback&~0x400000u){
  case 0x595f1:case 0x595fb:{
   const bool high=(callback&~0x400000u)==0x595fb;aa=high?-2*I(gain)*0x400000:2*I(gain)*0x400000;
   aa=wrap(aa+(high?2*I(f2)*gain:-2*I(f2)*gain));aa=wrap(aa-2*I(f1)*gain);aa=half(aa);put(Space::y,0x39,transfer(aa));aa=half(aa);if(high)aa=wrap(-aa);put(Space::y,0x38,transfer(aa));put(Space::y,0x3a,transfer(aa));return;
  }
  case 0x59606:case 0x5960e:case 0x59635:
   aa=wrap(2*I(gain)*0x400000+2*I(f2)*gain);if((callback&~0x400000u)==0x5960e)aa=shift(aa,9);if((callback&~0x400000u)==0x59635)aa=shift(aa,4);aa=half(aa);put(Space::y,0x38,transfer(aa));put(Space::y,0x39,0);put(Space::y,0x3a,transfer(wrap(-aa)));return;
  case 0x59617:
   aa=half(wrap(2*I(gain)*0x400000-2*I(f2)*gain));bb=-2*I(gain)*f1;put(Space::y,0x38,transfer(aa));put(Space::y,0x3a,transfer(aa));put(Space::y,0x39,transfer(bb));return;
  case 0x5961f:
   aa=-2*I(f2)*gain;bb=-2*I(f1)*gain;put(Space::y,0x38,transfer(aa));put(Space::y,0x39,transfer(bb));put(Space::y,0x3a,transfer(half(I(gain)*unit)));return;
  case 0x59627:
   aa=shift(wrap(2*I(gain)*0x400000+2*I(gain)*f2),8);bb=wrap(-(I(f2)*unit+aa));aa=wrap(aa+I(0x400000)*unit);aa=dsp_lab::runtime::detail::floorShiftI64<5>(aa);bb=dsp_lab::runtime::detail::floorShiftI64<5>(bb);
   put(Space::y,0x38,transfer(aa));put(Space::y,0x3a,transfer(bb));put(Space::y,0x39,transfer(dsp_lab::runtime::detail::floorShiftI64<5>(-I(f1)*unit)));return;
  default:issue=Status::unsupportedCallback;return;
  }
 }
};
}
// Native coefficient/coordinate nodes, ordinary arithmetic and linear M2/M3/M6.
// Control stores remain in original order, including overwritten coefficient
// words. Unknown callback bodies reject with whole register-free RAM rollback.
template<class Read,class Writes=Journal>Status process(Entry entry,const Context& context,const Read&read,Writes&writes,Result&result)noexcept{
 if(entry!=Entry::coordinate&&entry!=Entry::firstOrder&&entry!=Entry::biquad)return Status::invalidInput;
 for(auto m:context.modifiers)if(m>0xffffffu)return Status::invalidInput;
 for(unsigned i:{2u,3u,6u})if((context.modifiers[i]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
 const unsigned arguments=entry==Entry::coordinate?6:entry==Entry::firstOrder?3:4;
 if(context.r3>=0xc0000u||arguments+1>0xc0000u-context.r3)return Status::invalidAddress;
 auto pending=writes;detail::Machine<Read,Writes> machine{{read,pending}};std::array<Word,7> args{};
 for(unsigned i=0;i<=arguments;++i)args[i]=machine.get(Space::x,context.r3+i);
 const unsigned next=detail::Machine<Read,Writes>::bits(args[arguments]);
 if(entry==Entry::coordinate)machine.coordinate(args);else if(entry==Entry::firstOrder)machine.first(args,next);else machine.biquad(args,next);
 if(machine.status()!=Status::applied)return machine.status();writes=pending;result={context.r3+arguments+1,next,machine.firstOrder};return Status::applied;
}
}

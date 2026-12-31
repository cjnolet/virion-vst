#pragma once
#include "ti2_canonical_clock.hpp"
#include "ti2_canonical_frame_utilities.hpp"
#include "ti2_canonical_note_flush_gate.hpp"
#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <dsp_lab/runtime_fixed_interpolation.hpp>
namespace virion::ti2::canonical_shared_lfo_frame {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Status=canonical_clock::Status;
struct Result{Status status=Status::applied;unsigned nextEntry=0,endpoint=0;bool excludedExternalInput=false;explicit operator bool()const noexcept{return status==Status::applied;}};
namespace detail {
// Private liveness carrier: an unavailable full copied SR remains absent.
// Only its independently classified live E bit exists. No partial carrier is
// passed to a public complete-State owner or published to a caller.
struct Live {
 std::array<unsigned,8> r,m,n;Word x0,x1,y0;I a,b;std::optional<Word> y1;bool extension=false;
 explicit Live(const Registers&s):r(s.r),m(s.m),n(s.n),x0(s.x0),x1(s.x1),y0(s.y0),a(s.a),b(s.b),y1(s.y1),extension((unsigned(s.y1)&0x20u)!=0){}
 bool publish(Registers&s)const noexcept{if(!y1)return false;s.r=r;s.m=m;s.n=n;s.x0=x0;s.x1=x1;s.y0=y0;s.y1=*y1;s.a=a;s.b=b;return true;}
};
template<class Read,class Writes>struct Machine {
 Live r;canonical_clock::detail::IO<Read,Writes>&io;const ReturnStack*actualEntryStack;unsigned depth=0,endpoint=0;
 static constexpr I q=0x1000000;
 Machine(const Registers&s,canonical_clock::detail::IO<Read,Writes>&io,const ReturnStack*stack):r(s),io(io),actualEntryStack(stack){}
 bool good()const noexcept{return io.status==Status::applied;}
 bool fail(unsigned target,Status s=Status::unsupportedCall)noexcept{if(good()){io.status=s;endpoint=target;}return false;}
 static unsigned bits(Word w)noexcept{return unsigned(w)&0xffffffu;}static Word stored(unsigned w)noexcept{return Word(dsp_lab::sign_extend(w&0xffffffu,24));}
 static I wrap(I v)noexcept{return dsp_lab::sign_extend(std::uint64_t(v)&0xffffffffffffffULL,56);}static I half(I v)noexcept{return dsp_lab::runtime::detail::floorShiftI64<1>(v);}
 static Word high(I v)noexcept{return stored(unsigned(std::uint64_t(v)>>24));}static Word low(I v)noexcept{return stored(unsigned(std::uint64_t(v)&0xffffffu));}
 unsigned at(unsigned i,int offset)noexcept{if(!good())return 0;const auto a=dsp_lab::runtime::advanceDsp56300Address24(r.r[i],offset,r.m[i],dsp_lab::runtime::AddressDirection::add);if(!a){fail(0,Status::invalidAddress);return 0;}return *a;}
 void step(unsigned i,int offset)noexcept{r.r[i]=at(i,offset);}Word get(unsigned a)noexcept{return io.get(Space::x,a);}Word y(unsigned a)noexcept{return io.get(Space::y,a);}void put(unsigned a,Word v)noexcept{io.put(Space::x,a,v);}void sy(unsigned a,Word v)noexcept{io.put(Space::y,a,v);}
 void leftA(unsigned n)noexcept{r.a=wrap(I(std::uint64_t(r.a)<<(n&63u)));}void leftB(unsigned n)noexcept{r.b=wrap(I(std::uint64_t(r.b)<<(n&63u)));}
 void setY1(Word v)noexcept{r.y1=v;r.extension=bool(bits(v)&0x20u);}Word y1()noexcept{if(!r.y1){fail(0x322,Status::invalidInput);return 0;}return *r.y1;}
 void forceE()noexcept{r.extension=true;if(r.y1)r.y1=stored(bits(*r.y1)|0x20u);}
 bool captureE()noexcept{const auto c=dsp_lab::runtime::classifyDsp56300Accumulator56(std::uint64_t(r.a)&0xffffffffffffffULL,dsp_lab::runtime::Dsp56300Scaling::none);if(!c)return fail(0x322,Status::invalidInput);r.y1.reset();r.extension=c->extension;return true;}
 template<class Function>bool frame(unsigned target,Function&&function)noexcept{if(!good())return false;if(actualEntryStack&&actualEntryStack->size+depth>=63)return fail(target,Status::invalidInput);++depth;const bool result=function();--depth;return result&&good();}
 void part1D6()noexcept{r.n[4]=0x169;r.r[4]=r.r[1];r.b=I(stored(r.r[1]))*q;const bool lower=r.b<I(0x4000)*q;step(4,stored(r.n[4]));if(lower)r.r[4]=r.r[1];}
 void macImmediate(Word value,unsigned n)noexcept{r.a=wrap(r.a+2*I(value)*(I(1)<<(23-n)));}
 bool interpolateBody()noexcept{
  sy(0x4847a,stored(r.r[4]));r.r[4]=bits(wave_cache::transfer(r.a));logicalHalfA();r.x0=y(r.r[4]);step(4,1);r.x1=low(r.a);const auto first=r.x0;r.x0=y(r.r[4]);r.a=dsp_lab::runtime::interpolateSigned24Accumulator(first,r.x0,r.x1);r.r[4]=bits(y(0x4847a));return good();
 }
 bool interpolate()noexcept{return frame(0x1a8,[&](){return interpolateBody();});}
 void remap1BD()noexcept{r.x0=0x7e0000;const bool above=r.a>=I(r.x0)*q;r.a=wrap(r.a-I(r.x0)*q);if(above)leftA(1);r.a=wrap(r.a+I(r.x0)*q);}
 void curve(unsigned entry)noexcept{if(entry!=0x1cc){fail(entry);return;}frame(entry,[&](){if(!frame(0x1bd,[&](){remap1BD();return good();}))return false;r.y0=wave_cache::transfer(r.a);r.a=wrap(I(0x48481)*q+8*I(r.y0));return interpolate();});}
 void logicalHalfA()noexcept {const auto middle=(std::uint64_t(r.a)>>24)&0xffffffu;r.a=wrap(I((std::uint64_t(r.a)&~(std::uint64_t(0xffffffu)<<24))|((middle<<1&0xffffffu)<<24)));r.a=half(r.a);}
 void storeAB(unsigned index,int displacement)noexcept{put(r.r[index],wave_cache::transfer(r.a));sy(r.r[index],wave_cache::transfer(r.b));step(index,displacement);}
 void storeX(unsigned index,int displacement)noexcept{put(r.r[index],r.x1);sy(r.r[index],r.x0);step(index,displacement);}
 void loadAB(unsigned index,int displacement)noexcept{const auto a=get(r.r[index]),b=y(r.r[index]);step(index,displacement);r.a=I(a)*q;r.b=I(b)*q;}
 void loadX(unsigned index,int displacement)noexcept{const auto x1=get(r.r[index]),x0=y(r.r[index]);step(index,displacement);r.x1=x1;r.x0=x0;}
 void restoreParts()noexcept{step(1,-stored(r.n[1]));step(4,-stored(r.n[4]));}
 void square4F51A()noexcept {
  r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);this->leftB(1);const bool negative=r.a>r.b;r.b=I(0x7fffff)*q;if(negative)r.b=wrap(-r.b);sy(r.r[5],r.x1);r.a=r.b;if(negative)r.b=0;r.a=half(r.a);step(0,1);
 }
 void exponentialTail4F50B()noexcept {
  r.y0=wave_cache::transfer(r.b);setY1(wave_cache::transfer(r.a));r.a=I(0x469b9)*q;this->macImmediate(r.y0,19);if(!this->interpolate())return;r.x0=wave_cache::transfer(r.a);r.a=wrap(2*I(r.x0)*y1());this->leftA(16);setY1(wave_cache::transfer(r.a));r.a=I(y1())*q;r.a=half(r.a);r.b=I(0x400000)*q;r.b=wrap(r.b+r.a);
 }
 void saw4F4EB()noexcept {
  r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);sy(r.r[5],r.x1);this->leftB(1);step(0,1);
  if(!r.b){r.a=wrap(-r.a);r.b=I(0x400000)*q;r.a=half(r.a);r.b=wrap(r.b+r.a);return;}
  if(r.b>0){r.a=wrap(-r.a);exponentialTail4F50B();return;}
  r.b=wrap(-r.b);r.a=half(r.a);r.a=wrap(r.a+I(r.x0)*q);const auto before=r.a;r.a=r.b;setY1(wave_cache::transfer(before));this->curve(0x1cc);if(!good())return;r.y0=wave_cache::transfer(r.a);r.b=wrap(2*I(y1())*r.y0);r.a=I(0x469b8)*q;r.y0=wave_cache::transfer(r.b);r.a=wrap(r.a-16*I(r.y0));if(!this->interpolate())return;
  r.b=I(y1())*q;r.x0=-8388608;r.b=wrap(r.b+I(r.x0)*q);r.b=wrap(-r.b);r.y0=wave_cache::transfer(r.a);r.x0=wave_cache::transfer(r.b);r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x400000;r.b=I(wave_cache::transfer(r.a))*q;r.a=wrap(r.a-I(r.x0)*q);
 }
 void sine4F525()noexcept {
  r.y0=wave_cache::transfer(r.b);sy(r.r[5],r.x1);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);setY1(wave_cache::transfer(r.a));r.a=I(0x400c2)*q;r.x0=high(r.b);this->macImmediate(r.x0,17);if(!this->interpolate())return;
  r.b=I(r.y0)*q;r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);this->leftB(1);step(0,1);if(r.b>0){exponentialTail4F50B();return;}if(!r.b){r.a=half(r.a);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);return;}
  r.x0=-8388608;r.x1=wave_cache::transfer(r.b);r.b=wrap(r.b-I(r.x0)*q);r.x0=wave_cache::transfer(r.a);r.y0=wave_cache::transfer(r.b);r.a=wrap(2*I(r.y0)*r.x0);r.b=I(r.x1)*q;r.b=wrap(-r.b);r.a=half(r.a);r.y0=wave_cache::transfer(r.b);r.b=I(y1())*q;r.b=r.b<0?wrap(-r.b):r.b;r.x0=0x400000;r.b=wrap(r.b-I(r.x0)*q);r.b=wrap(-r.b);r.x0=wave_cache::transfer(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);
 }
 void triangle334()noexcept {
  r.a=half(r.a);r.x0=0x400000;r.y0=wave_cache::transfer(r.b);r.a=wrap(r.a+I(r.x0)*q);setY1(wave_cache::transfer(r.a));const bool less=r.a<I(r.y0)*q,equal=r.a==I(r.y0)*q;step(0,1);
  if(equal){r.a=r.a<0?wrap(-r.a):r.a;r.b=I(0x400000)*q;sy(r.r[5],r.x1);r.a=wrap(r.a-r.b);r.a=wrap(-r.a);r.b=wrap(r.b+r.a);return;}
  if(less){r.b=I(0x7fffff)*q;r.b=wrap(r.b-I(r.y0)*q);sy(r.r[5],r.x1);r.y0=wave_cache::transfer(r.b);}else{r.a=wrap(-r.a);r.x0=-8388608;r.a=wrap(r.a-I(r.x0)*q);sy(r.r[5],r.x1);setY1(wave_cache::transfer(r.a));}
  r.a=I(0x469b9)*q;this->macImmediate(r.y0,19);if(!this->interpolate())return;r.x0=wave_cache::transfer(r.a);r.a=wrap(2*I(r.x0)*y1());this->leftA(16);setY1(wave_cache::transfer(r.a));r.a=I(y1())*q;r.x0=0x400000;r.b=I(y1())*q;r.a=wrap(r.a-I(r.x0)*q);
 }
 void sample4F549()noexcept {
  r.b=r.a;sy(r.r[5],r.x1);step(5,1);
  if(r.extension){r.a=I(get(r.r[0]))*q;r.x0=-0x700000;const bool old=r.a<I(r.x0)*q;put(r.r[0],wave_cache::transfer(r.b));if(!old){r.a=I(get(0x4c000))*q;sy(r.r[5],wave_cache::transfer(r.a));r.a=half(r.a);step(0,1);r.b=r.a;return;}}
  else put(r.r[0],wave_cache::transfer(r.a));r.a=I(y(r.r[5]))*q;r.a=half(r.a);step(0,1);r.b=r.a;
 }
 void smooth4F55C()noexcept {
  step(5,1);
  if(!(r.extension)){
   r.a=half(r.a);r.y0=0x400000;r.x1=get(r.r[0]);step(0,1);r.a=wrap(r.a+I(r.y0)*q);r.x0=y(r.r[5]);step(5,1);r.y0=wave_cache::transfer(r.a);r.a=I(r.x0)*q;r.a=wrap(r.a-I(r.x1)*q);const auto previous=r.x1;r.x1=wave_cache::transfer(r.a);r.a=I(previous)*q;r.a=wrap(r.a+2*I(r.x1)*r.y0);r.b=r.a;return;
  }
  r.b=I(get(0x4c000))*q;r.a=I(y(r.r[5]))*q;r.b=half(r.b);r.x0=0x400000;const auto halfNoise=wave_cache::transfer(r.b);r.b=wrap(r.b-r.a);sy(r.r[5],halfNoise);step(5,-1);r.b=r.b<0?wrap(-r.b):r.b;put(r.r[0],wave_cache::transfer(r.a));step(0,1);r.b=wrap(r.b-I(r.x0)*q);r.b=half(r.b);r.x0=0x40000;r.y0=wave_cache::transfer(r.b);r.b=wrap(-2*I(r.y0)*r.x0);sy(r.r[5],wave_cache::transfer(r.b));step(5,1);r.b=r.a;
 }
 void custom4F579()noexcept {
  this->leftB(1);r.x0=0x10000;if(!r.b)r.b=I(r.x0)*q;r.a=half(r.a);r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);r.y0=wave_cache::transfer(r.b);setY1(wave_cache::transfer(r.a));r.a=wrap(2*I(y1())*r.y0);r.b=I(y(at(4,1)))*q;r.a=wrap(r.a-I(r.x0)*q);this->leftA(1);r.b=I(stored(bits(high(r.b))&0xffffu))*q;setY1(wave_cache::transfer(r.a));this->leftB(1);r.a=I(0x40002)*q;r.a=wrap(r.a+r.b);r.r[2]=bits(wave_cache::transfer(r.a));sy(r.r[5],r.x1);step(0,1);r.x1=0x40000;r.a=I(y(r.r[2]))*q;step(2,1);r.x0=y(r.r[2]);r.a=wrap(r.a+2*I(r.x0)*y1());r.a=dsp_lab::runtime::detail::floorShiftI64<4>(r.a);r.a=wrap(r.a+I(r.x1)*q);r.r[2]=bits(wave_cache::transfer(r.a));logicalHalfA();r.x0=get(r.r[2]);step(2,1);r.x1=low(r.a);r.a=I(r.x0)*q;r.a=wrap(r.a-2*I(r.x1)*r.x0);r.x0=get(r.r[2]);r.a=wrap(r.a+2*I(r.x1)*r.x0);r.a=half(r.a);r.b=r.a;r.x0=0x400000;r.b=wrap(r.b+I(r.x0)*q);
 }
 bool waveform(unsigned entry)noexcept{if(!good())return false;switch(entry){case 0x334:triangle334();break;case 0x4f4eb:saw4F4EB();break;case 0x4f51a:square4F51A();break;case 0x4f525:sine4F525();break;case 0x4f549:sample4F549();break;case 0x4f55c:smooth4F55C();break;case 0x4f579:custom4F579();break;default:return fail(entry);}return good();}
 bool sync4F630()noexcept{
  r.a=I(get(0x1f3b))*q;r.x0=0x40000;if(r.a<=I(r.x0)*q||!good())return good();r.a=I(get(at(1,3)))*q;r.x0=y(at(4,3));r.b=I(get(0xb54))*q;if(r.a<=0)r.a=I(r.x0)*q;r.x1=get(0x46eaf);r.b=wrap(r.b+I(r.x1)*q);put(at(1,3),wave_cache::transfer(r.a));if(!r.b||!good())return good();r.b=I(r.x1)*q;r.x0=1;r.a=wrap(r.a-I(r.x0)*q);const bool prior=r.b!=0;r.b=I(get(0xb57))*q;if(prior)r.a=0;if(r.b)r.a=0;r.x0=y(0x48573);if(r.b)r.a=wrap(r.a-I(r.x0)*q);r.x0=y(at(4,3));if(r.b)r.a=wrap(r.a+I(r.x0)*q);put(at(1,3),wave_cache::transfer(r.a));return good();
 }
 bool initial4F64F()noexcept{
  r.a=I(get(at(1,3)))*q;r.b=I(stored(r.r[6]))*q;if(r.a||r.b!=I(0xc00)*q||!good())return good();r.x1=y(at(4,1));if(bits(r.x1)&0x10000u)return good();put(0xe,stored(r.r[0]));sy(0xe,stored(r.r[5]));r.r[2]=bits(get(at(1,1)));r.a=I(-0x800000)*q;forceE();step(0,1);step(5,1);put(r.r[0],wave_cache::transfer(r.a));step(0,1);if(!frame(r.r[2],[&](){return waveform(r.r[2]);}))return false;r.r[0]=bits(get(0xe));r.r[5]=bits(y(0xe));return good();
 }
 bool advance305()noexcept{
  r.a=I(y(at(4,3)))*q;if(r.a){if(!frame(0x4f64f,[&](){return initial4F64F();}))return false;r.x1=get(at(1,4));r.b=0;setY1(get(0x1f74));r.a=wrap(2*I(y1())*r.x1);step(1,1);leftA(1);sy(at(5,1),wave_cache::transfer(r.b));r.x1=wave_cache::transfer(r.a);}else{r.x1=get(r.r[1]);step(1,1);}
  r.x0=get(r.r[0]);step(0,1);r.y0=y(r.r[5]);step(5,1);r.b=wrap(2*I(r.x1)*r.x0);r.y0=y(r.r[5]);r.b=wrap(r.b+2*I(r.x1)*r.y0);setY1(0x20000);r.x0=y(at(4,1));r.a=I(get(r.r[0]))*q;const bool special=bool(bits(r.x0)&0x20000u);if(!special&&r.b>I(y1())*q)r.b=I(y1())*q;r.y0=y(0x4856b);leftB(bits(r.y0));r.a=wrap(r.a+r.b);r.r[2]=bits(get(r.r[1]));step(1,-1);
  if(special)setY1(0);else if(!captureE())return false;r.x0=y(at(4,2));put(r.r[0],special?wave_cache::transfer(r.a):high(r.a));r.a=I(get(r.r[0]))*q;step(0,1);const auto oldB=y(r.r[4]);r.a=wrap(r.a+I(r.x0)*q);r.b=I(oldB)*q;r.x1=0;r.a=I(high(r.a))*q;if(special){if(!frame(r.r[2],[&](){return waveform(r.r[2]);}))return false;r.a=r.b;return good();}return waveform(r.r[2]);
 }
 bool shared2FC()noexcept{step(1,stored(r.n[1]));if(!frame(0x1d6,[&](){part1D6();return good();}))return false;r.a=I(y(at(4,3)))*q;if(r.a&&!frame(0x4f630,[&](){return sync4F630();}))return false;r.r[0]=at(1,5);r.r[5]=at(4,5);return advance305();}
 bool writer(unsigned entry)noexcept{r.b=I(get(0))*q;r.x0=y(0x48468);if(entry==0x4f21b)r.r[1]=bits(wave_cache::transfer(r.b));if(r.b!=I(r.x0)*q||!good())return good();if(entry==0x4f223)sy(0xb0e,wave_cache::transfer(r.a));else put(entry==0x4f21b?0xb0e:0xb0f,wave_cache::transfer(r.a));return good();}
 bool shared4F701()noexcept{
  r.a=I(y(0x48468))*q;r.x0=stored(r.r[1]);if(r.a!=I(r.x0)*q){r.a=I(get(at(1,0x115)))*q;if(!r.a){r.a=I(get(0x53eba))*q;if(!r.a||!good())return good();}}
  constexpr std::array<unsigned,3> offsets{{0xffffd9,0xffffe1,0xffffe9}};
  for(unsigned i=0;i<3&&good();++i){r.n[1]=offsets[i];if(!frame(0x2fc,[&](){return shared2FC();}))return false;put(0x55fe0+i,wave_cache::transfer(r.a));if(i==0){if(!frame(0x4f21b,[&](){return writer(0x4f21b);}))return false;}else{r.b=I(get(0x4f1c3))*q;const bool choose=r.b==I(0x20000)*q;if((i==1&&!choose)||(i==2&&choose))if(!frame(0x4f223,[&](){return writer(0x4f223);}))return false;if(i==2&&!frame(0x4f22b,[&](){return writer(0x4f22b);}))return false;}r.r[1]=bits(get(0));}
  return good();
 }
};
inline Status utilityStatus(canonical_frame_utilities::Status s)noexcept{using S=canonical_frame_utilities::Status;return s==S::applied?Status::applied:s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress||s==S::unsupportedAddressing?Status::invalidAddress:s==S::unsupportedCall||s==S::unsupportedEntry?Status::unsupportedCall:Status::invalidInput;}
inline Status flushStatus(canonical_note_flush_gate::Status s)noexcept{using S=canonical_note_flush_gate::Status;return s==S::applied?Status::applied:s==S::missingWord?Status::missingWord:s==S::capacity?Status::capacity:s==S::invalidAddress||s==S::unsupportedAddressing?Status::invalidAddress:s==S::unsupportedCall?Status::unsupportedCall:Status::invalidInput;}
} // namespace detail
// Fused5634A only. Full copied SR scratch is intentionally unavailable during
// private LFO evaluation; only its exact live E condition is consumed. The real
// 51A8B/51A8D instructions overwrite A/Y1 before a complete State is materialized
// at51A8E. Standalone305/4F701 are not exposed by this status-liveness boundary.
template<class Read,class Writes,class Calls=canonical_note_flush_gate::RejectCalls>Result process(unsigned actualEntryStatus,Registers&registers,const Read&read,Writes&writes,const Calls&calls={},const ReturnStack*actualEntryStack=nullptr,std::optional<unsigned>actualEntryLoopAddress=std::nullopt,unsigned actualFlushReturnPC=0x5635e)noexcept{
 if(actualFlushReturnPC>0xffffffu||actualEntryStatus>0xffffffu||(actualEntryStatus&0x326c00u)||(actualEntryStack&&!actualEntryStack->valid())||(actualEntryLoopAddress&&*actualEntryLoopAddress>0xffffffu))return {Status::invalidInput};auto next=registers;auto pending=writes;const auto admitted=canonical_clock::process(0x101,next,read,pending);if(admitted!=Status::applied)return {admitted};canonical_clock::detail::IO<Read,Writes>io{read,pending};
 next.r[5]=canonical_clock::detail::bits(io.get(Space::x,next.r[3]));const auto cursor=dsp_lab::runtime::advanceDsp56300Address24(next.r[3],1,next.m[3],dsp_lab::runtime::AddressDirection::add);if(!cursor)return {Status::invalidAddress};next.r[3]=*cursor;next.r[1]=0x1f38;auto status=canonical_clock::process(0x257,next,read,pending);if(status!=Status::applied)return {status,0,0x257};io.put(Space::y,0x55fdc,canonical_clock::detail::raw(next.r[5]));io.put(Space::y,0x55fdd,canonical_clock::detail::raw(next.r[3]));canonical_frame_utilities::Reject reject;const auto geometry=canonical_frame_utilities::process(0x530f5,next,read,pending,reject);if(!geometry)return {detail::utilityStatus(geometry.status),0,geometry.endpoint};next.r[6]=0xc00;next.r[1]=canonical_clock::detail::bits(io.get(Space::x,0));next.r[4]=canonical_clock::detail::bits(io.get(Space::y,0));if(io.status!=Status::applied)return {io.status};
 detail::Machine<Read,Writes>machine{next,io,actualEntryStack};if(!machine.frame(0x4f701,[&](){return machine.shared4F701();}))return {io.status,0,machine.endpoint};machine.r.r[1]=machine.bits(machine.get(0));machine.r.r[4]=machine.bits(machine.y(0));machine.r.a=I(machine.get(machine.at(1,0xb1)))*machine.q;machine.setY1(0x40000);if(!machine.good()||!machine.r.publish(next))return {io.status==Status::applied?Status::invalidInput:io.status};
 ReturnStack reached;const ReturnStack*supplied=nullptr;if(actualEntryStack){if(actualEntryStack->size>=63)return {Status::invalidInput,0,0x51a8b};reached=*actualEntryStack;for(unsigned i=reached.size;i>0;--i)reached.top[i]=reached.top[i-1];reached.top[0]=actualFlushReturnPC;++reached.size;supplied=&reached;}
 const auto flushed=canonical_note_flush_gate::process(0x51a8e,next,read,pending,calls,supplied,actualEntryLoopAddress);if(flushed!=canonical_note_flush_gate::Status::applied)return {detail::flushStatus(flushed),0,0x51a8e};next.x0=0;io.put(Space::x,0x46eaf,0);io.put(Space::y,0x46ac1,0);io.put(Space::y,0x46ac2,0);next.r[1]=canonical_clock::detail::bits(io.get(Space::x,0));next.r[4]=canonical_clock::detail::bits(io.get(Space::y,0));next.b=0;
 const auto input=dsp_lab::runtime::advanceDsp56300Address24(next.r[1],0x111,next.m[1],dsp_lab::runtime::AddressDirection::add);if(!input)return {Status::invalidAddress};next.a=I(io.get(Space::x,*input))*0x1000000;io.put(Space::x,0x1f70,0);if(next.a){const auto enabled=dsp_lab::runtime::advanceDsp56300Address24(next.r[4],0x116,next.m[4],dsp_lab::runtime::AddressDirection::add);if(!enabled)return {Status::invalidAddress};next.b=I(io.get(Space::y,*enabled))*0x1000000;if(next.b&&io.status==Status::applied)return {Status::unsupportedCall,0,0x52191,true};}
 next.r[5]=canonical_clock::detail::bits(io.get(Space::y,0x55fdc));next.r[3]=canonical_clock::detail::bits(io.get(Space::y,0x55fdd));if(io.status!=Status::applied)return {io.status};registers=next;writes=pending;return {Status::applied,next.r[5]};
}
} // namespace virion::ti2::canonical_shared_lfo_frame

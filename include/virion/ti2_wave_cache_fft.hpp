#pragma once
#include "ti2_wave_cache_producer.hpp"
#include "ti2_classic_delay.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::wave_cache::fft {
namespace cd=classic_delay;
constexpr I unit=I{1}<<24;
using Journal=rt::FixedWriteJournal<Word,unsigned,32768>;
struct Registers {I a=0,b=0;Word x0=0,x1=0,y0=0,y1=0;std::array<unsigned,8> r{},n{},m{};};
struct Plan {Journal writes;Registers registers;};
inline std::optional<Word> staged(const Plan& plan,Space space,unsigned at)noexcept{return at<=0xbffff?plan.writes.latest(key(space,at)):std::nullopt;}
// This is only transaction scratch for the actual fixed low on-chip windows.
// It is reloaded from canonical memory, never an authoritative waveform cache.
struct Scratch {Plan plan;std::array<Word,2048> x{},y{};};
namespace detail {
inline I wrap(I a)noexcept{return cd::wrap(a);}
inline I acc(Word a)noexcept{return I(a)*unit;}
inline I add(I a,I b)noexcept{return wrap(a+b);}
inline I sub(I a,I b)noexcept{return wrap(a-b);}
inline I subl(I destination,I source)noexcept{return wrap(2*destination-source);}
inline I mac(I a,Word x,Word y,bool negative=false)noexcept{return wrap(a+(negative?-2:2)*I(x)*y);}
inline I rounded(I a)noexcept{return wrap(I(rt::roundShiftEvenClampI64x2<24,32>({a,0})[0])*unit);}
template<class Read> class IO final {
public:
 IO(const Read& original,Scratch& scratch):original_(original),s_(scratch){}
 bool load()noexcept {
  s_.plan.writes.clear();
  for(unsigned i=0;i<2048;++i){const auto x=original_(Space::x,0x200+i);if(!x||!word(*x))return false;s_.x[i]=*x;
   if(i<1024||i>=1536){const auto y=original_(Space::y,0x200+i);if(!y||!word(*y))return false;s_.y[i]=*y;}}
  return true;
 }
 Word get(Space space,unsigned at)noexcept {
  if(at>=0x200&&at<0xa00&&(space==Space::x||at<0x600||at>=0x800))return (space==Space::x?s_.x:s_.y)[at-0x200];
  if(at<=0xbffff){if(const auto v=s_.plan.writes.latest(key(space,at)))return *v;const auto v=original_(space,at);if(v&&word(*v))return *v;}
  failed=true;return 0;
 }
 void put(Space space,unsigned at,Word value)noexcept {
  if(at>0xbffff||!word(value)){failed=true;return;}
  const bool low=at>=0x200&&at<0xa00&&(space==Space::x||at<0x600||at>=0x800);
  if(!low){const auto v=original_(space,at);if(!v||!word(*v)){failed=true;return;}}
  if(!s_.plan.writes.stage(key(space,at),value)){capacity=true;return;}
  if(low)(space==Space::x?s_.x:s_.y)[at-0x200]=value;
 }
 bool failed=false,capacity=false;
private:const Read& original_;Scratch& s_;
};
inline unsigned advance(unsigned at,unsigned n,unsigned m,bool subtract=false)noexcept {
 if(m==0)return *rt::advanceBitReversedAddress24(at,cd::raw(n),subtract?rt::AddressDirection::subtract:rt::AddressDirection::add);
 if(m==0xffffff)return (subtract?at-n:at+n)&0xffffffu;
 return *rt::advanceCircularAddress24(at,cd::raw(n),{m+1,m},subtract?rt::AddressDirection::subtract:rt::AddressDirection::add);
}
template<class Read> Status execute(IO<Read>& io,unsigned exponent,unsigned actualM2,Registers& v)noexcept {
 const auto get=[&](Space s,unsigned r){return io.get(s,v.r[r]);};
 const auto step=[&](unsigned r,unsigned n,bool subtract=false){v.r[r]=advance(v.r[r],n,v.m[r],subtract);};
 const auto take=[&](Space s,unsigned r,unsigned n){const auto w=get(s,r);step(r,n);return w;};
 const auto put=[&](Space s,unsigned r,Word w,unsigned n){io.put(s,v.r[r],w);step(r,n);};
 const unsigned size=1u<<exponent;
 v.m[2]=actualM2;v.y1=Word(exponent);
 v.a=acc(1);v.b=acc(Word(exponent)-3);v.a=cd::shift(v.a,exponent);
 io.put(Space::y,0x5fb9e,transfer(v.b));v.b=rt::detail::floorShiftI64<1>(v.a);v.a=sub(v.a,unit);
 io.put(Space::y,0x5fb9a,transfer(v.a));io.put(Space::y,0x5fb9b,transfer(v.b));v.b=rt::detail::floorShiftI64<1>(v.b);
 io.put(Space::y,0x5fb9c,transfer(v.b));v.b=rt::detail::floorShiftI64<1>(v.b);io.put(Space::y,0x5fb9d,transfer(v.b));
 v.r[1]=0x400;v.r[0]=0x200;v.n[0]=size/4;v.n[6]=0x100;v.n[4]=v.n[0];v.n[2]=size-1;
 v.m[0]=v.m[1]=v.m[4]=v.m[5]=size-1;
 for(unsigned i=0;i<size;++i){v.x1=get(Space::x,1);v.x0=get(Space::y,1);step(1,1);put(Space::x,0,v.x1,0);put(Space::y,0,v.x0,1);}
 v.x0=take(Space::x,0,v.n[0]);v.a=acc(v.x0);v.y1=take(Space::x,0,v.n[0]);
 for(unsigned i=0;i<size/4;++i){
  v.b=acc(v.y1);v.y0=take(Space::x,0,v.n[0]);
  v.a=add(v.a,acc(v.y0));v.x1=get(Space::x,0);
  v.b=add(v.b,acc(v.x1));v.r[4]=v.r[0];v.b=add(v.b,v.a);step(0,v.n[0]);
  put(Space::x,0,transfer(v.b),v.n[0]);v.a=subl(v.a,v.b);
  {const auto oldA=transfer(v.a),oldX=v.x0;v.b=acc(get(Space::y,0));v.a=acc(oldX);v.x0=oldA;}
  v.a=sub(v.a,acc(v.y0));v.y0=take(Space::y,4,v.n[4]);
  v.b=sub(v.b,acc(v.y0));put(Space::x,0,v.x0,0);
  v.b=add(v.b,v.a);v.x0=take(Space::y,0,v.n[0]);
  put(Space::x,0,transfer(v.b),0);v.a=subl(v.a,v.b);
  {const auto oldA=transfer(v.a),oldX=v.x0;v.b=acc(get(Space::y,4));v.a=acc(oldX);v.x0=oldA;}
  v.a=add(v.a,acc(v.y0));v.y0=take(Space::y,0,v.n[0]);
  v.b=add(v.b,acc(v.y0));put(Space::x,0,v.x0,v.n[0]);
  v.a=add(v.a,v.b);v.x0=take(Space::y,0,1);
  put(Space::y,4,transfer(v.a),v.n[4]);v.b=subl(v.b,v.a);
  put(Space::y,4,transfer(v.b),v.n[4]);v.a=acc(v.x0);
  v.a=sub(v.a,acc(v.y0));v.b=acc(v.x1);
  v.b=sub(v.b,acc(v.y1));v.x0=take(Space::x,0,v.n[0]);
  v.b=add(v.b,v.a);v.y1=take(Space::x,0,v.n[0]);
  put(Space::y,4,transfer(v.b),v.n[4]);v.a=subl(v.a,v.b);
  put(Space::y,4,transfer(v.a),1);v.a=acc(v.x0);
 }
 v.n[1]=size/8;v.n[2]=4;v.m[6]=0;v.x0=Word(exponent)-3;
 for(unsigned stage=0;stage<exponent-3;++stage){
  v.r[0]=0x200;v.r[1]=v.r[0];v.r[2]=v.n[1];v.r[4]=v.r[0];step(1,v.n[1]);v.r[5]=v.r[1];v.r[6]=0x800;
  v.n[0]=advance(v.r[2],1,0xffffff);v.n[4]=v.n[5]=v.n[0];v.r[2]=advance(v.r[2],1,0xffffff,true);
  v.x1=get(Space::x,1);v.y0=get(Space::y,6);v.x0=take(Space::x,6,v.n[6]);v.b=acc(get(Space::y,0));
  v.b=mac(v.b,v.x1,v.y0,true);v.y1=take(Space::y,1,1);v.b=rounded(mac(v.b,v.x0,v.y1));v.a=acc(get(Space::y,0));
  for(unsigned outer=0;outer<v.n[2];++outer){
   for(unsigned inner=0;inner<v.r[2];++inner){
    {const auto oldB=transfer(v.b);v.a=subl(v.a,v.b);v.b=acc(get(Space::x,0));put(Space::y,4,oldB,0);}
    {const auto oldA=transfer(v.a);v.b=mac(v.b,v.x1,v.x0);v.a=acc(take(Space::x,0,1));put(Space::y,5,oldA,0);}
    v.b=rounded(mac(v.b,v.y1,v.y0));v.x1=get(Space::x,1);
    {const auto oldB=transfer(v.b);v.a=subl(v.a,v.b);put(Space::x,4,oldB,1);v.b=acc(get(Space::y,0));}
    v.b=mac(v.b,v.x1,v.y0,true);v.y1=take(Space::y,1,1);
    {const auto oldA=transfer(v.a);v.b=rounded(mac(v.b,v.x0,v.y1));put(Space::x,5,oldA,1);v.a=acc(get(Space::y,0));}
   }
   {const auto oldB=transfer(v.b);v.a=subl(v.a,v.b);v.b=acc(get(Space::x,0));put(Space::y,4,oldB,0);}
   v.b=mac(v.b,v.x1,v.x0);step(1,v.n[1]);
   {const auto oldA=transfer(v.a);v.b=rounded(mac(v.b,v.y1,v.y0));v.a=acc(take(Space::x,0,v.n[0]));put(Space::y,5,oldA,0);}
   v.x1=get(Space::x,1);v.y0=get(Space::y,6);
   {const auto oldB=transfer(v.b);v.a=subl(v.a,v.b);put(Space::x,4,oldB,v.n[4]);v.b=acc(get(Space::y,0));}
   v.b=mac(v.b,v.x1,v.y0,true);v.x0=take(Space::x,6,v.n[6]);v.y1=take(Space::y,1,1);
   {const auto oldA=transfer(v.a);v.b=rounded(mac(v.b,v.x0,v.y1));put(Space::x,5,oldA,v.n[5]);v.a=acc(get(Space::y,0));}
  }
  v.n[1]>>=1;v.n[2]=(v.n[2]<<1)&0xffffffu;
 }
 v.n[0]=2;v.n[4]=size/4;v.n[1]=2;v.n[5]=v.n[4];v.r[0]=0x200;v.r[4]=0x600;v.r[6]=0x800;v.r[2]=v.r[4];v.r[1]=0x201;v.r[5]=advance(v.r[2],v.n[2],0xffffff);v.m[4]=v.m[5]=0;
 v.x1=get(Space::x,1);v.y0=get(Space::y,6);step(5,v.n[5],true);v.a=acc(get(Space::x,5));v.b=acc(get(Space::y,0));
 for(unsigned i=0;i<v.n[2];++i){
  v.b=mac(v.b,v.x1,v.y0,true);v.x0=take(Space::x,6,v.n[6]);v.y1=take(Space::y,1,v.n[1]);
  {const auto oldA=transfer(v.a);v.b=rounded(mac(v.b,v.x0,v.y1));put(Space::x,5,oldA,v.n[5]);v.a=acc(get(Space::y,0));}
  v.a=subl(v.a,v.b);v.b=acc(get(Space::x,0));
  v.b=mac(v.b,v.x1,v.x0);v.a=acc(take(Space::x,0,v.n[0]));
  v.b=rounded(mac(v.b,v.y1,v.y0));v.x1=get(Space::x,1);v.y0=get(Space::y,6);
  {const auto oldB=transfer(v.b);v.a=subl(v.a,v.b);put(Space::x,4,oldB,v.n[4]);v.b=acc(get(Space::y,0));}
 }
 put(Space::x,5,transfer(v.a),v.n[5]);for(unsigned r:{0u,1u,4u,5u,6u})v.m[r]=actualM2;
 return io.capacity?Status::capacity:io.failed?Status::missingWord:Status::applied;
}
} // namespace detail
// Original P5FD0D..P5FDAE. Qualified geometry is exponent3..9, M2 linear,
// Y16=1, ordinary fractional scaling and convergent rounding (SR_S0/S1/RM/SC0).
// Setup/canonical scratch and twiddles are supplied; no trigonometry or tables
// are synthesized. Failure leaves output Plan and backing memory unchanged.
template<class Read> Status transform(const Read& original,const Registers& actual,unsigned actualStatus,Scratch& scratch,Plan& output)noexcept {
 if(actual.y1<3||actual.y1>9||actual.m[2]!=0xffffff||actualStatus>0xffffff||(actualStatus&0x202c00u))return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(actual.r[i]>0xffffff||actual.n[i]>0xffffff||actual.m[i]>0xffffff)return Status::invalidInput;
 if(!word(actual.x0)||!word(actual.x1)||!word(actual.y0)||!word(actual.y1)||actual.a!=detail::wrap(actual.a)||actual.b!=detail::wrap(actual.b))return Status::invalidInput;
 const auto one=original(Space::y,0x16);if(!one||*one!=1)return Status::invalidInput;
 detail::IO<Read> io(original,scratch);if(!io.load())return Status::missingWord;
 auto registers=actual;const auto status=detail::execute(io,unsigned(actual.y1),actual.m[2],registers);if(status!=Status::applied)return status;scratch.plan.registers=registers;output=scratch.plan;return Status::applied;
}
struct FrameResult {unsigned bands=0,decodedCursor=0,outputCursor=0,nextEntry=0;Word remaining=0;};
// P5FCA2 through the5FD05 branch: one actual source frame, all authored bands.
// The returned nextEntry is5FCA1 (actual scheduler budget check) or5FD06 (real
// workspace restore/deferred frees). Neither action is inferred or executed.
template<class Read> Status produceFrame(const Read& original,const Registers& actual,unsigned actualStatus,Scratch& scratch,Plan& output,FrameResult& result)noexcept {
 if(!word(actual.x0)||!word(actual.x1)||!word(actual.y0)||!word(actual.y1)||actual.a!=detail::wrap(actual.a)||actual.b!=detail::wrap(actual.b))return Status::invalidInput;
 if(actualStatus>0xffffff||(actualStatus&0x202c00u)||actual.m[0]!=0xffffff||actual.m[1]!=0xffffff||actual.m[2]!=0xffffff)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(actual.r[i]>0xffffff||actual.n[i]>0xffffff||actual.m[i]>0xffffff)return Status::invalidInput;
 const auto one=original(Space::y,0x16);if(!one||*one!=1)return Status::invalidInput;
 detail::IO<Read> io(original,scratch);if(!io.load())return Status::missingWord;
 auto v=actual;FrameResult next;
 const auto get=[&](Space s,unsigned r){return io.get(s,v.r[r]);};
 const auto step=[&](unsigned r,unsigned n){v.r[r]=detail::advance(v.r[r],n,v.m[r]);};
 const auto take=[&](Space s,unsigned r,unsigned n){const auto w=get(s,r);step(r,n);return w;};
 const auto put=[&](Space s,unsigned r,Word w,unsigned n){io.put(s,v.r[r],w);step(r,n);};
 const auto putLong=[&](unsigned r,Word x,Word y,unsigned n){io.put(Space::x,v.r[r],x);io.put(Space::y,v.r[r],y);step(r,n);};
 const auto takeLong=[&](unsigned r,unsigned n){v.x1=get(Space::x,r);v.x0=get(Space::y,r);step(r,n);};
 v.a=detail::acc(1);v.y1=take(Space::x,3,1);if(v.y1<3||v.y1>9)return Status::invalidInput;
 unsigned size=1u<<unsigned(v.y1);v.a=detail::acc(Word(size));io.put(Space::y,0x5fb99,transfer(v.a));v.a=rt::detail::floorShiftI64<1>(v.a);v.a=detail::sub(v.a,unit);v.n[6]=unsigned(transfer(v.a));
 v.r[1]=0x400;
 // ASR by the actual exponent precedes ASL9, retaining the full accumulator.
 v.a=detail::acc(1);for(unsigned i=0;i<unsigned(v.y1);++i)v.a=rt::detail::floorShiftI64<1>(v.a);v.a=cd::shift(v.a,9);
 v.r[2]=0x800;v.n[2]=unsigned(transfer(v.a));v.r[0]=rc::address(io.get(Space::y,0x5fba2));v.a=0;
 putLong(1,0,0,1);v.y0=take(Space::x,0,1);step(2,v.n[2]);takeLong(2,v.n[2]);
 for(unsigned i=0;i<v.n[6];++i){v.a=detail::mac(0,v.y0,v.x0);v.b=detail::mac(0,v.x1,v.y0);v.y0=take(Space::x,0,1);takeLong(2,v.n[2]);putLong(1,transfer(v.a),transfer(v.b),1);}
 v.a=rt::detail::floorShiftI64<1>(detail::acc(v.y0));put(Space::x,1,transfer(v.a),1);v.a=0;
 for(unsigned i=0;i<v.n[6];++i)putLong(1,0,0,1);
 io.put(Space::y,0x5fba2,Word(v.r[0]));io.put(Space::y,0x5fb9f,Word(v.r[3]));next.decodedCursor=v.r[0];
 for(unsigned band=0;band<10;++band){
  const unsigned exponent=unsigned(v.y1);const auto status=detail::execute(io,exponent,v.m[2],v);if(status!=Status::applied)return status;
  ++next.bands;v.r[1]=0x600;v.n[1]=unsigned(io.get(Space::y,0x5fb9b));v.r[4]=rc::address(io.get(Space::y,0x5fba1));v.r[3]=rc::address(io.get(Space::y,0x5fb9f));step(1,v.n[1]);v.r[2]=v.r[1];
  for(unsigned i=0;i<v.n[1];++i){v.x0=take(Space::x,1,1);put(Space::x,4,v.x0,1);}
  v.r[1]=0x600;for(unsigned i=0;i<v.n[1];++i){v.x0=take(Space::x,1,1);put(Space::x,4,v.x0,1);}
  v.x0=take(Space::x,2,1);put(Space::x,4,v.x0,1);io.put(Space::y,0x5fba1,Word(v.r[4]));next.outputCursor=v.r[4];
  v.b=detail::acc(take(Space::x,3,1));v.r[1]=0x400;
  if(!v.b){v.a=detail::sub(detail::acc(io.get(Space::y,0x5fba5)),unit);v.r[3]=rc::address(io.get(Space::y,0x5fba0));io.put(Space::y,0x5fba5,transfer(v.a));next.remaining=transfer(v.a);next.nextEntry=v.a>0?0x5fca1:0x5fd06;
   if(io.capacity)return Status::capacity;if(io.failed)return Status::missingWord;scratch.plan.registers=v;output=scratch.plan;result=next;return Status::applied;}
  v.n[1]=rc::address(take(Space::x,3,1));v.n[6]=rc::address(take(Space::x,3,1));v.y1=transfer(v.b);v.a=0;
  if(v.y1<3||v.y1>9||v.n[6]>512)return Status::invalidInput;
  step(1,v.n[1]);step(1,1);for(unsigned i=0;i<v.n[6];++i)putLong(1,0,0,1);
  size=1u<<unsigned(v.y1);v.a=detail::acc(Word(size));io.put(Space::y,0x5fb99,transfer(v.a));io.put(Space::y,0x5fb9f,Word(v.r[3]));
 }
 return io.capacity?Status::capacity:Status::invalidInput;
}
} // namespace virion::ti2::wave_cache::fft

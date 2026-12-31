#pragma once
#include "ti2_classic_delay.hpp"
#include "ti2_part_control_owner.hpp"
namespace virion::ti2::classic_reverb {
using AllWrites=dsp_lab::runtime::FixedWriteJournal<std::int32_t,std::uint32_t,736>;
using namespace classic_delay;
// The part's negative-X64 branch shares63..6F with Classic Delay. These
// additional words are the original70..77 profile/control/tap histories.
// P50EF5 is a part constructor, not an effect-mode reset. It clears both
// actual allocation descriptors and filter histories, preserving controls,
// LFO phases and profile histories. Allocation/DMA remains a later event.
inline bool construct(part_control::PartSnapshot& actual)noexcept {
 if(!actual.valid())return false;
 const auto x=[&](unsigned offset)->Word&{return actual.x[0x40+offset];};
 const auto y=[&](unsigned offset)->Word&{return actual.y[0x40+offset];};
 y(0x64)=0;y(0x6f)=raw(actual.originalR1);for(unsigned i=0x6c;i<=0x6f;++i)x(i)=0;
 y(0x7f)=0;y(0x8a)=raw(actual.originalR1);for(unsigned i=0x87;i<=0x8a;++i)x(i)=0;x(0x8f)=0;y(0x8f)=0;return true;
}
struct State {
 classic_delay::State common{};
 Word decayX70=0,decayRawX71=0,dampingX72=0,dampingRawY72=0;
 Word maximumX73=0,phaseY73=0,leftX74=0,rightY74=0;
 unsigned profile=0,cursorY64=0,tapY75=0,tapX76=0,tapY76=0,tapX77=0,tapY77=0;
 bool valid()const noexcept {
  if(!common.valid()||profile>=4)return false;
  for(auto w:{decayX70,decayRawX71,dampingX72,dampingRawY72,maximumX73,phaseY73,leftX74,rightY74})if(!word(w))return false;
  for(auto p:{cursorY64,tapY75,tapX76,tapY76,tapX77,tapY77})if(p>=16382)return false;
  return true;
 }
};
struct Resources {
 std::array<std::array<Word,44>,4> geometry{};
 std::array<std::array<Word,9>,4> curve{};
 std::array<Word,33> dampingCurve{};std::array<Word,10> modes{};Word lfoPredecessor4696C=0;std::array<Word,22> clocks{};
 static constexpr unsigned count=278,byteSize=32+3*count;
 bool valid()const noexcept {for(auto row:geometry)for(auto w:row)if(!word(w))return false;for(auto row:curve)for(auto w:row)if(!word(w))return false;for(auto w:dampingCurve)if(!word(w))return false;for(auto w:modes)if(!word(w))return false;for(auto w:clocks)if(!word(w))return false;return word(lfoPredecessor4696C);}
 static std::optional<Resources> parse(const std::uint8_t* b,std::size_t size)noexcept {
  if(!b||size!=byteSize)return {};constexpr std::array<unsigned,8> h{{0x56525656,1,0x50f14,4,44,9,33,count}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(b,32,i,{4,32,dsp_lab::ByteOrder::little})!=h[i])return {};
  Resources r;unsigned i=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(b+32,3*count,i++,{3,24,dsp_lab::ByteOrder::little}));};
  for(auto& row:r.geometry)for(auto& w:row)w=get();for(auto& row:r.curve)for(auto& w:row)w=get();for(auto& w:r.dampingCurve)w=get();for(auto& w:r.modes)w=get();r.lfoPredecessor4696C=get();for(auto& w:r.clocks)w=get();if(!r.valid())return {};return r;
 }
};
// Includes the four coefficient cells that51004 reads without writing. They
// belong to the executing DSP's shared original memory, not a static preset.
struct ImmediateNull {
 Word wetX63=0,cursorY64=0;
 bool valid()const noexcept{return word(wetX63)&&word(cursorY64)&&I(wetX63)+2*I(cursorY64)==0;}
};
struct Context {classic_delay::Context common{};std::array<Word,9> coefficients{};Word enabled46D92=0,attemptsY46DCA=0,limitY46DCB=0;
 bool valid()const noexcept {if(!common.valid())return false;for(auto w:coefficients)if(!word(w))return false;return word(enabled46D92)&&word(attemptsY46DCA)&&word(limitY46DCB);}
};
struct Ring {
 static constexpr unsigned count=16382;
 std::array<Word,count> words{};
 bool valid()const noexcept{for(auto w:words)if(!word(w))return false;return true;}
};
inline I rounded(I a)noexcept{return I(rt::roundShiftEvenClampI64x2<24,32,rt::IntegerTransferBackend::portable>({wrap(a),0})[0])*unit;}
inline Word shaped(Word q)noexcept{return transfer(I(q)*unit+I(q)*(unit>>7)+I(q)*(unit>>14));}
inline bool decay(State& s,const Resources& r,Word q)noexcept {
 if(!s.valid()||!r.valid()||!rawControl(q))return false;
 const auto coordinate=16*I(expand(q));const auto index=unsigned(coordinate>>24);if(index>=8)return false;
 const auto v=transfer(rt::interpolateSigned24Accumulator(r.curve[s.profile][index],r.curve[s.profile][index+1],Word((std::uint64_t(coordinate)&0xffffffu)>>1)));
 s.decayRawX71=q;s.decayX70=transfer(2*I(v)*v);return true;
}
inline bool damping(State& s,const Resources& r,Word q)noexcept {
 if(!s.valid()||!r.valid()||!rawControl(q))return false;
 const auto v=expand(Word(0x800000-q));const auto coordinate=8*I(v)+16*unit;
 const auto index=rt::detail::floorShiftI64<24>(coordinate);if(index<0||index>=32)return false;
 const auto a=rt::interpolateSigned24Accumulator(r.dampingCurve[unsigned(index)],r.dampingCurve[unsigned(index)+1],Word((std::uint64_t(coordinate)&0xffffffu)>>1));
 const auto second=16*I(transfer(a));const auto at=rt::detail::floorShiftI64<24>(second);if(at<0||at>=8)return false;
 const auto b=rt::interpolateSigned24Accumulator(r.curve[s.profile][unsigned(at)],r.curve[s.profile][unsigned(at)+1],Word((std::uint64_t(second)&0xffffffu)>>1));
 s.dampingRawY72=q;s.dampingX72=transfer(2*I(transfer(b))*0x7f0000+0x40000*unit);return true;
}
// Raw258's50DE5 body receives the actual A word after the +1B pointer
// adjustment. Unlike113's Delay-Mix frontend, this body does not expand A.
inline bool mix(State& s,const classic_delay::Resources& r,Word actualA)noexcept {
 if(!s.valid()||!r.valid()||!rawControl(actualA))return false;const auto q=actualA;
 I a=I(q)*unit+I(q)*(unit>>2)+I(q)*(unit>>3);const auto y1=transfer(a);a+=I(y1)*(unit>>7)+I(y1)*(unit>>14);const auto expanded=transfer(a);
 const auto coordinate=64*I(expanded);const auto at=unsigned(coordinate>>24);if(at>=32)return false;
 const auto lookup=transfer(rt::interpolateSigned24Accumulator(r.mix[at],r.mix[at+1],Word((std::uint64_t(coordinate)&0xffffffu)>>1)));
 s.common.wetX63=transfer(rt::detail::floorShiftI64<2>(I(expanded)*unit)+rt::detail::floorShiftI64<1>(I(lookup)*unit)+rt::detail::floorShiftI64<2>(I(lookup)*unit));s.common.dryY63=transfer(4*(I(0x7f0000)-q)*unit);return true;
}
// Raw262's color path includes its original +12 offset before503B0.
inline bool color(State& s,const classic_delay::Resources& r,Word actualY0,Word rate484B7)noexcept {
 if(!s.valid()||!r.valid()||!rawControl(actualY0)||!word(rate484B7))return false;
 I a=4*I(actualY0)*0x600000-2*I(0x300000)*unit;const bool highpass=a>0;if(!highpass)a+=0x800000*unit;a+=0xc0000*unit;
 const auto input=std::max(Word(0),transfer(a+I(rate484B7)*unit));const auto coordinate=rt::detail::floorShiftI64<8>(2*I(input)*0x1f00);const auto at=unsigned(coordinate>>24);if(at>=31)return false;const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 a=rt::interpolateSigned24Accumulator(r.filter[2*at],r.filter[2*at+2],fraction);I b=rt::interpolateSigned24Accumulator(r.filter[2*at+1],r.filter[2*at+3],fraction);a=shift(a,1);b=shift(b,1);
 s.common.filter=highpass?Coefficients{transfer(a-b),transfer(-a),transfer(a)}:Coefficients{transfer(a-b),transfer(b),transfer(b)};return true;
}
// Complete260/261 bodies at their actual adjusted subregion, including the
// otherwise inaudible retained LFO descriptor side effects.
inline bool receiveDecay(State& s,const Resources& r,const lfo_words::Resources& waves,Word q,Word actualRate484B5,Word& notification481AA)noexcept {
 auto n=s;auto notification=notification481AA;if(!decay(n,r,q)||!classic_delay::lfoRateFromY0(n.common,waves,expand(q),actualRate484B5,notification,r.lfoPredecessor4696C))return false;s=n;notification481AA=notification;return true;
}
inline bool receiveDamping(State& s,const Resources& r,Word q,const std::array<Word,6>& actualWaveCallbacks)noexcept {
 auto n=s;if(!damping(n,r,q)||!classic_delay::lfoWaveFromY0(n.common,q>0x50000?0x10000:q,actualWaveCallbacks))return false;s=n;return true;
}
inline bool time(State& s,Word actualY0,Word rate484B6,const classic_delay::Context& context)noexcept{return s.valid()&&classic_delay::time(s.common,actualY0,rate484B6,context);}
inline bool feedback(State& s,Word actualA)noexcept{return s.valid()&&classic_delay::feedback(s.common,actualA);}
// Raw264 stores its selected division and the actual adjusted owner pointer.
// Its callback returns here;50E47 runs on the next explicit audio visit.
inline bool clock(State& s,const Resources& r,Word actualY0,unsigned adjustedOriginalR1)noexcept {
 if(!s.valid()||!r.valid()||!rawControl(actualY0)||adjustedOriginalR1>0xffffffu)return false;
 s.common.syncX6A=r.clocks[std::min(unsigned(actualY0)>>16,21u)];s.common.stampY6F=raw(adjustedOriginalR1);return true;
}
// P51123 retunes addresses without resetting populated memory or audio history.
inline bool profile(State& s,const Resources& r,unsigned selected)noexcept {
 if(!s.valid()||!r.valid()||selected>=4)return false;auto n=s;n.profile=selected;const auto& g=r.geometry[selected];n.maximumX73=transfer(I(g[42])*512*unit);
 const auto at=[&](Word offset)->std::optional<unsigned>{I a=I(s.cursorY64)+offset;if(a>=Ring::count)a-=Ring::count;if(a<0||a>=Ring::count)return {};return unsigned(a);};
 const auto a=at(g[42]),b=at(g[42]+g[38]),c=at(g[42]+g[39]),d=at(g[42]+g[40]),e=at(g[42]+g[41]);if(!a||!b||!c||!d||!e)return false;
 n.tapY75=*a;n.tapX76=*b;n.tapY76=*c;n.tapX77=*d;n.tapY77=*e;
 if(!decay(n,r,n.decayRawX71)||!damping(n,r,n.dampingRawY72))return false;
 if(n.common.modeX64<0)n.common.maximumY65=n.maximumX73;s=n;return true;
}
inline bool type(State& s,const Resources& r,Word rawQ16)noexcept{if(!rawControl(rawQ16))return false;return profile(s,r,std::min(unsigned(rawQ16)>>16,3u));}
struct ModeEffects {Word releaseYB4E=0;};
// Raw257's50E00 producer AFTER its original+1B part-address adjustment.
// Fractional bit15 deliberately selects an odd, cross-record table word.
inline bool mode(State& s,const Resources& r,Word q,ModeEffects& effects)noexcept {
 if(!s.valid()||!r.valid()||!rawControl(q)||!word(effects.releaseYB4E))return false;auto n=s;auto e=effects;
 I value=q;if(value>=0x10000)value+=0x10000;value=std::min(value,I(0x40000));const auto previous=n.common.modeX64;n.common.modeX64=Word(value);
 if(!value){if(previous){e.releaseYB4E=0x177;n.common.rightY6B=0x7f0000;}s=n;effects=e;return true;}
 const auto at=unsigned(value>>15);if(at+1>=r.modes.size())return false;n.common.leftX6B=r.modes[at];n.common.rightY6B=r.modes[at+1];
 if(n.common.leftX6B<0){n.common.modeX64=n.common.leftX6B;n.common.leftX6B=0;if(!profile(n,r,n.profile))return false;n.common.maximumY65=n.maximumX73;}else n.common.maximumY65=0x7f0000;
 s=n;effects=e;return true;
}
// P51004's complete32-sample lattice. X/Y access the same actual external
// allocation. Geometry and coefficient clocks are original program words.
inline bool network(Ring& ring,State& s,Context& context,const Resources& resources,
 std::array<Word,32>& left,std::array<Word,32>& right,AllWrites* writes=nullptr,unsigned originalBase=0x80000)noexcept {
 if(!ring.valid()||!s.valid()||!context.valid()||!resources.valid())return false;
 auto& c=context.coefficients;const auto y=shaped(s.decayX70);
 c[0]=y;c[2]=transfer(2*I(y)*s.dampingX72);c[3]=transfer((I(0x800000)-s.dampingX72)*unit);
 c[5]=std::clamp(transfer(0x333333*unit+2*I(y)*0x600000),Word(0x39999a),Word(0x4f5c29));
 c[6]=std::clamp(transfer(0x200000*unit+2*I(y)*0x466666),Word(0x266666),Word(0x3d70a4));
 auto g=resources.geometry[s.profile];g[35]=s.phaseY73;
 unsigned gi=0,ci=0,p2=s.tapY77,p3=s.tapX76,p4=s.tapY76,p5=s.tapX77;bool ok=true;
 const auto next=[&](){const auto v=g[gi];gi=(gi+1)%38;return v;};
 const auto coeff=[&](){const auto v=c[ci];ci=(ci+1)%9;return v;};
 const auto step=[&](unsigned& p,I n){if(n< -0x800000||n>0x7fffff){ok=false;return;}const auto at=rt::advanceCircularAddress24(0x80000+p,Word(n),{Ring::count,0x3fff},rt::AddressDirection::add);if(!at||*at<0x80000||*at>=0x80000+Ring::count){ok=false;return;}p=*at-0x80000;};
 const auto read=[&](unsigned p){return ring.words[p];};
 const auto readStep=[&](unsigned& p,I n){const auto v=read(p);step(p,n);return v;};
 const auto writeStep=[&](unsigned& p,I n,I v){const auto stored=transfer(v);if(writes&&!writes->stage(originalBase+p,stored))ok=false;ring.words[p]=stored;step(p,n);};
 Word n2=next(),n3=next(),n4=next(),n5=next();I a=0,b=0;Word x0=0,x1=0,y0=0,y1=0;
 for(unsigned i=0;i<32;++i) {
  x0=read(p3);y1=coeff();a=2*I(x0)*y1;y0=read(p4);b=2*I(y1)*y0;x1=coeff();
  writeStep(p3,n3,a);a=2*I(x1)*x0;writeStep(p4,n4,b);b=2*I(x1)*y0;n3=next();n4=next();
  x0=readStep(p2,n2);y0=readStep(p5,n5);a-=2*I(x1)*y0;n5=next();b-=2*I(x1)*x0;n2=next();
  x0=readStep(p3,n3);y0=readStep(p4,n4);a+=2*I(x1)*x0;n3=next();b+=2*I(x1)*y0;n4=next();
  x0=readStep(p2,n2);y0=readStep(p5,n5);a+=2*I(x1)*y0;n5=next();b+=2*I(x1)*x0;n2=next();
  x0=readStep(p3,n3);y0=readStep(p4,n4);a-=2*I(x1)*x0;n3=next();b-=2*I(x1)*y0;n4=next();
  x0=readStep(p2,n2);y0=readStep(p5,n5);a-=2*I(x1)*y0;n5=next();b-=2*I(x1)*x0;n2=next();
  x0=readStep(p3,n3);y0=readStep(p4,n4);a=rounded(a+2*I(x1)*x0);n3=next();b=rounded(b+2*I(x1)*y0);n4=next();left[i]=transfer(a);
  x1=read(p2);y0=readStep(p5,n5);a=I(x1)*unit;n5=next();a=rounded(a+2*I(y1)*y0);x0=read(p3);right[i]=transfer(b);b=I(x1)*unit;
  writeStep(p2,n2,a);y0=coeff();b=rounded(b+2*I(x0)*y1);n2=next();writeStep(p3,n3,b);y1=coeff();
  x1=readStep(p4,1);a=2*I(x1)*y0;x1=readStep(p4,-1);a=rounded(a+2*I(y1)*x1);n3=next();x1=readStep(p5,1);
  b=I(readStep(p2,n2))*unit;writeStep(p4,n4,a);a=2*I(x1)*y0;x1=readStep(p5,-1);a=rounded(a+2*I(y1)*x1);n4=next();
  x1=read(p3);y0=coeff();writeStep(p5,n5,a);b=rounded(b-2*I(x1)*y0);n5=next();
  a=I(readStep(p4,n4))*unit;const auto oldB=transfer(b);b=I(x1)*unit;x1=oldB;b=rounded(b+2*I(x1)*y0);n2=next();
  writeStep(p3,n3,b);a=rounded(a+2*I(x1)*y0);n3=next();b=I(readStep(p2,n2))*unit;y1=transfer(a);a=I(x1)*unit;n4=next();a=rounded(a-2*I(y1)*y0);
  writeStep(p5,n5,a);b=rounded(b-2*I(y1)*y0);n5=next();a=I(read(p4))*unit;x1=transfer(b);b=I(y1)*unit;b=rounded(b+2*I(x1)*y0);n2=next();
  y0=coeff();writeStep(p3,n3,b);a=rounded(a+2*I(x1)*y0);n3=next();{const auto previousX1=x1;writeStep(p4,n4,a);x1=transfer(a);a=I(previousX1)*unit;}n4=next();a=rounded(a-2*I(x1)*y0);
  b=I(read(p2))*unit;x1=read(p3);writeStep(p5,n5,a);b=rounded(b-2*I(x1)*y0);n5=next();a=I(read(p4))*unit;
  writeStep(p2,n2,b);y1=transfer(b);b=I(x1)*unit;n2=next();b=rounded(b+2*I(y1)*y0);x1=read(p5);writeStep(p3,n3,b);a=rounded(a-2*I(x1)*y0);n3=next();
  {const auto previousX1=x1;writeStep(p4,n4,a);x1=transfer(a);a=I(previousX1)*unit;}n4=next();a=rounded(a+2*I(x1)*y0);b=I(read(p2))*unit;y0=coeff();x1=read(p3);writeStep(p5,n5,a);b=rounded(b+2*I(x1)*y0);n5=next();
  x0=g[gi];a=I(coeff())*unit;a+=I(x0)*unit;writeStep(p2,n2,b);y1=transfer(b);b=I(x1)*unit;
  g[gi]=raw(rt::detail::floorShiftI64<24>(a));gi=(gi+1)%38;a=std::abs(a);x1=read(p5);b=rounded(b-2*I(y1)*y0);x0=transfer(a);a=I(read(p4))*unit;
  writeStep(p3,n3,b);y1=coeff();a=rounded(a+2*I(x1)*y0);b=2*I(x0)*y1;{const auto previousX1=x1;writeStep(p4,n4,a);x1=transfer(a);a=I(previousX1)*unit;}a=rounded(a-2*I(x1)*y0);y0=raw(rt::detail::floorShiftI64<24>(b));
  n4=y0;writeStep(p5,n5,a);n5=y0;
  // LSL/ASR change only B1:B0 for LSL, preserving B2. The fraction
  // subsequently passed to the interpolating MACR is its exact B0 word.
  b=classic_delay::high(b,(unsigned(raw(rt::detail::floorShiftI64<24>(b)))<<1)&0xffffffu);b=rt::detail::floorShiftI64<1>(b);x0=raw(b);
  step(p4,-I(n4));a=I(readStep(p4,1))*unit;y0=readStep(p4,n4);a-=I(y0)*unit;step(p5,-I(n5));b=I(readStep(p5,1))*unit;y1=readStep(p5,n5);
  x1=transfer(a);a=I(y0)*unit;b-=I(y1)*unit;n4=next();a=rounded(a+2*I(x1)*x0);n5=next();x1=transfer(b);b=I(y1)*unit;n2=next();n3=next();b=rounded(b+2*I(x1)*x0);
  writeStep(p4,n4,a);n4=next();writeStep(p5,n5,b);n5=next();if(!ok)return false;
 }
 s.tapX76=p3;s.tapY76=p4;s.tapX77=p5;s.tapY77=p2;s.phaseY73=g[35];return true;
}
struct PredelayRamp {I accumulator=0,increment=0;Word step=0;};
// P50F84..96, retaining the original B2=0 when Y6F=0 before B1/B0
// history loads. A negative saved high word is not a signed48 accumulator.
inline std::optional<PredelayRamp> predelayRamp(const State& state,Word rampClock)noexcept {
 if(!state.valid()||!word(rampClock))return {};const auto& s=state.common;const auto& history=s.history[0];
 const I a=rt::detail::floorShiftI64<9>((I(0x800000)-s.currentY66)*unit)-2*unit;
 I b=I((std::uint64_t(unsigned(history.delayHigh)&0xffffffu)<<24)|history.delayLow);if(s.stampY6F)b=a;
 const auto step=transfer(shift(wrap(a-b),7));const I increment=2*I(step)*rampClock;return PredelayRamp{wrap(b+increment),increment,step};
}
// P50F7E/P50FC2. The original reverb runs its pre-delay at32 samples per
// visit. Mode-3 places the shared filter inside its feedback write path.
inline bool predelay(Ring& ring,State& state,Word rampClock,const std::array<Word,32>& mono,
 unsigned base,NeighborWrites* neighbors,const rt::FixedWriteJournal<Word,std::uint32_t,128>* preceding=nullptr,AllWrites* writes=nullptr)noexcept {
 auto& s=state.common;auto& history=s.history[0];
 const auto ramp=predelayRamp(state,rampClock);if(!ramp)return false;I b=ramp->accumulator;const auto increment=ramp->increment;unsigned position=base+state.cursorY64,tap=base+state.tapY75;
 auto lastInput=history.input,lastOutput=history.output;
 const auto advance=[&](unsigned& p,Word n,rt::AddressDirection direction){const auto at=rt::advanceCircularAddress24(p,n,{Ring::count,0x3fff},direction);if(!at)return false;p=*at;return true;};
 const auto read=[&](unsigned p)->std::optional<Word>{if(p>=base&&p<base+Ring::count)return ring.words[p-base];if(neighbors)if(const auto w=neighbors->writes.latest(p))return w;if(preceding)if(const auto w=preceding->latest(p))return w;return neighbors?neighbors->read(p):std::nullopt;};
 const auto write=[&](unsigned p,Word v){if(writes&&!writes->stage(p,v))return false;if(p>=base&&p<base+Ring::count){ring.words[p-base]=v;return true;}return neighbors&&neighbors->write(p,v);};
 auto offset=raw(rt::detail::floorShiftI64<24>(b));if(!advance(position,offset,rt::AddressDirection::subtract))return false;
 const auto feedback=s.modeX64==-1?0:s.feedbackY6A;
 for(unsigned i=0;i<32;++i){
  b=high(b,(unsigned(raw(rt::detail::floorShiftI64<24>(b)))<<1)&0xffffffu);b=rt::detail::floorShiftI64<1>(b);const auto fraction=raw(b);
  b=shift(b,1);b=high(b,(unsigned(raw(rt::detail::floorShiftI64<24>(b)))&0xffffffu)>>1);
  const auto first=read(position);if(!first||!advance(position,1,rt::AddressDirection::subtract))return false;const auto second=read(position);if(!second||!advance(position,offset,rt::AddressDirection::add))return false;
  const auto delayed=transfer(I(*first)*unit+2*I(fraction)*(I(*second)-*first));b=wrap(b+increment);
  const bool inside=s.modeX64==-3;const auto input=inside?transfer(I(mono[i])*unit-2*I(delayed)*feedback):delayed;
  const auto filtered=transfer(2*(I(s.filter.b1)*lastInput+I(s.filter.feedback)*input+I(s.filter.b0)*lastOutput));
  lastInput=input;lastOutput=filtered;const auto stored=inside?filtered:transfer(I(mono[i])*unit-2*I(filtered)*feedback);
  if(!write(position,stored)||!write(tap,filtered)||!advance(tap,1,rt::AddressDirection::subtract))return false;
  offset=raw(rt::detail::floorShiftI64<24>(b));if(i<31&&!advance(position,offset,rt::AddressDirection::subtract))return false;
 }
 history={raw(rt::detail::floorShiftI64<24>(b)),std::uint32_t(std::uint64_t(b)&0xffffffu),lastInput,lastOutput};
 if(tap<base||tap>=base+Ring::count)return false;state.tapY75=tap-base;
 const auto cursor=rt::advanceCircularAddress24(base+state.cursorY64,32,{Ring::count,0x3fff},rt::AddressDirection::subtract);if(!cursor||*cursor<base||*cursor>=base+Ring::count)return false;state.cursorY64=*cursor-base;s.stampY6F=0;return true;
}
enum class Status {applied,invalidInput,uninitialized,unsupportedMode,missingMemory};
class Graph final {
public:
 bool restore(const Ring& ring,unsigned actualBase,const State& snapshot)noexcept {
  if(!ring.valid()||!snapshot.valid()||actualBase<0x70000||actualBase>0xc0000-Ring::count||(actualBase&0x3fff))return false;
  ring_=ring;state_=snapshot;base_=actualBase;ready_=true;return true;
 }
 Status process(Graph& scratch,const Resources& resources,Context& actual,Stereo& audio,const rt::FixedWriteJournal<Word,std::uint32_t,128>* preceding=nullptr)const noexcept {
  if(!ready_)return Status::uninitialized;if(&scratch==this||!resources.valid()||!actual.valid()||!state_.valid())return Status::invalidInput;
  for(auto lane:audio)for(auto w:lane)if(!word(w))return Status::invalidInput;
  const auto& s=state_.common;const auto address=I(base_+state_.cursorY64);
  if(I(s.wetX63)+2*address==0||!s.modeX64||I(actual.enabled46D92)+address==0){scratch=*this;scratch.allWrites_.clear();return Status::applied;}
  if(s.modeX64>0||s.modeX64< -3)return Status::unsupportedMode;
  // A complete backing-memory refresh below replaces every scratch ring word.
  // Preserve retained state without first copying the ring it will overwrite.
  if(actual.common.memory&&actual.common.memory->contains(base_,Ring::count)){
   scratch.ready_=ready_;scratch.base_=base_;scratch.state_=state_;
  }else scratch=*this;
  scratch.allWrites_.clear();scratch.neighbors_={};scratch.neighbors_.earlierOwner=actual.common.earlierOwner;scratch.neighbors_.earlierWord=actual.common.earlierWord;if(actual.common.memory)scratch.neighbors_.memory=*actual.common.memory;
  if(actual.common.memory&&actual.common.memory->contains(base_,Ring::count))for(unsigned i=0;i<Ring::count;++i){const auto w=actual.common.memory->at(base_+i);if(!word(w))return Status::invalidInput;scratch.ring_.words[i]=w;}
  scratch.neighbors_.priorCombWrites=actual.common.priorCombWrites;
  if(actual.common.priorCombWrites)for(std::size_t i=0;i<actual.common.priorCombWrites->size();++i){const auto* e=actual.common.priorCombWrites->at(i);if(e->address>=base_&&e->address<base_+Ring::count)scratch.ring_.words[e->address-base_]=e->value;}
  scratch.neighbors_.priorEqPhaserWrites=actual.common.priorEqPhaserWrites;
  if(actual.common.priorEqPhaserWrites)for(std::size_t i=0;i<actual.common.priorEqPhaserWrites->size();++i){const auto* e=actual.common.priorEqPhaserWrites->at(i);if(e->address>=base_&&e->address<base_+Ring::count)scratch.ring_.words[e->address-base_]=e->value;}
  scratch.neighbors_.priorWrites=actual.common.priorWrites;
  if(actual.common.priorWrites)for(std::size_t i=0;i<actual.common.priorWrites->size();++i){const auto* e=actual.common.priorWrites->at(i);if(e->address>=base_&&e->address<base_+Ring::count)scratch.ring_.words[e->address-base_]=e->value;}
  if(actual.common.earlierWord)for(unsigned i=0;i<Ring::count;++i)if(const auto w=actual.common.earlierWord(actual.common.earlierOwner,base_+i)){if(!word(*w))return Status::invalidInput;scratch.ring_.words[i]=*w;}
  if(preceding)for(std::size_t i=0;i<preceding->size();++i){const auto* e=preceding->at(i);if(e->address>=base_&&e->address<base_+Ring::count)scratch.ring_.words[e->address-base_]=e->value;}
  auto context=actual;auto result=audio;auto& next=scratch.state_;
  std::array<Word,64> mono{};if(!classic_delay::preamble(next.common,context.common,result,mono))return Status::invalidInput;
  context.attemptsY46DCA=transfer((I(context.attemptsY46DCA)+1)*unit);
  std::array<Word,32> down{},left{},right{};for(unsigned i=0;i<32;++i)down[i]=transfer(rt::detail::floorShiftI64<1>((I(mono[2*i])+mono[2*i+1])*unit));
  if(!predelay(scratch.ring_,next,context.common.rampYB48,down,base_,&scratch.neighbors_,preceding,&scratch.allWrites_)||!network(scratch.ring_,next,context,resources,left,right,&scratch.allWrites_,base_))return Status::missingMemory;
  for(unsigned i=0;i<32;++i){result[0][2*i]=transfer(I(result[0][2*i])*unit+rt::detail::floorShiftI64<1>((I(left[i])+next.leftX74)*unit));result[0][2*i+1]=transfer((I(result[0][2*i+1])+left[i])*unit);result[1][2*i]=transfer(I(result[1][2*i])*unit+rt::detail::floorShiftI64<1>((I(right[i])+next.rightY74)*unit));result[1][2*i+1]=transfer((I(result[1][2*i+1])+right[i])*unit);next.leftX74=left[i];next.rightY74=right[i];}
  actual=context;audio=result;return Status::applied;
 }
 void commitMemory()noexcept{if(neighbors_.memory.contains(base_,Ring::count))for(unsigned i=0;i<Ring::count;++i)neighbors_.memory.at(base_+i)=ring_.words[i];neighbors_.commit();allWrites_.clear();}
 bool publishActualState(const State& actual)noexcept{if(!ready_||!actual.valid())return false;state_=actual;return true;}
 bool refreshOwnedMemory(const Memory& actual)noexcept{if(!actual.contains(base_,Ring::count))return false;for(unsigned i=0;i<Ring::count;++i)if(!word(actual.at(base_+i)))return false;for(unsigned i=0;i<Ring::count;++i)ring_.words[i]=actual.at(base_+i);return true;}
 const AllWrites& allWrites()const noexcept{return allWrites_;}
 const State& state()const noexcept{return state_;}const Ring& ring()const noexcept{return ring_;}unsigned base()const noexcept{return base_;}
private:
 bool ready_=false;unsigned base_=0;Ring ring_{};State state_{};NeighborWrites neighbors_{};AllWrites allWrites_{};
};
// Both large buffers are setup allocations. Retained histories and memory
// writes publish only after the caller's full MAIN/POSTMIX transaction.
class Owner final {
public:
 Owner()=default;Owner(const Owner& o){if(o.graph_){graph_=std::make_unique<Graph>(*o.graph_);scratch_=std::make_unique<Graph>(*o.graph_);}}
 Owner& operator=(const Owner& o){if(this!=&o){Owner n(o);swap(n);}return *this;}Owner(Owner&&)=default;Owner& operator=(Owner&&)=default;
 bool restore(const Ring& ring,unsigned base,const State& actual){auto g=std::make_unique<Graph>();if(!g->restore(ring,base,actual))return false;auto scratch=std::make_unique<Graph>();graph_=std::move(g);scratch_=std::move(scratch);staged_=false;return true;}
 Status stage(const Resources& resources,Context& context,Stereo& audio,const rt::FixedWriteJournal<Word,std::uint32_t,128>* preceding=nullptr)noexcept{staged_=false;if(!graph_||!scratch_)return Status::uninitialized;const auto status=graph_->process(*scratch_,resources,context,audio,preceding);staged_=status==Status::applied;return status;}
 void commit()noexcept{if(staged_){scratch_->commitMemory();graph_.swap(scratch_);staged_=false;}}
 bool publishActualState(const State& actual)noexcept{staged_=false;return graph_&&graph_->publishActualState(actual);}
 bool refreshOwnedMemory(const Memory& actual)noexcept{return !staged_&&graph_&&graph_->refreshOwnedMemory(actual);}
 const Graph* graph()const noexcept{return graph_.get();}
 const Graph* stagedGraph()const noexcept{return staged_?scratch_.get():nullptr;}
 void swap(Owner& o)noexcept{graph_.swap(o.graph_);scratch_.swap(o.scratch_);std::swap(staged_,o.staged_);}
private:std::unique_ptr<Graph> graph_,scratch_;bool staged_=false;
};
} // namespace virion::ti2::classic_reverb

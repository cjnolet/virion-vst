#pragma once
#include "ti2_canonical_primary_source.hpp"
#include "ti2_primary_control_frontend.hpp"

namespace virion::ti2::canonical_third {
using Word=primary_word::Word;using I=classic_detail::I;using Space=wave_cache::Space;
using Area=canonical_memory::Area;using Journal=program_context::Journal;using Status=canonical_primary::Status;
struct Result {bool executed=false;unsigned frames=0,crossings=0,refreshes=0;};
namespace detail {
template<class Memory>struct Loop:classic_detail::ClassicSpectralLoop<Memory>{
 using Base=classic_detail::ClassicSpectralLoop<Memory>;using Base::Base;
 using Base::a;using Base::b;using Base::x0;using Base::x1;using Base::y0;using Base::y1;using Base::r;
 using Base::X;using Base::Y;using Base::mul;using Base::e;using Base::memory;
 bool spectral=false,refresh=true;unsigned crossings=0,refreshes=0;
 static I raw(I value)noexcept{return classic_detail::s24(value>>24);}
 void install(){memory.code(spectral?0x4fa50:0x4fa2b,spectral?0x4fac0:0x4fabf);}
 void pitch(){
  using namespace classic_detail;++refreshes;
  Y(0x46a59,raw(b));r[2]=0x469da;a=(I(0x4fa0)+Y(0x46a5a)+Y(0x46a46))*Q;--r[0];
  Base::pitchLookup();b=wrap(b+mul(y1,y0));X(r[5]++,x0);Y(0xe,1);
  y1=Y(0x46a48);y0=Y(0x46a4a);x0=Y(0x46a54);Base::interpolatePitchCoefficients();
  Y(r[0]++,word(b));b=I(-0x7ff000)*Q;
 }
 void sawRefresh(){
  using namespace classic_detail;++r[1];--r[5];pitch();
  if(Y(0x46a60)<=0x100000){memory.put(Area::p,0x4fa2b,0);refresh=false;}
  ++r[5];y0=Y(r[5]++);a=I(Y(r[1]--))*Q;x1=X(r[5]);x0=Y(r[5]--);
 }
 void spectralRefresh(){
  using namespace classic_detail;pitch();memory.put(Area::p,0x4fa50,0);refresh=false;
  a=I(X(r[1]--))*Q;y1=Y(r[5]);y0=Y(r[1]++);a=wrap(a+mul(y1,y0));a>>=4;r[2]=int(raw(a))&0xffffff;
 }
 void saw(){
  using namespace classic_detail;
  x1=X(r[5]);x0=Y(r[5]++);b=I(x0)*Q;y0=Y(r[5]++);
  b=wrap(b+I(x1)*Q);a=I(Y(r[1]--))*Q;
  b=wrap(b+I(x1)*Q);x1=X(r[5]);x0=Y(r[5]--);
  if(ext(b)){++crossings;if(refresh)sawRefresh();}
  y1=raw(b);b=I(x0)*Q;b=rnd(wrap(b+mul(y1,y0)));y0=X(r[5]--);
  if(!b)a=I(y0)*Q;if(b<0)a=-a;
  a=wrap(a+I(x1)*Q);x0=X(r[1]++);Y(r[5],y1);a=wrap(a+mul(x0,y1));x1=Y(r[0]);
 }
 void spectralPhase(){
  using namespace classic_detail;
  a=I(X(r[1]--))*Q;y1=Y(r[5]);b=I(y1)*Q;y0=Y(r[1]++);
  a=wrap(a+mul(y1,y0));x1=X(r[5]);a>>=4;
  b=wrap(b+2*I(x1)*Q);r[2]=int(raw(a))&0xffffff;
  if(ext(b)){++crossings;if(refresh)spectralRefresh();}
  Y(r[5],raw(b));a=Base::logicalleft(a,1);x0=X(r[2]++);a>>=1;
  x1=classic_detail::low(a);a=I(x0)*Q;a=wrap(a-mul(x1,x0));x0=X(r[2]);a=wrap(a+mul(x1,x0));
  y0=Y(r[1]--);x0=X(r[1]++);y1=Y(r[5]);const auto sample=word(a);a=mul(x0,y1);x0=sample;
  a=wrap(a+mul(y0,x0));x1=Y(r[0]);
 }
 void render(unsigned frames,bool cold){
  using namespace classic_detail;
  r={{0xb24,0xb23,0,0,0xb1c,0xb26,0xc00,0}};
  if(cold){Y(0x46a70,0);Y(0x46a4a,Y(0x46a48));++r[0];install();pitch();--r[0];memory.put(Area::p,0x4fa2b,0);memory.put(Area::p,0x4fa50,0);refresh=false;}
  else install();
  y1=Y(r[4]--);a=I(X(r[0]))*Q;y0=Y(r[0]++);a=wrap(a+mul(y1,y0));y0=Y(r[4]++);
  x1=X(r[0]);x0=Y(r[0]--);e=ext(a);if(e)a=wrap(a+I(y0)*Q);
  for(unsigned i=0;i<frames;++i){
   X(r[0]++,word(a));a=I(x0)*Q;if(e){if(spectral)spectralPhase();else saw();}
   X(r[0]--,x1);b=I(Y(r[6]))*Q;b=wrap(b+I(x1)*Q);
   y1=X(r[0]);y0=Y(r[0]++);b=wrap(b-mul(y1,x1));Y(r[0]--,word(a));x0=word(a);
   b=wrap(b+mul(x0,y1));a=I(X(r[0]))*Q;y1=Y(r[4]--);a=wrap(a+mul(y1,y0));y0=Y(r[4]++);
   e=ext(a);if(e)a=wrap(a+I(y0)*Q);Y(r[6]++,word(b));
  }
  Y(0xb29,Y(0xb23));
 }
};
} // namespace detail
// P4F946 including its P4F92B slave entry and complete source-add vector.
// Inputs/outputs are canonical words. No firmware volatile-register output is
// claimed. Modifiers must describe the actual linear source-entry context.
template<class Read,class ReadCode>Status process(const canonical_primary::WordContext& context,
        const Read& read,const ReadCode& readCode,Journal& writes,Result& output)noexcept {
 using namespace classic_detail;auto pending=writes;
 const auto canonical=[&](Area area,unsigned at)->std::optional<Word>{return area==Area::p?readCode(at):read(area==Area::x?Space::x:Space::y,at);};
 canonical_primary::Memory<decltype(canonical)> memory{canonical,pending};
 const auto x=[&](unsigned at){return memory.readX(int(at));};const auto y=[&](unsigned at){return memory.readY(int(at));};
 const auto sx=[&](unsigned at,Word value){memory.writeX(int(at),value);};const auto sy=[&](unsigned at,Word value){memory.writeY(int(at),value);};
 const auto part=program_context::bits(x(0)),partY=program_context::bits(y(0));
 if(memory.status!=Status::applied)return memory.status;
 if(part<0x40||part>0xbffff-0x130||partY!=program_context::partY(part)||partY>0xbffff-0x130)return Status::invalidAddress;
 const auto px=[&](int offset){return x(unsigned(int(part)+offset));};const auto py=[&](int offset){return y(unsigned(int(partY)+offset));};
 const auto model=px(0x111);if(memory.status!=Status::applied)return memory.status;
 if(model){output={};return Status::applied;}
 const auto mode=px(-0xf);if(memory.status!=Status::applied)return memory.status;
 if(mode<0x10000){output={};return Status::applied;}
 const bool slave=mode==0x10000;I amplitude=slave?I(py(0))*Q:4*I(py(-0xf))*px(-1);
 if(memory.status!=Status::applied)return memory.status;if(!amplitude){output={};return Status::applied;}
 for(unsigned i=0;i<6;++i)if(context.modifiers[i]!=0xffffffu)return Status::unsupportedAddressing;
 const auto frames=program_context::bits(y(0x55fd9)),exponent=program_context::bits(y(0x55fda));
 const auto physical=program_context::bits(x(2)),expanded=program_context::bits(y(2));
 if(memory.status!=Status::applied)return memory.status;
 if(exponent<6||exponent>9||frames!=(1u<<exponent)||context.modifiers[6]!=frames-1)return Status::invalidInput;
 if(physical<0x50||physical>0x1ffff-50||expanded<0x20000||expanded>0xbffff-59)return Status::invalidAddress;
 sy(0x46a72,Word(word(amplitude)));sy(0x46a71,slave?py(1):mode==0x30000?0x7fffff:mode>0x30000?0:0x400000);
 sy(0x46a73,slave?px(-3):px(-0xe));sy(0x46a74,slave?py(-0xa):py(-0xe));
 sx(0xb23,slave?py(4):px(-0xd));sy(0xb22,slave?py(5):py(-0xd));
 for(unsigned i=0;i<6;++i){sx(0xb24+i,x(expanded+2*i));sy(0xb24+i,x(expanded+2*i+1));}
 I a=-2*I(y(0x46a74))*y(physical+0x28);const auto fine=word(a);a+=I(y(0x46a6e))*Q;
 a+=2*I(fine)*x(physical+0x28)+2*I(fine)*y(0x46a4e)+2*I(py(-6))*y(0xb)+2*I(py(-5))*y(0xd)+2*I(py(2))*y(8);
 a+=I(y(0x46a73))*0x80000+2*I(py(-3))*x(physical+0x2e)-2*I(py(-3))*0x3c0000;
 auto retained=y(0x46a4f);const auto bound=primary_control::detail::boundPitch(a,retained);sy(0x46a4f,retained);sy(0x46a56,Word(word(bound)));sy(0x46a46,Word(word(a)));
 a=I(y(0x46a71))*Q+2*I(y(0xc))*px(2);a=std::max<I>(0,a)-I(0x400000)*Q;
 const bool spectral=a<0;
 if(!spectral){
  I correction=primary_control::detail::shr(2*I(y(0xb))*px(7)-2*I(x(physical+0x29))*px(7),exponent);
  correction=word(2*I(word(primary_control::detail::shl(correction,7)))*y(physical+0x29));
  const auto amount=word(std::max<I>(0,primary_control::detail::shl(a,2)-2*I(0x400000)*Q));
  sy(0x46a46,Word(word(I(y(0x46a46))*Q-2*correction*amount)));
 }
 sy(0x46a6f,spectral?0x4fab0:0x4faab);sy(0x46a60,Word(word(a)));
 a=std::abs(std::min<I>(a,I(0x400000)*Q));const auto magnitude=word(a);
 const auto factor=word(2*I(y(0x46a72))*y(0x46a56));
 I gain=2*magnitude*factor;sx(0xb22,Word(word(-2*(-0x400000+magnitude)*factor)));
 if(!spectral)gain>>=1;sy(0x46a54,Word(word(gain+(gain>>1))));sy(0xb23,y(0xb29));
 const auto lfo=y(0xb);I sum=4*I(lfo)*px(7);I b=I(word(sum))*Q+I(py(6))*Q;
 I folded=I(y(0xd))+x(0x4815f);if(folded>0x400000)folded=-folded+0x800000;
 b+=4*I(py(8))*word(folded*Q);sy(0x46a48,Word(word(b)));sy(0x46a4a,x(0xb29));sx(0xb29,Word(word(b)));sx(physical+0x29,lfo);
 Word coefficient=Word(word(2*I(0x600000)*y(0x46a5b)));
 if(y(physical+0x2c)==-0x30000||y(physical+0x2c)==0x20000)coefficient=0x10000;sy(0xb1c,coefficient);
 if(memory.status!=Status::applied)return memory.status;
 detail::Loop<decltype(memory)> loop{memory};loop.spectral=spectral;loop.b=I(y(physical+0x2c))*Q;loop.render(frames,y(0x46a70)!=0);
 for(unsigned i=0;i<6;++i){sx(expanded+2*i,x(0xb24+i));sx(expanded+2*i+1,y(0xb24+i));}
 if(memory.status!=Status::applied)return memory.status;
 writes=pending;output={true,frames,loop.crossings,loop.refreshes};return Status::applied;
}
} // namespace virion::ti2::canonical_third

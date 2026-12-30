#pragma once
#include "ti2_primary_control_frontend.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>

namespace virion::ti2::advanced_control {
using Word=std::int32_t;using I=std::int64_t;constexpr I Q=I{1}<<24;
// Shared actual P59234 frequency /P59260 period producers. Shift registers
// use their low six bits, including out-of-range working-pitch inputs.
inline std::optional<Word> pitchFromExponential(const std::array<Word,65>& table,Word pitch,Word rate,Word unity,bool period=false)noexcept {
 if(!primary_word::word(pitch)||!primary_word::word(rate)||unity!=0x7fffff)return {};
 for(auto v:table)if(!primary_word::word(v))return {};
 const auto coefficient=period?I(-0x555555):I(0x555555);
 I b=I(period?-0x2aaaab:0x2aaaab)*Q+2*coefficient*(I(pitch)+rate);
 if(!period&&(b< -8388608*Q||b>8388607*Q+Q-1))b=I(unity)*Q;
 b=dsp_lab::runtime::detail::floorShiftI64<19>(b);
 const auto exponent=dsp_lab::runtime::detail::floorShiftI64<24>(b);
 const auto fraction=std::uint32_t(std::uint64_t(b)&0xffffffu);const unsigned index=fraction>>18;
 I a=dsp_lab::runtime::interpolateSigned24Accumulator(table[index],table[index+1],Word((fraction&0x3ffffu)<<5));
 const unsigned shift=unsigned((period?-2:15)-exponent)&63u;
 a=shift==63?(a<0?-1:0):filterFloor(a,I{1}<<shift);
 Word result=dsp_lab::runtime::floorShiftClampI64x2<24,24>({a,0})[0];if(period&&result<256)result=256;return result;
}
struct Inputs {Word controllerX1F81=0,rateX484B7=0,rateX1E70=0,unitY16=0;};
struct Result {bool first=false,second=false;Word ordinarySources=0;};
// Actual P566C6..56782 descriptor production. It uses the existing canonical
// external566B2..C5 bank (equal X/Y addresses alias), primary globals and
// physical Y23. The following P70C/P60A ordinary-source continuation is a
// separately scheduled boundary, not invoked or inferred by this producer.
inline std::optional<Result> prepare(const part_control::PartSnapshot& part,
        const source_owner::Sources& sources,part_control::PhysicalWorkingCopy& physical,
        primary_word::Globals& globals,primary_word::Cache& cache,primary_control::Scratch& scratch,const Inputs& input)noexcept {
 using namespace primary_control::detail;
 if(!part.valid()||!scratch.valid()||input.unitY16!=1)return {};
 for(auto w:cache.x)if(!primary_word::word(w))return {};
 for(auto w:cache.y)if(!primary_word::word(w))return {};
 for(auto w:{input.controllerX1F81,input.rateX484B7,input.rateX1E70,input.unitY16})if(!primary_word::word(w))return {};
 for(auto w:sources.words)if(!primary_word::word(w))return {};
 for(auto w:globals.y46A45)if(!primary_word::word(w))return {};
 if(!primary_word::word(physical.y[0x23]))return {};
 auto s=scratch;auto g=globals;auto p=physical;auto c=cache;
 const auto px=[&](int n)->I{return part.readX(n);};const auto py=[&](int n)->I{return part.readY(n);};
 const auto desc=[&](unsigned at)->Word&{return s.x566B2[at-0x566b2];};
 const auto gy=[&](unsigned at)->Word&{return g.y46A45[at-0x46a45];};
 desc(0x566c5)=0;desc(0x566b8)=w(shl(px(0)*Q,2));desc(0x566bf)=w(shl(py(0)*Q,2));
 desc(0x566c0)=Word(px(0xc));desc(0x566c1)=Word(px(0xd));
 I a=I(desc(0x566c2))*Q-px(0xa)*Q+py(-0xc)*Q;
 desc(0x566bd)=w(a);desc(0x566b6)=gy(0x46a4d)?w(a):0;
 if(gy(0x46a4d)&&px(0x127)==0x10000)a=0;
 desc(0x566c2)=w(a);
 a=shl(px(0xf)*Q,1);I b=I(-0x800000)*Q;
 if(a>0){a+=I(-0x800000)*Q;a+=I(input.unitY16)*Q;}else if(a==0)b=0;
 desc(0x566be)=w(a);desc(0x566b7)=w(b);
 desc(0x566c3)=px(9)==0x685?0x10000:0x20000;
 desc(0x566c4)=px(0x20)==0x50201?0x50201:0;
 Result result;result.first=px(0x127)!=0;result.second=py(0x127)!=0;result.ordinarySources=2;
 if(result.first){
  a=shl((I(gy(0x46a45))-0x362d0)*Q,4)-I(input.rateX484B7)*Q+I(input.rateX1E70)*Q;desc(0x566b2)=w(a);
  a=px(1)*Q+mul(px(3),input.controllerX1F81)+mul(px(2),sources.words[5]);desc(0x566b3)=w(std::max<I>(0,a));
  a=mul(sources.words[4],px(7))+mul(input.controllerX1F81,py(7))+px(6)*Q+mul(sources.words[6],px(8));desc(0x566b4)=w(a);
  desc(0x566b5)=Word(px(0x11));desc(0x566b8)=w(shl(-px(0)*Q,1));c.x[3]=0;gy(0x46a53)=0;p.y[0x23]=0;--result.ordinarySources;
 }
 if(result.second){
  a=shl((I(gy(0x46a46))-0x362d0)*Q,4)-I(input.rateX484B7)*Q+I(input.rateX1E70)*Q;desc(0x566b9)=w(a);
  a=py(1)*Q+mul(py(3),input.controllerX1F81)+mul(px(2),sources.words[5]);desc(0x566ba)=w(std::max<I>(0,a));
  a=mul(sources.words[4],px(7))+mul(input.controllerX1F81,py(7))+py(6)*Q+mul(sources.words[6],py(8));desc(0x566bb)=w(a);
  desc(0x566bc)=Word(py(0x11));desc(0x566bf)=w(shl(-py(0)*Q,1));c.x[6]=0;gy(0x46a54)=0;--result.ordinarySources;
 }
 s.y34=result.ordinarySources;globals=g;cache=c;scratch=s;physical=p;return result;
}
} // namespace virion::ti2::advanced_control

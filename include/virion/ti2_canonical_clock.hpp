#pragma once
#include "ti2_canonical_bus.hpp"
#include "ti2_canonical_registers.hpp"
#include "ti2_canonical_program_context.hpp"
#include "ti2_canonical_part_context.hpp"
#include "ti2_canonical_budget_primitives.hpp"
#include "ti2_musical_clock.hpp"
#include "ti2_fx_oscillator.hpp"
#include <dsp_lab/runtime_addressing.hpp>
#include <dsp_lab/runtime_division.hpp>

namespace virion::ti2::canonical_clock {
using Word=wave_cache::Word;using I=std::int64_t;using Space=wave_cache::Space;using Registers=canonical_registers::State;
enum class Status {applied,invalidInput,missingWord,invalidAddress,capacity,unsupportedEntry,unsupportedCall,missingStack};
struct RejectCalls {
 template<class Read,class Journal>Status operator()(unsigned,Registers&,const Read&,Journal&)const noexcept{return Status::unsupportedCall;}
};
namespace detail {
constexpr I unit=0x1000000;
inline I wrap(I a)noexcept{return fx_oscillator::wrap56(a);}
inline Word transfer(I a)noexcept{return wave_cache::transfer(a);}
inline Word raw(I word)noexcept{return Word(dsp_lab::sign_extend(std::uint64_t(word)&0xffffffu,24));}
inline Word high(I a)noexcept{return raw(I(std::uint64_t(a)>>24));}
inline I half(I a)noexcept{return dsp_lab::runtime::detail::floorShiftI64<1>(a);}
inline I shift(I a,unsigned count)noexcept{return dsp_lab::sign_extend((std::uint64_t(a)<<count)&0xffffffffffffffu,56);}
inline unsigned bits(Word word)noexcept{return unsigned(word)&0xffffffu;}
template<class Read,class Journal>struct IO {
 const Read& original;Journal& writes;Status status=Status::applied;
 std::optional<Word> read(Space space,unsigned at)noexcept {
  if(status!=Status::applied)return {};const auto mapped=canonical_bus::key(space,at);if(!mapped){status=Status::invalidAddress;return {};}
  auto value=writes.latest(*mapped);if(!value)value=original(space,at);if(!value||!wave_cache::word(*value)){status=Status::missingWord;return {};}return value;
 }
 Word get(Space space,unsigned at)noexcept{const auto value=read(space,at);return value?*value:0;}
 void put(Space space,unsigned at,Word word)noexcept {
  if(status!=Status::applied)return;const auto mapped=canonical_bus::key(space,at);if(!mapped){status=Status::invalidAddress;return;}
  if(!wave_cache::word(word)){status=Status::invalidInput;return;}if(!writes.stage(*mapped,word))status=Status::capacity;
 }
};
template<class Read,class Journal,class Calls>bool execute(unsigned,Registers&,IO<Read,Journal>&,const Calls&)noexcept;
template<class Read,class Journal,class Calls>bool external(unsigned entry,Registers& r,IO<Read,Journal>& io,const Calls& calls)noexcept {
 if(io.status!=Status::applied)return false;const auto read=[&](Space s,unsigned at){return io.read(s,at);};
 const auto result=calls(entry,r,read,io.writes);if(result!=Status::applied)io.status=result;return io.status==Status::applied;
}
// Actual P523B9, including the DSP's non-power-of-two modulo27F queue and
// the explicit X peripheral read/modify/write. No host delivery occurs here.
template<class Read,class Journal>bool transmit(Registers& r,IO<Read,Journal>& io)noexcept {
 r.r[0]=bits(io.get(Space::x,0x29));r.m[0]=0x27f;
 io.put(Space::x,r.r[0],r.y0);const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[0],1,r.m[0],dsp_lab::runtime::AddressDirection::add);
 if(!next){io.status=Status::invalidAddress;return false;}r.r[0]=*next;io.put(Space::x,0x29,raw(r.r[0]));r.m[0]=r.m[1];
 const auto control=io.get(Space::x,0xffffc2);io.put(Space::x,0xffffc2,raw(bits(control)|2u));return io.status==Status::applied;
}
// P5319C+P53141 retain the existing qualified musical-clock arithmetic, while
// this adapter publishes literal stores and the actual returned data registers.
template<class Read,class Journal>bool producer(Registers& r,IO<Read,Journal>& io)noexcept {
 namespace mc=virion::ti2_control_smooth;
 const Word hi=io.get(Space::y,0x53eb7),lo=io.get(Space::y,0x53eb8),rate=io.get(Space::y,0x53ec0),scale=io.get(Space::y,0x5586b),unitWord=io.get(Space::y,0x16),history=io.get(Space::y,0x48574);
 const Word phase=io.get(Space::x,0xb57),reset=io.get(Space::y,0xb57),transport=io.get(Space::x,0x53eba);
 mc::MusicalProducerState state{history,phase,reset,0,0}; // Last two fields are unused scratch, never implicit RAM defaults.
 const auto output=mc::produceMusicalClock(state,{hi,bits(lo),rate,scale,unitWord,transport});if(!output){io.status=Status::invalidInput;return false;}
 io.put(Space::y,0x48574,state.pulseHistory);io.put(Space::x,0xb54,output->pulse);r.x0=unitWord;r.y0=rate;
 r.a=I(transport)*unit;r.b=I(phase+I(reset))*unit;
 if(I(phase)+reset==0&&transport==0)return io.status==Status::applied;
 r.x0=-0x10000;r.a=I(phase)*unit;r.b=I(transport<0?-0x10000:reset)*unit;
 io.put(Space::y,0xb57,transport<0?-0x10000:reset);if(transport<0)return io.status==Status::applied;
 Word beforeAlignPhase=phase,beforeAlignReset=reset;
 if(reset>0)beforeAlignPhase=beforeAlignReset=0;
 if(beforeAlignReset==-0x10000)beforeAlignReset=-0x20000;
 r.x0=-0x20000;r.a=I(beforeAlignPhase)*unit;r.b=I(beforeAlignReset)*unit;
 io.put(Space::x,0xb57,beforeAlignPhase);io.put(Space::y,0xb57,beforeAlignReset);
 if(!beforeAlignReset)return io.status==Status::applied;
 const I advanced=I(hi)*unit+bits(lo)+dsp_lab::runtime::detail::floorShiftI64<7>(2*I(rate)*scale);
 const Word advancedWord=transfer(advanced);const I product=2*I(0xaaaab)*advancedWord;const unsigned fraction=unsigned(std::uint64_t(product)&0xffffffu);
 r.x0=12;r.x1=7;r.y1=raw(fraction);r.a=24*I(fraction);r.b=I(state.secondaryReset)*unit;
 io.put(Space::x,0xb57,state.secondaryPhase);io.put(Space::y,0xb57,state.secondaryReset);io.put(Space::y,0x48573,state.subdivision);return io.status==Status::applied;
}
template<class Read,class Journal,class Calls>bool execute(unsigned entry,Registers& r,IO<Read,Journal>& io,const Calls& calls)noexcept {
 if(io.status!=Status::applied)return false;
 const auto call=[&](unsigned target){return canonical_clock::detail::execute(target,r,io,calls);};
 const auto indexed=[&](unsigned index,Word offset){const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],offset,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!at){io.status=Status::invalidAddress;return 0u;}return *at;};
 switch(entry){
 case 0x101:case 0x50eeb:case 0x54ba5:return io.status==Status::applied;
 case 0x1a8:{const auto read=[&](Space space,unsigned at){return io.read(space,at);};const auto result=canonical_budget::process(canonical_budget::Entry::interpolate1A8,r,read,io.writes);if(result!=canonical_budget::Status::applied){io.status=result==canonical_budget::Status::missingWord?Status::missingWord:result==canonical_budget::Status::capacity?Status::capacity:Status::invalidAddress;return false;}return io.status==Status::applied;}
 case 0x1bd:{r.x0=0x7e0000;const bool nonnegative=r.a>=I(r.x0)*unit;r.a=wrap(r.a-I(r.x0)*unit);if(nonnegative)r.a=shift(r.a,1);r.a=wrap(r.a+I(r.x0)*unit);return io.status==Status::applied;}
 case 0x1b4:if(!call(0x1bd))return false;r.x0=0x400000;r.a=shift(wrap(r.a-I(r.x0)*unit),1);return io.status==Status::applied;
 case 0x1b9:r.y0=transfer(r.a);r.a=wrap(r.a+I(r.y0)*131072+I(r.y0)*1024);return io.status==Status::applied;
 case 0x238:{if(!call(0x1b9))return false;r.y0=transfer(r.a);r.a=wrap(I(0x46d05)*unit+64*I(r.y0));if(!call(0x1a8))return false;r.b=I(transfer(r.a))*unit;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(I(r.y0)*unit);r.b=half(r.b);r.a=wrap(r.a+r.b);r.b=half(r.b);r.a=wrap(r.a+r.b);return io.status==Status::applied;}
 case 0x1c2:case 0x1c7:case 0x1cc:case 0x1d1:{if(!call(0x1bd))return false;r.y0=transfer(r.a);const unsigned base=entry==0x1c2?0x4847d:entry==0x1c7?0x48486:entry==0x1cc?0x48481:0x4848a;r.a=wrap(I(base)*unit+I(r.y0)*(entry==0x1c2||entry==0x1c7?16:8));return call(0x1a8);}

 case 0x1d6:case 0x24c:case 0x257:{const auto read=[&](Space space,unsigned at){return io.read(space,at);};const auto result=canonical_part_context::process(static_cast<canonical_part_context::Entry>(entry),r,read,io.writes);if(result!=canonical_part_context::Status::applied){io.status=result==canonical_part_context::Status::missingWord?Status::missingWord:result==canonical_part_context::Status::capacity?Status::capacity:Status::invalidAddress;return false;}return io.status==Status::applied;}
 case 0x113:case 0x5430b:{
  const auto read=[&](Space space,unsigned at){return io.read(space,at);};const auto result=canonical_program_context::process(entry==0x113?canonical_program_context::Entry::select113:canonical_program_context::Entry::load5430B,r,read,io.writes);
  if(result!=canonical_program_context::Status::applied){io.status=result==canonical_program_context::Status::missingWord?Status::missingWord:result==canonical_program_context::Status::capacity?Status::capacity:Status::invalidAddress;return false;}return io.status==Status::applied;
 }
 case 0x523b9:return transmit(r,io);
 case 0x53105:{if(!call(0x53ed0)||!call(0x5311c)||!producer(r,io))return false;for(unsigned target:{0x531bbu,0x5317bu,0x53111u})if(!call(target))return false;return true;}
 case 0x53f50:r.a=wrap(I(0x53f7f)*unit+2*I(r.y0));if(!call(0x1a8))return false;r.y0=transfer(r.a);r.a=I(io.get(Space::y,0x53eba))*unit;io.put(Space::y,0x53f81,r.y0);if(r.a){r.b=I(io.get(Space::y,0x53ebb))*unit;if(r.b<I(0x158)*unit)return io.status==Status::applied;r.x0=0;io.put(Space::y,0x53eba,r.x0);}[[fallthrough]];
 case 0x53f62:{r.y1=io.get(Space::y,0x44);r.a=shift(wrap(2*I(r.y1)*r.y0),7);r.x0=io.get(Space::y,0x53f82);r.y0=transfer(r.a);r.x1=0x400000;r.b=wrap(2*I(r.y0)*r.x0);io.put(Space::y,0x53f82,r.x1);r.b=shift(r.b,1);r.y0=transfer(r.b);r.a=shift(I(io.get(Space::y,0x16))*unit,15);const auto division=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffu,false,false,false},r.y0,24);if(!division){io.status=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(division->accumulator,56);for(unsigned at:{0x53ebfu,0x53ec1u,0x53ec3u})io.put(Space::y,at,r.y0);io.put(Space::y,0x53ebd,raw(r.a));io.put(Space::y,0x53ec4,raw(r.a));return io.status==Status::applied;}
 case 0x54a19:{r.a=I(0x400000)*unit;r.x0=io.get(Space::x,0x548d2);r.a=wrap(r.a-I(r.x0)*unit);r.x0=io.get(Space::x,0x1f55);r.a=wrap(r.a-I(r.x0)*unit);r.x0=io.get(Space::x,0x1f57);r.a=wrap(r.a-I(r.x0)*unit);r.y1=io.get(Space::x,0x1f5b);r.a=shift(dsp_lab::runtime::detail::floorShiftI64<7>(r.a),3);
  const auto division=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffu,false,false,false},r.y1,24);if(!division){io.status=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(division->accumulator,56);io.put(Space::x,0x1f41,raw(r.a));return io.status==Status::applied;}
 case 0x53111:{r.a=I(io.get(Space::y,0x4a))*unit;r.b=I(io.get(Space::y,0x4b))*unit;r.a=wrap(r.a+r.b);r.b=wrap(r.a+half(r.b));io.put(Space::y,0x4a,high(r.a));io.put(Space::y,0x4b,high(r.b));return io.status==Status::applied;}
 case 0x5311c:{r.a=I(io.get(Space::y,0x53eb7))*unit+bits(io.get(Space::y,0x53eb8));io.put(Space::x,0xb56,transfer(r.a));io.put(Space::y,0xb56,raw(r.a));
  r.a=shift(dsp_lab::runtime::detail::floorShiftI64<7>(I(io.get(Space::y,0x53ec0))*unit),8);r.y0=transfer(r.a);io.put(Space::y,0xb54,r.y0);
  r.a=shift(dsp_lab::runtime::detail::floorShiftI64<7>(I(io.get(Space::y,0x53ec1))*unit),8);r.y0=transfer(r.a);io.put(Space::x,0xb58,r.y0);r.x0=io.get(Space::y,0x53eba);io.put(Space::x,0x46d94,r.x0);return call(0x50eeb);}
 case 0x53ed0:{namespace mc=virion::ti2_control_smooth;
  const Word hi=io.get(Space::y,0x53eb7),lo=io.get(Space::y,0x53eb8),targetHi=io.get(Space::y,0x53eb5),targetLo=io.get(Space::y,0x53eb6);r.y1=io.get(Space::y,0x53ebf);
  mc::MusicalPhaseState phase{I(hi)*unit+bits(lo),I(targetHi)*unit+bits(targetLo),r.y1,0};if(!mc::advanceMusicalPhase(phase)){io.status=Status::invalidInput;return false;}
  io.put(Space::y,0x53ec0,phase.rateWord);io.put(Space::y,0x53eb7,high(phase.tracked));io.put(Space::y,0x53eb8,raw(phase.tracked));io.put(Space::y,0x53eb5,high(phase.target));io.put(Space::y,0x53eb6,raw(phase.target));
  r.b=dsp_lab::runtime::detail::floorShiftI64<24>(I(r.y1)*unit);r.x0=0x10000;r.a=wrap(I(io.get(Space::y,0x53ebb))*unit+unit);r.r[5]=bits(io.get(Space::y,0x53ecc));if(r.a>I(r.x0)*unit)r.a=I(r.x0)*unit;io.put(Space::y,0x53ebb,transfer(r.a));return r.r[5]==0x101||r.r[5]==0x53f00||r.r[5]==0x53f1a?call(r.r[5]):external(r.r[5],r,io,calls);}
 case 0x53f00:{r.x0=0x53f1a;io.put(Space::y,0x53ecc,r.x0);r.a=I(io.get(Space::y,0x53ec1))*unit;r.x1=io.get(Space::y,0x53ebf);r.a=wrap(r.a-I(r.x1)*unit);r.x0=0x20000;
  if(std::abs(r.a)<I(r.x0)*unit)return call(0x53f1a);
  r.a=0;r.x0=io.get(Space::y,0x53ebf);io.put(Space::y,0x53ec1,r.x0);io.put(Space::y,0x53ec2,0);io.put(Space::y,0x53ec3,r.x0);r.x0=io.get(Space::y,0x53ebd);io.put(Space::y,0x53ec4,r.x0);io.put(Space::y,0x46d93,r.x0);return io.status==Status::applied;}
 case 0x53f1a:{r.y0=0x8000;r.x0=io.get(Space::y,0x53ec3);r.b=I(r.x0)*unit-2*I(r.y0)*r.x0;r.x0=io.get(Space::y,0x53ebf);r.b=wrap(r.b+2*I(r.y0)*r.x0);r.x0=io.get(Space::y,0x53ec1);r.a=I(r.x0)*unit+bits(io.get(Space::y,0x53ec2));r.a=wrap(r.a-2*I(r.y0)*r.x0);r.x0=transfer(r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);io.put(Space::y,0x53ec3,transfer(r.b));io.put(Space::y,0x53ec1,transfer(r.a));io.put(Space::y,0x53ec2,raw(r.a));r.y0=transfer(r.a);r.a=shift(I(io.get(Space::y,0x16))*unit,15);
  const auto division=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffu,false,false,false},r.y0,24);if(!division){io.status=Status::invalidInput;return false;}r.a=dsp_lab::sign_extend(division->accumulator,56);io.put(Space::y,0x53ec4,raw(r.a));return io.status==Status::applied;}
 case 0x531bb:{r.y1=io.get(Space::y,0x53eb7);r.y0=io.get(Space::y,0x53eb8);r.x1=0x55555;r.x0=0x555555;r.a=2*I(r.x0)*bits(r.y0);r.a=dsp_lab::runtime::detail::floorShiftI64<24>(r.a)+2*I(r.x1)*bits(r.y0);r.a=wrap(r.a+2*I(r.y1)*r.x0);r.a=dsp_lab::runtime::detail::floorShiftI64<24>(r.a)+2*I(r.x1)*r.y1;r.a=half(dsp_lab::sign_extend((std::uint64_t(r.a)&0xff000000ffffffu)|(((std::uint64_t(r.a)&0x00ffffff000000u)<<1)&0x00ffffff000000u),56));r.b=I(0x140000)*unit;r.x0=0xc0000;if(bits(high(r.a))&3u)r.b=I(r.x0)*unit;r.a=I(raw(r.a))*unit;if(r.a<r.b)r.a=r.b;else r.a=0;
  r.b=I(io.get(Space::x,0x48572))*unit;const I next=r.a;io.put(Space::x,0x48572,transfer(r.a));if(next==r.b)return io.status==Status::applied;
  r.a=next<r.b?0:I(0x10000)*unit;r.y0=-0xb0000;r.y1=transfer(r.a);if(!call(0x523b9))return false;r.y0=r.y1;if(!call(0x523b9))return false;r.a=I(r.y1)*unit;r.y0=io.get(Space::y,0x56188);if(r.a&&!call(0x56189))return false;return call(0x523b9);}
 case 0x56189:{r.r[1]=bits(io.get(Space::y,0x48468));if(!call(0x24c))return false;
  r.a=I(r.r[1])*unit;if(!r.a)return io.status==Status::applied;r.a=I(io.get(Space::x,indexed(1,3)))*unit;r.x0=0x60000;if(r.a>=I(r.x0)*unit&&(!call(0x5430b)||!call(0x54a19)))return false;
  r.x0=io.get(Space::x,indexed(1,9));io.put(Space::x,0x56187,r.x0);r.b=I(r.x0)*unit;r.a=0;
  for(const auto& pair:std::array<std::array<Word,2>,4>{{{{0x1c0000,0x10000}},{{0x170000,0x20000}},{{0x120000,0x30000}},{{0xe0000,0x40000}}}}){r.x1=pair[0];r.x0=pair[1];if(r.b<I(r.x1)*unit)r.a=I(r.x0)*unit;}
  r.y0=transfer(r.a);io.put(Space::x,0x56188,r.y0);return io.status==Status::applied;}
 case 0x5317b:{r.a=I(io.get(Space::y,0x53eb2))*unit;if(r.a!=I(0x20000)*unit)return io.status==Status::applied;r.a=I(io.get(Space::x,0xb54))*unit;if(!r.a)return io.status==Status::applied;r.a=shift(bits(io.get(Space::y,0xb56)),1);r.a=wrap(r.a-I(bits(raw(r.a))));if(r.a)return io.status==Status::applied;
  r.a=wrap(shift(I(io.get(Space::x,0x480c9))*unit,4)+I(0xf0000)*unit);r.y0=transfer(r.a);if(!call(0x523b9))return false;r.y0=-0x80000;if(!call(0x523b9))return false;r.y0=0;return call(0x523b9)&&call(0x523b9);}
 default:return external(entry,r,io,calls);
 }
}
} // namespace detail
// Exact declared call bodies, canonical RAM/I/O reads, staged writes and actual
// register carrier. Unknown nested callbacks are rejected atomically unless a
// concrete caller supplies their real implementation. Flags/stack are absent
// from the shared carrier and are not promised by this API.
template<class Read,class WriteJournal,class Calls=RejectCalls>Status process(unsigned entry,Registers& registers,const Read& read,WriteJournal& writes,const Calls& calls={})noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::IO<Read,WriteJournal> io{read,pending};if(!detail::execute(entry,next,io,calls)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;
 registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_clock

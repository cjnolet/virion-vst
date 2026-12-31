#pragma once
#include "ti2_wavetable_word_source.hpp"
#include "ti2_wave_cache_producer.hpp"

namespace virion::ti2::canonical_wave {
namespace c=wave_cache;namespace w=wavetable_word;namespace rt=dsp_lab::runtime;
using Word=c::Word;using I=c::I;using Space=c::Space;
using Journal=rt::IndexedWriteJournal<Word,unsigned,8192>;
enum class Status {applied,invalidInput,missingWord,capacity};
// Caller owns both canonical banks and journal storage. Failed operations never
// change the supplied journal; successful stores are published by its owner.
// External RAM aliases X/Y; on-chip banks remain independent.
template<class Read> struct Access {
 const Read& original;Journal& writes;Status status=Status::applied;
 std::optional<Word> read(Space space,unsigned at)noexcept {
  if(at>0xbffff){status=Status::invalidInput;return {};}
  if(auto value=writes.latest(c::key(space,at)))return value;
  const auto value=original(space,at);if(!value||!c::word(*value)){status=Status::missingWord;return {};}return value;
 }
 bool put(Space space,unsigned at,Word value)noexcept {
  if(!c::word(value)||!read(space,at))return false;
  if(!writes.stage(c::key(space,at),value)){status=Status::capacity;return false;}return true;
 }
};
struct Selection {unsigned definition=0;w::Controls controls;};
// Actual P590D3 metadata visit, following the authentic P5FC06 pointer lookup.
// A newly allocated, partially produced table is read immediately. There is no
// extra readiness bit. Pending5FB90 and static5FB87 are never interchanged.
template<class Read> Status select(const Read& read,Journal& writes,Word source,Word position,Word increment,Word sharp,Selection& output)noexcept {
 auto pending=writes;Access<Read> a{read,pending};
 const auto canonical=[&](Space s,unsigned at)noexcept{return a.read(s,at);};
 c::Writes lookupWrites;c::Lookup lookup;
 if(c::lookup(source,canonical,lookupWrites,lookup)!=c::Status::applied)return a.status==Status::applied?Status::invalidInput:a.status;
 for(std::size_t i=0;i<lookupWrites.size();++i){const auto& e=*lookupWrites.at(i);if(!pending.stage(e.address,e.value))return Status::capacity;}
 const auto gate=a.read(Space::y,0x545fd),flags=a.read(Space::x,lookup.definition),rate=a.read(Space::y,0x59219),unity=a.read(Space::y,0x17);
 if(!gate||!flags||!rate||!unity)return a.status;
 if(!a.put(Space::x,lookup.definition,Word(dsp_lab::sign_extend((unsigned(*flags)|unsigned(!*gate))&0xffffffu,24))))return a.status;
 const auto frames=a.read(Space::x,lookup.definition+2),resample=a.read(Space::x,lookup.definition+3),stride=a.read(Space::x,lookup.definition+4);
 if(!frames||!resample||!stride)return a.status;
 if(*frames<0||*frames>255||*stride<0)return Status::invalidInput;
 const auto frequency=w::transfer(w::wrap(256*I(*rate)*increment));
 unsigned band=0;Word ceiling=0;bool found=false;
 for(unsigned i=0;i<10;++i){const auto value=a.read(Space::x,lookup.definition+8+4*i);if(!value)return a.status;if(frequency<=*value){band=lookup.definition+5+4*i;ceiling=*value;found=true;break;}}
 if(!found)return Status::invalidInput;
 const auto center=a.read(Space::x,band),scale=a.read(Space::x,band+1),bandResample=a.read(Space::x,band+2);if(!center||!scale||!bandResample)return a.status;
 if(*center<0||*scale<0||*scale>4096)return Status::invalidInput;
 struct Wave {unsigned frames=0,stride=0;bool resample=false;std::array<WaveBand,1> bands;};
 Wave wave{unsigned(*frames)+1,unsigned(*stride),*resample!=0,{{{ceiling,*scale,unsigned(*center),*bandResample!=0}}}};
 const auto controls=w::select(wave,increment,position,sharp,*rate,*unity);if(!controls)return Status::invalidInput;
 if(!a.put(Space::y,0x34,controls->scale)||!a.put(Space::y,0x35,Word(controls->center))||!a.put(Space::y,0x37,controls->blend)||!a.put(Space::y,0x38,controls->ratio)||!a.put(Space::y,0x39,controls->stride))return a.status;
 writes=pending;output={lookup.definition,*controls};return Status::applied;
}
// P59121 arithmetic on absolute canonical sample addresses, including scale0.
// No WaveLibrary or decoded copy is constructed. Both interpolation words are
// required even when their weight is zero.
template<class Read> std::optional<Word> sample(Access<Read>& a,Word phase,const w::Controls& controls)noexcept {
 if(!w::word(phase)||controls.scale<0||controls.scale>4096||controls.blend<0||!w::word(controls.blend)||!w::word(controls.ratio)||controls.stride<0)return {};
 const auto coordinate=I(controls.center)*w::unit+2*I(phase)*controls.scale;
 const auto index=rt::detail::floorShiftI64<24>(coordinate);
 if(index<0||index>=0xbffff)return {};
 const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 const auto first=a.read(Space::x,unsigned(index)),second=a.read(Space::x,unsigned(index)+1);if(!first||!second)return {};
 if(!controls.blend&&controls.ratio==0x8000)return w::transfer(rt::interpolateSigned24Accumulator(*first,*second,fraction));
 const auto shaped=w::transfer(w::wrap(512*I(controls.ratio)*fraction));
 const auto interpolate=[&](Word x,Word y){return rt::roundShiftEvenClampI64x2<24,24,rt::IntegerTransferBackend::portable>({rt::interpolateSigned24Accumulator(x,y,shaped),0})[0];};
 const auto value=interpolate(*first,*second);if(!controls.blend)return value;
 if(std::uint64_t(index)+unsigned(controls.stride)+1>0xbffff)return {};
 const auto third=a.read(Space::x,unsigned(index)+unsigned(controls.stride)),fourth=a.read(Space::x,unsigned(index)+unsigned(controls.stride)+1);if(!third||!fourth)return {};
 return rt::roundShiftEvenClampI64x2<24,24,rt::IntegerTransferBackend::portable>({2*(I(value)*(I(0x7fffff)-controls.blend)+I(interpolate(*third,*fourth))*controls.blend),0})[0];
}
// Compiler-produced temporary vectors live in low X; decoded samples live in
// external RAM. This contract prevents audio writes from changing the cache
// while still permitting compiler liveness to reuse a phase/output vector.
template<class Read> Status render(const Read& read,Journal& writes,unsigned phaseBase,unsigned outputBase)noexcept {
 auto pending=writes;Access<Read> a{read,pending};
 std::array<Word,5> values{};for(unsigned i=0;i<5;++i){const auto v=a.read(Space::y,0x34+i);if(!v)return a.status;values[i]=*v;}
 const auto stride=a.read(Space::y,0x39),frames=a.read(Space::y,0x22),half=a.read(Space::y,0x25),halfMinus=a.read(Space::y,0x26),offset=a.read(Space::y,0x27),unity=a.read(Space::y,0x17);
 if(!stride||!frames||!half||!halfMinus||!offset||!unity)return a.status;
 if(*frames<2||*frames>512||(unsigned(*frames)&(unsigned(*frames)-1))||*half!=*frames/2||*halfMinus!=*half-1||*offset<0||*unity!=0x7fffff)return Status::invalidInput;
 w::Controls controls{values[0],values[3],values[4],*stride,unsigned(values[1])};
 if(controls.center<0x20000||phaseBase+unsigned(*offset)+unsigned(*frames)+2>=0x20000||outputBase+unsigned(*offset)+unsigned(*frames)>=0x20000)return Status::invalidInput;
 const unsigned count=unsigned(*frames),first=phaseBase+unsigned(*offset),out=outputBase+unsigned(*offset);
 std::array<Word,515> phases{};unsigned loaded=0;
 const auto prefetch=[&](unsigned through){while(loaded<=through){const auto v=a.read(Space::x,first+loaded);if(!v)return false;phases[loaded++]=*v;}return true;};
 if(controls.blend){if(!a.read(Space::x,phaseBase)||!a.put(Space::y,0x36,*unity-controls.blend)||!prefetch(2))return a.status;}
 else if(!prefetch(controls.ratio==0x8000?2u:1u))return a.status;
 for(unsigned i=0;i<count;++i){
  if(!controls.blend&&controls.ratio==0x8000){if(!prefetch(std::min(i+3,count)))return a.status;}
  else if(!controls.blend&&(i&1u)&& !prefetch(std::min(i+2,count)))return a.status;
  const auto value=sample(a,phases[i],controls);if(!value)return a.status==Status::applied?Status::invalidInput:a.status;
  if(!a.put(Space::x,out+i,*value))return a.status;
  if(controls.blend){if(!prefetch(i+3))return a.status;}
  else if(controls.ratio!=0x8000&&!prefetch(std::min(i+2,count)))return a.status;
 }
 if(controls.blend){for(unsigned i=0;i<2;++i){const auto coordinate=I(controls.center)*w::unit+2*I(phases[count+i])*controls.scale;const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);if(!a.put(Space::y,0x3a+i,w::transfer(w::wrap(512*I(controls.ratio)*fraction))))return a.status;}}
 else if(controls.ratio==0x8000){for(unsigned i=0;i<2;++i){const auto coordinate=I(controls.center)*w::unit+2*I(phases[i?count-1:count])*controls.scale;const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);if(!a.put(Space::x,0x0e + i,phaseWord(coordinate))||!a.put(Space::y,0x0e + i,fraction))return a.status;}}
 writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_wave

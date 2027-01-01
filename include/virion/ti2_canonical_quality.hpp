#pragma once
#include "ti2_canonical_activation.hpp"
#include "ti2_canonical_budget_primitives.hpp"
#include "ti2_quality_owner.hpp"

namespace virion::ti2::canonical_quality {
using Registers=canonical_registers::State;using Word=wave_cache::Word;
using I=wave_cache::I;using Space=wave_cache::Space;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedEntry,unsupportedHandler};
struct Result {Status status=Status::applied;unsigned missingEntry=0;explicit operator bool()const noexcept{return status==Status::applied;}};
inline constexpr std::array<unsigned,3> oscillatorCodeCells{{0x4a3,0x4a9,0x4aa}};
inline constexpr std::array<std::array<unsigned,3>,2> oscillatorCodeTemplates{{
 {{0x4f925,0x4f927,0x4f928}},{{0x4f926,0x4f929,0x4f92a}}
}};

// Identify the actual original ordinary/alternate source path after any
// queued P stores. Neither the host nor the requested quality sets this
// answer. A mixed or unrecognized code epoch must be repaired by its owner.
template<class Code,class Original,class Writes>
Status readOscillatorCode(const Code& code,const Original& original,const Writes& writes,
                         quality_owner::OscillatorCode& result)noexcept {
 std::array<bool,2> match{{true,true}};
 for(unsigned i=0;i<oscillatorCodeCells.size();++i){
  const auto at=oscillatorCodeCells[i];
  const auto pending=writes.latest((2u<<24)|at);
  const auto actual=pending?pending:code(at);
  if(!actual)return Status::missingWord;
  if(!wave_cache::word(*actual))return Status::invalidInput;
  for(unsigned mode=0;mode<match.size();++mode){
   const auto expected=original(oscillatorCodeTemplates[mode][i]);
   if(!expected)return Status::missingWord;
   if(!wave_cache::word(*expected))return Status::invalidInput;
   match[mode]=match[mode]&&*actual==*expected;
  }
 }
 if(match[0]==match[1])return Status::unsupportedEntry;
 result=match[0]?quality_owner::OscillatorCode::ordinary:quality_owner::OscillatorCode::alternate;
 return Status::applied;
}
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;using Base::r;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::bits;using Base::stored;using Base::step;using Base::at;using Base::wrap;
 Result issue;
 Machine(const Read& read,Writes& writes,Registers& registers)noexcept:Base{read,writes,registers}{}
 Result result()const noexcept {
  using S=linked_shrink::Status;
  if(this->status==S::applied)return issue;
  return {this->status==S::missingWord?Status::missingWord:this->status==S::capacity?Status::capacity:this->status==S::invalidAddress?Status::invalidAddress:this->status==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput,0};
 }
 bool good()const noexcept{return bool(result());}
 static I rounded(I value)noexcept{return I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,24>({value,0})[0])*q;}
 static I left(I value,unsigned count)noexcept{return wrap(I(std::uint64_t(value)<<(count&63u)));}
 Word take(unsigned index)noexcept{const auto value=get(r.r[index]);step(index,1);return value;}
 void code(unsigned address,Word value)noexcept {
  if(good()&&!this->writes.stage((2u<<24)|address,value))this->status=linked_shrink::Status::capacity;
 }
 void physical()noexcept {
  r.a=I(y(0x545fd))*q;if(!good()||r.a)return;
  r.r[0]=0x50;r.n[0]=0x32;r.a=I(get(0x49236))*q;
  if(!good())return;
  const auto count=wave_cache::transfer(r.a);if(count<0||count>55){this->status=linked_shrink::Status::invalidInput;return;}
  for(unsigned i=0;i<unsigned(count)&&good();++i){
   r.x0=get(at(0,0x26));r.x0=stored(bits(r.x0)|0x400000u);put(at(0,0x26),r.x0);
   r.x0=get(at(0,0x18));put(at(0,0x15),r.x0);sy(at(0,0x15),r.x0);put(at(0,0x16),r.x0);sy(at(0,0x16),r.x0);put(at(0,0x23),r.x0);step(0,0x32);
  }
 }
 void oscillatorMode(bool alternate)noexcept {
  r.x0=alternate?64:1;sy(0x46a5d,r.x0);r.x0=alternate?2:64;sy(0x46a5c,r.x0);r.x0=alternate?0xc000:0;sy(0x46a5e,r.x0);
  // These external P source words alias canonical X RAM. They are supplied
  // by the actual code/resource epoch, never embedded or executed here.
  const auto& from=oscillatorCodeTemplates[unsigned(alternate)];
  for(unsigned i=0;i<from.size()&&good();++i){r.x0=get(from[i]);code(oscillatorCodeCells[i],r.x0);}
 }
 void oscillatorFirst()noexcept {
  const bool alternate=r.a!=0;r.x0=64;
  if(!alternate)r.x0=1;
  r.a=I(y(0x46a5d))*q;if(!good())return;
  if(alternate?r.a>=I(r.x0)*q:r.a==I(r.x0)*q)return;
  oscillatorMode(alternate);if(good())physical();
 }
 void oscillatorSecond()noexcept {
  r.x0=wave_cache::transfer(r.a);r.a=I(0x469ca)*q;r.a=wrap(r.a+512*I(r.x0));r.r[2]=bits(wave_cache::transfer(r.a));
  r.a=I(y(0x46a5a))*q;r.y1=y(r.r[2]);step(2,1);r.y0=y(r.r[2]);
  if(!good()||r.a==I(r.y1)*q)return;
  sy(0x46a5a,r.y1);sy(0x46a5b,r.y0);physical();
 }
 void quality()noexcept {
  r.b=0;r.x0=0x10000;r.y0=0x10000;if(r.a<I(r.x0)*q)r.b=I(r.y0)*q;sy(0x34,wave_cache::transfer(r.b));
  r.b=0;r.x0=0x20000;r.y0=0x10000;if(r.a>=I(r.x0)*q)r.b=I(r.y0)*q;
  r.y0=wave_cache::transfer(r.b);r.a=I(r.y0)*q;put(0x4816d,r.y0);oscillatorFirst();if(!good())return;
  r.y0=y(0x34);r.a=I(r.y0)*q;put(0x4816f,r.y0);oscillatorSecond();
 }
 void graphSpan(bool fast)noexcept {
  if(!fast){r.b=I(get(0x54ab5))*q;r.x0=get(0x5412e);put(0x54ab5,r.x0);if(!r.b)fast=true;else{r.b=I(get(0x545fd))*q;if(r.b)fast=true;}}
  r.x0=wave_cache::transfer(r.a);r.y0=4;r.a=rounded(wrap(I(r.y0)*q-2*I(r.y0)*r.x0));r.y0=1;r.a=wrap(r.a-I(r.y0)*q);r.y1=6;if(r.a<0)r.a=0;r.y0=y(0x2b);
  if(fast){
   put(0x54ab3,wave_cache::transfer(r.a));r.a=wrap(r.a+I(r.y1)*q);r.b=I(y(0x16))*q;r.x0=wave_cache::transfer(r.a);sy(0x2b,r.x0);r.b=left(r.b,bits(r.x0));sy(0x2a,wave_cache::transfer(r.b));return;
  }
  r.x1=wave_cache::transfer(r.a);r.a=wrap(r.a+I(r.y1)*q);put(0x54ab4,r.x1);
  if(r.a>I(r.y0)*q){requestGrowth();return;}if(r.a==I(r.y0)*q)return;
  r.b=I(y(0x16))*q;r.x0=wave_cache::transfer(r.a);sy(0x2b,r.x0);r.b=left(r.b,bits(r.x0));r.a=0;put(0x54ab3,r.x1);sy(0x2a,wave_cache::transfer(r.b));put(0x54143,0);put(0x54144,0);
 }
 void requestGrowth()noexcept {r.b=I(get(0x54144))*q;r.x0=-0x10000;if(!r.b)put(0x54144,r.x0);}
 void finish()noexcept {
  r.a=I(get(0x54144))*q;if(!r.a||!good())return;
  if(r.a>0){
   r.a=wrap(r.a-q);put(0x54144,wave_cache::transfer(r.a));if(r.a)return;
   r.a=I(get(0x54ab3))*q;r.x0=get(0x54ab4);r.b=I(get(0x54143))*q;const bool enough=r.a>=I(r.x0)*q;if(enough)r.b=0;put(0x54143,wave_cache::transfer(r.b));if(enough)return;
  }
  r.b=I(get(0x548d8))*q;if(!good()||r.b)return;
  r.x0=y(0x16);r.a=I(get(0x54ab3))*q;r.a=wrap(r.a+I(r.x0)*q);r.b=I(y(0x2b))*q;r.b=wrap(r.b+I(r.x0)*q);put(0x54143,r.x0);put(0x54ab3,wave_cache::transfer(r.a));
  r.a=left(I(y(0x2a))*q,1);sy(0x2b,wave_cache::transfer(r.b));sy(0x2a,wave_cache::transfer(r.a));r.a=dsp_lab::runtime::detail::floorShiftI64<1>(r.a);r.a=dsp_lab::runtime::detail::floorShiftI64<6>(r.a);put(0x54144,wave_cache::transfer(r.a));
 }
 void target()noexcept {
  r.a=I(get(0x54a2c))*q;r.x0=0x100000;r.a=wrap(r.a-I(r.x0)*q);r.b=I(y(0x2a))*q;if(r.a<0)r.a=0;r.a=left(r.a,2);r.b=left(r.b,1);r.x0=192;
  r.y0=wave_cache::transfer(r.a);r.a=I(r.x0)*q;r.a=wrap(r.a-2*I(r.y0)*r.x0);r.x1=1536;r.a=rounded(wrap(r.a+2*I(r.x1)*r.y0));r.x0=wave_cache::transfer(r.b);r.b=I(get(0x54144))*q;
  if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;if(r.b)r.a=I(r.x1)*q;put(0x5413b,wave_cache::transfer(r.a));
 }
 void maximum()noexcept {
  const auto status=canonical_budget::process(canonical_budget::Entry::workLimit56268,r,this->original,this->writes);using S=canonical_budget::Status;
  if(status!=S::applied)this->status=status==S::missingWord?linked_shrink::Status::missingWord:status==S::capacity?linked_shrink::Status::capacity:status==S::invalidAddress?linked_shrink::Status::invalidAddress:status==S::unsupportedAddressing?linked_shrink::Status::unsupportedAddressing:linked_shrink::Status::invalidInput;
 }
 void handler(unsigned entry)noexcept {
  if(!good())return;
  switch(entry){case 0x101:return;case 0x54ab6:graphSpan(false);return;case 0x56268:maximum();return;case 0x56274:quality();return;default:issue={Status::unsupportedHandler,entry};return;}
 }
 void select()noexcept {
  r.n[0]=3;r.b=I(get(0x54a2c))*q;r.x0=get(0x54a2d);put(0x54a2e,stored(r.r[0]));r.x0=take(0);if(r.b<=I(r.x0)*q||!good())return;
  for(unsigned row=0;row<16&&good();++row){r.a=I(take(0))*q;r.r[5]=bits(take(0));r.x0=take(0);if(r.b>I(r.x0)*q)continue;step(0,-1);put(0x54a2e,stored(r.r[0]));handler(r.r[5]);return;}
  if(good())this->status=linked_shrink::Status::invalidInput;
 }
 void load(bool override)noexcept {
  if(override){r.b=I(get(0x54a2f))*q;if(r.b)r.a=r.b;}
  r.x0=get(0x54a2d);put(0x54a2c,wave_cache::transfer(r.a));if(!good()||r.a==I(r.x0)*q)return;
  for(unsigned base:{0x54a7bu,0x54a8fu,0x54aa6u}){r.r[0]=base;select();if(!good())return;r.x0=get(0x54a2e);put(base-1,r.x0);if(base==0x54a7b)target();if(!good())return;}
  r.x0=get(0x54a2c);put(0x54a2d,r.x0);
 }
 void run(unsigned entry)noexcept {
  switch(entry){case 0x54a35:load(true);return;case 0x54a39:load(false);return;case 0x54a59:select();return;case 0x54ab6:graphSpan(false);return;case 0x54adb:requestGrowth();return;case 0x54ae2:finish();return;case 0x54b0c:graphSpan(true);return;case 0x54b1e:target();return;case 0x56268:maximum();return;case 0x56274:quality();return;case 0x4f8bb:oscillatorSecond();return;case 0x4f8cb:physical();return;case 0x4f8e2:oscillatorFirst();return;case 0x4f8f4:oscillatorMode(true);return;case 0x4f90d:oscillatorMode(false);return;default:issue={Status::unsupportedEntry,entry};return;}
 }
};
}
// Original ordinary56 load/quality/oscillator bodies. Canonical code-source
// words, tables, current physical count and state must belong to the executing
// epoch. No original clock, owner, instruction contents or handler is inferred.
// P stores retain their distinct on-chip program-space keys. Full SR/SSH/LA
// context stays with the caller; these bodies do not inspect caller SSH/LA.
template<class Read,class Writes>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return {Status::invalidInput,0};
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return {Status::invalidInput,0};
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput,0};
 auto returned=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,returned};machine.run(entry);const auto result=machine.result();
 if(!result)return result;registers=returned;writes=pending;return result;
}
} // namespace virion::ti2::canonical_quality

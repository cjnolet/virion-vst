#pragma once
#include "ti2_canonical_registers.hpp"
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::canonical_program_context {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Entry {select113,load5430B,save54342};
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity};
template<class Read,class WriteJournal=Journal>
Status process(Entry entry,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(entry!=Entry::select113&&entry!=Entry::load5430B&&entry!=Entry::save54342)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto r=registers;auto pending=writes;Status status=Status::applied;constexpr I q=0x1000000;
 const auto word=[](unsigned a){return Word(dsp_lab::sign_extend(a&0xffffffu,24));};
 const auto bits=[](Word a){return unsigned(a)&0xffffffu;};
 const auto get=[&](unsigned at)->Word {
  if(status!=Status::applied)return 0;if(at>0xbffffu){status=Status::invalidAddress;return 0;}
  auto value=pending.latest(wave_cache::key(Space::x,at));if(!value)value=read(Space::x,at);
  if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
 };
 const auto put=[&](unsigned at,Word value){if(status!=Status::applied)return;if(at>0xbffffu)status=Status::invalidAddress;else if(!pending.stage(wave_cache::key(Space::x,at),value))status=Status::capacity;};
 const auto step=[&](unsigned index){if(status!=Status::applied)return;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],1,r.m[index],dsp_lab::runtime::AddressDirection::add);if(next)r.r[index]=*next;else status=Status::unsupportedAddressing;};
 const auto copy=[&](unsigned source,unsigned target,unsigned count){
  for(unsigned i=0;i<count&&status==Status::applied;++i){r.x0=get(r.r[source]);step(source);put(r.r[target],r.x0);step(target);}
 };
 // Ordinary DSP56300 mode (SR_SC clear): LC is24-bit and zero skips.
 const auto variableCount=[](Word value){return unsigned(value)&0xffffffu;};
 const auto save=[&](){
  r.r[1]=bits(get(0x54133));r.b=I(word(r.r[1]))*q;r.r[2]=0x1f38;if(!r.b||status!=Status::applied)return;
  copy(2,1,0x3f);r.r[1]=bits(get(0x1f5d));r.r[2]=bits(get(0x1f5c));r.x0=get(0x1f5e);
  copy(2,1,variableCount(r.x0));r.r[1]=0x1f38;
 };
 if(entry==Entry::select113){
  r.a=I(word(r.r[1]))*q;r.x0=0x1f38;r.x1=get(0x54133);
  if(r.r[1]==0x1f38)put(0x54132,r.x1);
  else{put(0x54132,word(r.r[1]));r.r[2]=0x1f38;if(r.a==I(r.x1)*q)r.r[1]=r.r[2];}
 }else if(entry==Entry::save54342)save();
 else{
  r.a=I(word(r.r[1]))*q;r.x0=0x1f38;const bool physical=r.r[1]==0x1f38;r.x0=get(0x54133);
  if(!physical){
   put(0x54132,word(r.r[1]));
   if(r.a!=I(r.x0)*q){
    save();r.r[1]=bits(get(0x54132));r.r[2]=0x1f38;put(0x54133,word(r.r[1]));
    copy(1,2,0x3f);r.r[1]=bits(get(0x1f5d));r.r[2]=bits(get(0x1f5c));r.x0=get(0x1f5e);
    copy(1,2,variableCount(r.x0));r.r[1]=0x1f38;
   }
  }
 }
 if(status!=Status::applied)return status;registers=r;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_program_context

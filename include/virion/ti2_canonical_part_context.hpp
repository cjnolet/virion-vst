#pragma once
#include "ti2_canonical_program_context.hpp"
namespace virion::ti2::canonical_part_context {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using Status=canonical_program_context::Status;
enum class Entry:unsigned {part1D6=0x1d6,select24C=0x24c,part257=0x257};
template<class Read,class Writes=Journal>Status process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept{
 if(entry!=Entry::part1D6&&entry!=Entry::select24C&&entry!=Entry::part257)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I{1}<<55)||registers.a>=(I{1}<<55)||registers.b<-(I{1}<<55)||registers.b>=(I{1}<<55))return Status::invalidInput;
 auto q=registers;auto pending=writes;Status status=Status::applied;constexpr I unit=I{1}<<24;
 const auto bits=[](Word value){return unsigned(value)&0xffffffu;};const auto word=[](unsigned value){return Word(dsp_lab::sign_extend(value&0xffffffu,24));};
 const auto address=[&](unsigned reg,int n){if(status!=Status::applied)return 0u;const auto value=dsp_lab::runtime::advanceDsp56300Address24(q.r[reg],n,q.m[reg],dsp_lab::runtime::AddressDirection::add);if(!value)status=Status::unsupportedAddressing;return value?*value:0u;};
 const auto get=[&](unsigned at){if(status!=Status::applied)return Word(0);if(at>0xbffffu){status=Status::invalidAddress;return Word(0);}auto value=pending.latest(wave_cache::key(Space::x,at));if(!value)value=read(Space::x,at);if(!value||!wave_cache::word(*value)){status=Status::missingWord;return Word(0);}return *value;};
 const auto put=[&](Space area,unsigned at,Word value){if(status!=Status::applied)return;if(at>0xbffffu)status=Status::invalidAddress;else if(!pending.stage(wave_cache::key(area,at),value))status=Status::capacity;};
 const auto part=[&](){q.n[4]=0x169;q.r[4]=q.r[1];q.b=I(word(q.r[1]))*unit;const bool lower=q.b<I(0x4000)*unit;q.r[4]=address(4,int(q.n[4]));if(lower)q.r[4]=q.r[1];};
 if(entry==Entry::part1D6)part();
 else if(entry==Entry::part257){q.r[1]=bits(get(address(1,0x3e)));part();put(Space::x,0,word(q.r[1]));put(Space::y,0,word(q.r[4]));}
 else{q.a=I(get(address(1,0x126)))*unit;q.r[1]=bits(wave_cache::transfer(q.a));if(q.a&&status==Status::applied){const auto result=canonical_program_context::process(canonical_program_context::Entry::select113,q,read,pending);if(result!=Status::applied)return result;q.x0=get(address(1,2));put(Space::x,0x54136,q.x0);}}
 if(status!=Status::applied)return status;registers=q;writes=pending;return Status::applied;
}
}

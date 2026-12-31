#pragma once
#include "ti2_canonical_allocation.hpp"
#include "ti2_canonical_program_context.hpp"

namespace virion::ti2::canonical_activation {
using Word=wave_cache::Word;using I=wave_cache::I;using Registers=canonical_registers::State;using Space=wave_cache::Space;
using Status=linked_shrink::Status;using Journal=program_context::Journal;
enum class Entry {activate54259,admit5419E,older541C4,buffers541E9,clock56119};
template<class Read,class WriteJournal>class Machine:public linked_shrink::Machine<Read,WriteJournal> {
 using Base=linked_shrink::Machine<Read,WriteJournal>;
public:
 using Base::r;using Base::status;using Base::get;using Base::put;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::q;
 Machine(const Read& read,WriteJournal& writes,Registers& registers):Base{read,writes,registers}{}
 static I wrap(I value)noexcept{return dsp_lab::sign_extend(std::uint64_t(value)&0xffffffffffffffULL,56);}
 static Word low(I value)noexcept{return stored(unsigned(std::uint64_t(value)&0xffffffu));}
 Word y(unsigned address)noexcept {
  if(status!=Status::applied)return 0;if(address>0xbffffu){status=Status::invalidAddress;return 0;}
  auto value=this->writes.latest(wave_cache::key(Space::y,address));if(!value)value=this->original(Space::y,address);
  if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
 }
 void sy(unsigned address,Word value)noexcept {if(status!=Status::applied)return;if(address>0xbffffu)status=Status::invalidAddress;else if(!this->writes.stage(wave_cache::key(Space::y,address),value))status=Status::capacity;}
 void mapPart()noexcept {r.n[4]=0x169;r.r[4]=r.r[1];r.b=I(stored(r.r[1]))*q;step(4,0x169);if(r.b<I(0x4000)*q)r.r[4]=r.r[1];}
 void select()noexcept {
  if(status!=Status::applied)return;const auto result=canonical_program_context::process(canonical_program_context::Entry::select113,r,this->original,this->writes);
  using S=canonical_program_context::Status;
  if(result!=S::applied)status=result==S::missingWord?Status::missingWord:result==S::invalidAddress?Status::invalidAddress:result==S::capacity?Status::capacity:result==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;
 }
 void next()noexcept {
  r.b=I(stored(r.r[1]))*q;r.x0=get(0x54131);r.a=I(get(at(1,1)))*q;if(!r.b)r.a=I(r.x0)*q;
  const bool present=r.a!=0;r.x1=get(0x54133);if(!present||status!=Status::applied)return;
  put(0x54132,wave_cache::transfer(r.a));const bool loaded=r.a==I(r.x1)*q;r.x0=0x1f38;if(loaded)r.a=I(r.x0)*q;r.r[1]=bits(wave_cache::transfer(r.a));
 }
 void allocate()noexcept {if(status==Status::applied)status=canonical_allocation::process(canonical_allocation::Entry::linked53B71,r,this->original,this->writes);}
 void buffers()noexcept {
  r.a=I(get(at(1,0x37)))*q;r.y0=0x600;if(r.a||status!=Status::applied)return;
  r.r[6]=at(1,0x16);allocate();put(at(1,0x18),r.y1);allocate();put(at(1,0x19),r.y1);
 }
 void older()noexcept {
  r.x1=get(at(1,2));put(0x54136,r.x1);r.x0=get(0x54132);put(0x54138,r.x0);
  for(unsigned count=0;count<4096&&status==Status::applied;++count){
   next();const bool present=r.a!=0;r.x1=get(0x54136);if(!present){r.r[1]=bits(get(0x54138));select();return;}
   r.b=I(get(at(1,2)))*q;if(r.b!=I(r.x1)*q)continue;
   r.a=I(get(at(1,3)))*q;r.x0=0x40000;if(r.a<I(r.x0)*q)continue;r.x1=0x30000;put(at(1,3),r.x1);r.r[1]=bits(get(0x54138));select();return;
  }
  if(status==Status::applied)status=Status::invalidInput;
 }
 void clockLane()noexcept {
  step(1,int(r.n[1]));mapPart();r.b=I(y(at(4,-0x24)))*q;r.r[2]=0x56148;r.n[2]=3;if(!r.b||status!=Status::applied)return;
  bool found=false;for(unsigned row=0;row<4096&&status==Status::applied;++row){r.a=I(get(r.r[2]))*q;step(2,3);if(r.a==r.b){found=true;break;}}
  if(!found){if(status==Status::applied)status=Status::invalidInput;return;}
  step(2,-1);r.x0=get(r.r[2]);step(2,-1);r.x1=get(r.r[2]);r.y1=get(0x53eb7);r.y0=get(0x53eb8);
  r.a=wrap(2*I(bits(r.x0))*bits(r.y0));
  r.a=wrap(dsp_lab::runtime::detail::floorShiftI64<24>(r.a)+2*I(r.x1)*bits(r.y0));
  r.a=wrap(r.a+2*I(r.y1)*bits(r.x0));
  r.a=wrap(dsp_lab::runtime::detail::floorShiftI64<24>(r.a)+2*I(r.x1)*r.y1);
  r.r[0]=at(1,-0x22);r.x0=-8388608;r.b=r.a;r.a=I(low(r.a))*q;r.a=wrap(r.a+I(r.x0)*q);put(at(0,1),stored(unsigned(std::uint64_t(r.a)>>24)));
  const auto high=(std::uint64_t(r.b)>>24)&0xffffffu;r.b=wrap(I((std::uint64_t(r.b)&~(std::uint64_t(0xffffffu)<<24))|((high<<1&0xffffffu)<<24)));r.b=dsp_lab::runtime::detail::floorShiftI64<1>(r.b);r.y0=y(at(4,-0x24));r.x0=low(r.b);r.a=I(r.y0)*q;r.a=wrap(r.a-2*I(r.y0)*r.x0);put(at(1,-0x24),wave_cache::transfer(r.a));
 }
 void clock()noexcept {
  r.r[1]=bits(get(at(1,0x3e)));mapPart();put(0,stored(r.r[1]));sy(0,stored(r.r[4]));put(0,stored(r.r[1]));r.n[1]=0;clockLane();r.r[1]=bits(get(0));r.n[1]=8;clockLane();r.r[1]=bits(get(0));r.n[1]=0x10;clockLane();r.r[1]=bits(get(0));
  r.a=I(get(at(1,0x126)))*q;r.r[1]=bits(wave_cache::transfer(r.a));if(!r.a||status!=Status::applied)return;select();r.x0=get(at(1,2));put(0x54136,r.x0);
 }
 void admit()noexcept {
  r.x1=get(at(1,0x10));put(at(1,0x11),r.x1);r.x0=0x33ae;put(at(1,0x14),r.x0);r.a=I(get(at(1,3)))*q;r.x0=0x60000;
  if(r.a<I(r.x0)*q||status!=Status::applied)return;
  if(r.a!=I(r.x0)*q){r.x0=0x80000;if(r.a>=I(r.x0)*q)return;buffers();older();}
  r.x0=0x50000;put(at(1,3),r.x0);r.x0=0x33ae;put(at(1,0x10),r.x0);put(at(1,0x11),r.x0);put(at(1,0x14),r.x0);
  r.a=I(get(0x548db))*q;r.x0=get(0x1f55);r.a=wrap(r.a+I(r.x0)*q);r.x0=get(0x1f57);r.a=wrap(r.a+I(r.x0)*q);put(0x548db,wave_cache::transfer(r.a));r.a=I(get(at(1,2)))*q;if(r.a>=I(0x100000)*q)clock();
 }
 void activate()noexcept {
  r.a=I(get(0x1f3b))*q;r.x0=0x10000;const bool stopped=r.a==I(r.x0)*q;r.x0=0x70000;if(stopped||status!=Status::applied)return;
  put(0x1f3b,r.x0);r.a=I(get(0x1f6d))*q;r.b=I(get(0x1f6e))*q;const bool common=r.a!=0;r.x0=y(0x17);if(!common)r.b=I(r.x0)*q;r.r[1]=0x1f38;put(0x1f6e,wave_cache::transfer(r.b));if(common)admit();r.a=I(get(0x1f47))*q;if(r.a)admit();
 }
};
template<class Read,class WriteJournal=Journal>Status process(Entry entry,Registers& registers,const Read& read,WriteJournal& writes)noexcept {
 if(entry!=Entry::activate54259&&entry!=Entry::admit5419E&&entry!=Entry::older541C4&&entry!=Entry::buffers541E9&&entry!=Entry::clock56119)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto pending=writes;auto returned=registers;Machine<Read,WriteJournal> machine{read,pending,returned};
 if(entry==Entry::activate54259)machine.activate();else if(entry==Entry::admit5419E)machine.admit();else if(entry==Entry::older541C4)machine.older();else if(entry==Entry::buffers541E9)machine.buffers();else machine.clock();
 if(machine.status!=Status::applied)return machine.status;registers=returned;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_activation

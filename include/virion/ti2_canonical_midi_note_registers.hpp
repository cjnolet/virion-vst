#pragma once
#include "ti2_canonical_voice_initialization.hpp"
#include "ti2_canonical_retirement.hpp"

namespace virion::ti2::canonical_midi_note_registers {
using namespace canonical_voice_initialization;

enum class Entry:unsigned {phase5305F=0x5305f,activation52F8A=0x52f8a,work55FE5=0x55fe5,afterWork53465=0x53465};
enum class FreshBoundary {work55FE5,discardCaller1A2};

template<class Read,class Writes>
class Machine:public canonical_voice_initialization::Machine<Read,Writes,Reject> {
 using Base=canonical_voice_initialization::Machine<Read,Writes,Reject>;
public:
 using Base::r;using Base::get;using Base::y;using Base::put;using Base::sy;
 using Base::at;using Base::step;using Base::q;using Base::bits;using Base::stored;
 using Base::wrap;using Base::good;
 Machine(const Read& read,Writes& writes,Registers& registers,Reject& reject)noexcept:
     Base(read,writes,registers,reject){}

 // P5305F returns the same definite A/X0/R2/R4/R5/N2/N4 words as
 // the original phase-cache branch and three actual noise-state steps.
 void phase()noexcept {
  r.r[2]=0x49a62;r.n[2]=5;r.b=0;r.x1=stored(r.r[1]);
  for(unsigned row=0;row<16&&good();++row){
   r.x0=get(r.r[2]);step(2,1);r.a=I(get(r.r[2]))*q;step(2,-1);
   if(r.a==I(r.x1)*q&&I(r.x0)*q>r.b){r.b=I(r.x0)*q;r.r[4]=r.r[2];}
   step(2,int(r.n[2]));
  }
  r.a=wrap((I(get(0x49a61))+2)*q);r.r[5]=bits(get(at(0,0x2b)));
  put(0x49a61,wave_cache::transfer(r.a));r.x0=0;
  if(r.b){
   put(r.r[4],r.x0);
   r.x0=get(at(4,2));put(at(0,0x1a),r.x0);
   r.x0=get(at(4,3));sy(at(0,0x20),r.x0);
   r.x0=get(at(4,4));put(at(5,5),r.x0);
  }else{
   this->phase4FE7E();r.x0=y(0x46ac3);put(at(0,0x1a),r.x0);
   this->phase4FE7E();r.x0=y(0x46ac3);sy(at(0,0x20),r.x0);
   this->phase4FE7E();r.x0=y(0x46ac3);put(at(5,5),r.x0);
  }
  this->mapPart();
 }

 // P52F8A uses the authored phase if nonzero. Its random branch preserves
 // the caller's R5 through the real Y:$E scratch and advances retained R2.
 void activation()noexcept {
  r.a=I(get(at(1,0xf)))*q;
  if(r.a||!good())return;
  sy(0xe,stored(r.r[5]));r.r[2]=bits(y(0x4848f));r.r[5]=0x48490;
  r.a=I(stored(r.r[2]))*q;
  if(r.a>I(0x4849f)*q)r.r[2]=r.r[5];
  r.r[5]=bits(y(0xe));r.a=I(get(r.r[2]))*q;step(2,1);
  sy(0x4848f,stored(r.r[2]));
 }

 // P5340B scans actual physical slots. Exhaustion consumes the original
 // nested SSH at P1A2, so that singleton/pair caller must also be skipped.
 FreshBoundary fresh(unsigned discardedReturn)noexcept {
  saveY3();r.y1=0x30000;r.n[0]=0x32;r.r[0]=0x50;r.y0=-0x40000;
  bool available=false;
  for(unsigned i=0;i<55&&good();++i){
   r.b=I(y(at(0,0x2c)))*q;
   if(r.b==I(r.y0)*q){available=true;break;}
   step(0,int(r.n[0]));
  }
  if(!available){r.b=I(stored(discardedReturn))*q;return FreshBoundary::discardCaller1A2;}
  r.a=I(stored(r.r[0]))*q;r.x0=get(0x49237);r.b=I(get(0x49236))*q;
  if(r.a>=I(r.x0)*q&&r.a!=I(0x50)*q){
   r.b=wrap(r.b+q);r.x0=0x37;
   if(r.b<=I(r.x0)*q){put(0x49237,stored(r.r[0]));put(0x49236,wave_cache::transfer(r.b));}
  }
  r.a=I(get(at(1,0x118)))*q;r.x0=0x10000;r.x1=0xb13;r.a=wrap(r.a+I(r.x0)*q);
  put(at(0,1),r.x1);put(at(1,0x118),wave_cache::transfer(r.a));this->loadY3();put(at(0,0x2e),r.y1);
  r.a=I(r.y0)*q;this->velocity1B9();r.y0=wave_cache::transfer(r.a);
  put(at(0,0x2f),r.y0);sy(at(0,0x2f),r.y0);put(at(0,0x2c),stored(r.r[1]));
  r.x0=0x30000;sy(at(0,0x2c),r.x0);
  const auto serial=bits(get(0x49235));
  r.a=wrap(I((std::uint64_t(r.a)&~std::uint64_t{0xffffff})|serial)+1);
  const auto advancedSerial=stored(unsigned(std::uint64_t(r.a)&0xffffff));
  put(at(0,0x2d),advancedSerial);put(0x49235,advancedSerial);
  r.a=I(get(at(0,0x30)))*q;r.x0=0;r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a){put(at(2,0x30),r.x0);sy(at(2,0x30),r.x0);}
  put(at(0,0x30),r.x0);sy(at(0,0x30),r.x0);phase();
  r.x0=0x10000;put(0x49238,r.x0);
  r.y1=get(at(0,0x2e));r.y0=get(at(0,0x2f));r.x1=0x20000;r.a=I(y(at(0,0x2c)))*q;
  r.b=(r.a==I(r.x1)*q?-1:1)*I(0x10000)*q;
  sy(at(0,0x2c),wave_cache::transfer(r.b));
  put(0,stored(r.r[1]));sy(0,stored(r.r[4]));put(2,stored(r.r[0]));saveY3();
  r.r[5]=bits(get(at(0,0x2b)));sy(2,stored(r.r[5]));
  sy(0xe,stored(r.m[6]));r.m[6]=r.m[0];
  return FreshBoundary::work55FE5;
 }

 void afterWork()noexcept {
  r.m[6]=bits(y(0xe));r.r[0]=bits(get(2));r.r[1]=bits(get(0));r.r[4]=bits(y(0));
  this->loadY3();
 }

 void work()noexcept {
  put(0x547d8,r.y1);put(0x547d9,r.y0);r.r[1]=bits(get(at(1,0x126)));
  using Program=canonical_program_context::Status;
  const auto loaded=canonical_program_context::process(canonical_program_context::Entry::load5430B,r,this->original,this->writes);
  if(loaded!=Program::applied){
   this->issue={loaded==Program::missingWord?Status::missingWord:loaded==Program::invalidAddress?Status::invalidAddress:
     loaded==Program::unsupportedAddressing?Status::unsupportedAddressing:loaded==Program::capacity?Status::capacity:Status::invalidInput,0x5430b};
   return;
  }
  r.r[1]=0x1f38;this->admit();
  r.a=0;r.r[0]=0x1f77;
  for(unsigned i=0;i<0x15&&good();++i){put(r.r[0],0);step(0,1);}
  r.y0=0x15;r.r[6]=0x1f8a;this->allocate();put(0x54135,r.y1);
  r.x0=get(0x54132);put(0x1f77,r.x0);r.y1=get(0x547d8);put(0x1f80,r.y1);
  r.y0=get(0x547d9);put(0x1f81,r.y0);r.x0=0x40000;put(0x1f7e,r.x0);
  increment(0x1f83,1,r.a);r.x0=-1;put(0x1f87,r.x0);r.x0=y(0x17);put(0x1f86,r.x0);
  r.r[2]=bits(get(0x5ccea));r.r[5]=0x5cceb;r.a=I(stored(r.r[2]))*q;
  if(r.a>I(0x5ccfa)*q)r.r[2]=r.r[5];
  r.a=I(get(r.r[2]))*q;step(2,1);put(0x5ccea,stored(r.r[2]));put(0x1f85,wave_cache::transfer(r.a));
  increment(0x1f3d,1,r.a);increment(0x1f3c,1,r.b);increment(0x5412e,1,r.a);
  append(0x1f43,0x1f79,1);append(0x54134,0x1f7d,5);place();
  if(!good())return;
  using Save=canonical_retirement::Status;
  const auto saved=canonical_retirement::process(canonical_retirement::Entry::save54426,r,this->original,this->writes);
  if(saved!=Save::applied){
   this->issue={saved==Save::missingWord?Status::missingWord:saved==Save::invalidAddress?Status::invalidAddress:
     saved==Save::unsupportedAddressing?Status::unsupportedAddressing:saved==Save::capacity?Status::capacity:Status::invalidInput,0x54426};
   return;
  }
  r.r[0]=bits(get(0x54135));r.r[2]=bits(y(2));r.x0=get(2);
  put(at(0,0x14),r.x0);put(at(2,0x33),stored(r.r[0]));
 }
private:
 void saveY3()noexcept {put(3,r.y1);sy(3,r.y0);}
 void increment(unsigned address,Word amount,I& accumulator)noexcept {
  accumulator=wrap((I(get(address))+amount)*q);
  put(address,wave_cache::transfer(accumulator));
 }
 void append(unsigned head,unsigned previous,int offset)noexcept {
  r.a=I(get(head))*q;r.r[0]=bits(get(0x54135));r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a)put(at(2,offset),stored(r.r[0]));
  put(head,stored(r.r[0]));put(previous,stored(r.r[2]));
 }
 void insert()noexcept {
  r.r[0]=bits(get(0x54135));r.a=I(get(0x1f44))*q;r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a){
   r.r[1]=bits(get(at(2,3)));put(0x1f7b,stored(r.r[2]));put(0x1f7a,stored(r.r[1]));
   put(at(2,3),stored(r.r[0]));put(at(1,4),stored(r.r[0]));
  }else{put(0x1f7b,stored(r.r[0]));put(0x1f7a,stored(r.r[0]));}
  put(0x1f44,stored(r.r[0]));
 }
 static I shift(I value,unsigned count)noexcept {return wrap(I(std::uint64_t(value)<<count));}
 void cost(unsigned address)noexcept {
  r.b=dsp_lab::runtime::detail::floorShiftI64<3>(I(get(0x1f5b))*q);
  r.a=wrap(I(get(address))*q+r.b);r.x0=get(0x548d5);r.y0=wave_cache::transfer(r.b);
  r.a=wrap(r.a+2*I(r.y0)*r.x0);put(address,wave_cache::transfer(r.a));
 }
 void pending()noexcept {
  r.x0=get(0x54145);put(0x1f89,r.x0);r.x0=0x70000;put(0x1f7f,r.x0);
  increment(0x54141,1,r.a);
  r.a=dsp_lab::runtime::detail::floorShiftI64<3>(I(get(0x1f5b))*q);
  r.x0=get(0x548db);r.a=wrap(r.a+I(r.x0)*q);put(0x548db,wave_cache::transfer(r.a));
  r.a=I(get(0x1f46))*q;r.r[0]=bits(get(0x54135));r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a)put(at(2,4),stored(r.r[0]));else put(0x1f47,stored(r.r[0]));
  put(0x1f46,stored(r.r[0]));put(0x1f7a,stored(r.r[2]));
 }
 void delayed()noexcept {
  r.x0=0x3ff;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;
  sy(0x34,wave_cache::transfer(r.a));cost(0x548db);r.x0=0x60000;put(0x1f7f,r.x0);
  increment(0x1f3e,1,r.a);r.a=I(get(0x1f52))*q;r.x0=y(0x34);
  r.a=wrap(r.a+I(r.x0)*q);r.x1=0x600;if(r.a>=I(r.x1)*q)r.a=wrap(r.a-I(r.x1)*q);
  put(0x1f89,wave_cache::transfer(r.a));insert();r.x0=get(0x1f7b);put(0x1f44,r.x0);
 }
 // Full P546A7 projection includes fractional accumulator state. The same
 // comparisons determine the native stored-work placement in note_owner.
 void place()noexcept {
  r.a=I(get(0x1f3b))*q;r.x0=0x80000;if(r.a>=I(r.x0)*q){pending();return;}
  r.a=I(get(0x55248))*q;r.x0=0x7f0000;if(r.a>I(r.x0)*q){pending();return;}
  r.a=wrap((I(get(0x54145))-get(0x55865))*q);
  r.a=dsp_lab::runtime::detail::floorShiftI64<10>(I(this->high(r.a))*q);
  r.x0=y(0x2a);sy(0x34,wave_cache::transfer(r.a));if(r.a>=I(r.x0)*q){delayed();return;}
  r.a=I(get(0x54141))*q;if(r.a>0){pending();return;}
  r.b=shift(I(get(0x548d8))*q,3);r.a=I(get(0x1f5b))*q;r.x1=0x2a0000;
  r.y0=wave_cache::transfer(r.a);if(r.a>I(r.x1)*q)r.a=I(r.x1)*q;
  r.b=dsp_lab::runtime::detail::floorShiftI64<1>(wrap(r.b+r.a));
  const bool governor=get(0x548d4)<0x300000;r.x1=wave_cache::transfer(r.b);r.x0=0x300000;
  r.a=I(get(0x54144))*q;if(governor)r.a=wrap(r.a+I(r.x0)*q);
  if(r.a)r.b=wrap(r.b+I(r.x1)*q);
  r.b=wrap(r.b+I(r.x1)*q);r.x0=get(0x54142);
  r.a=shift(wrap(2*I(r.y0)*r.x0),21);r.b=wrap(r.b+r.a);
  r.x0=get(0x548db);r.b=wrap(r.b+I(r.x0)*q);r.a=I(get(0x55248))*q;
  r.x0=get(0x545fc);r.a=wrap(r.a-I(r.x0)*q);r.x0=get(0x548cf);r.x1=0x400000;
  if(r.a<I(r.x0)*q)r.a=I(r.x0)*q;
  r.a=wrap(r.a-I(r.x1)*q);if(r.a>0)r.a=shift(r.a,1);
  r.a=wrap(r.a+I(r.x1)*q);r.a=wrap(r.a+r.b);r.x0=0x7f0000;
  if(r.a>=I(r.x0)*q){pending();return;}
  r.a=I(y(0x34))*q;r.b=I(get(0x1f52))*q;if(r.a>=0)r.b=wrap(r.b+r.a);
  r.x1=0x600;if(r.b>=I(r.x1)*q)r.b=wrap(r.b-I(r.x1)*q);
  put(0x1f89,wave_cache::transfer(r.b));cost(0x548d8);r.x0=0x50000;put(0x1f7f,r.x0);
  increment(0x1f3e,1,r.a);r.x0=0x10000;increment(0x1f40,r.x0,r.a);insert();
 }
};

inline bool valid(const Registers& registers)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return false;
 return wave_cache::word(registers.x0)&&wave_cache::word(registers.x1)&&
    wave_cache::word(registers.y0)&&wave_cache::word(registers.y1)&&
    registers.a>=-(I{1}<<55)&&registers.a<(I{1}<<55)&&
    registers.b>=-(I{1}<<55)&&registers.b<(I{1}<<55);
}

template<class Read,class Writes=Journal>
Result process(Entry entry,Registers& registers,const Read& read,Writes& writes)noexcept {
 if(entry!=Entry::phase5305F&&entry!=Entry::activation52F8A&&
    entry!=Entry::work55FE5&&entry!=Entry::afterWork53465)return {Status::unsupportedEntry};
 if(!valid(registers))return {Status::invalidInput};
 auto next=registers;
 auto pending=writes;
 Reject reject;
 Machine<Read,Writes> machine{read,pending,next,reject};
 if(entry==Entry::phase5305F)machine.phase();
 else if(entry==Entry::activation52F8A)machine.activation();
 else if(entry==Entry::work55FE5)machine.work();
 else machine.afterWork();
 const auto status=machine.result();
 if(!status)return status;
 registers=next;
 writes=pending;
 return status;
}

template<class Read,class Writes=Journal>
Result prepareFresh(Registers& registers,const Read& read,Writes& writes,
                    unsigned discardedReturn,FreshBoundary& boundary)noexcept {
 if(!valid(registers)||discardedReturn>0xffffffu)return {Status::invalidInput};
 auto next=registers;
 auto pending=writes;
 Reject reject;
 Machine<Read,Writes> machine{read,pending,next,reject};
 const auto reached=machine.fresh(discardedReturn);
 const auto status=machine.result();
 if(!status)return status;
 registers=next;
 writes=pending;
 boundary=reached;
 return status;
}
} // namespace virion::ti2::canonical_midi_note_registers

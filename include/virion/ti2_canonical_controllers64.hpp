#pragma once
#include "ti2_canonical_lfo_initialization.hpp"
#include "ti2_canonical_ordinary_controls.hpp"
#include "ti2_canonical_sustain_control.hpp"
#include "ti2_canonical_ordinary32_controls.hpp"
namespace virion::ti2::canonical_controllers64 {
using namespace canonical_voice_initialization;
inline constexpr std::array<unsigned,32> targets{{0x535a3,0x519b4,0x519b4,0x4f731,0x4f735,0x4f748,0x4f759,0x4f741,0x4f75d,0x4f744,0x4fc3d,0x4fc40,0x4fc65,0x4ff15,0x50291,0x4f766,0x4f76a,0x4f77e,0x4f790,0x4f776,0x4f795,0x4f779,0x4fc56,0x4fc91,0x4ff05,0x4ff08,0x504fd,0x504b3,0x519b0,0x4fbd1,0x53697,0x519b0}};
inline constexpr bool supports(unsigned entry)noexcept{for(unsigned target:targets)if(target==entry)return true;return false;}
template<class Read,class Writes,class Calls>class Machine:public canonical_lfo_initialization::Machine<Read,Writes,Calls>{
 using Base=canonical_lfo_initialization::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::high;using Base::low;using Base::wrap;using Base::q;using Base::good;using Base::issue;
 Machine(const Read& read,Writes& writes,Registers& r,Calls& calls):Base{read,writes,r,calls}{}
 void advance(unsigned i)noexcept{step(i,stored(r.n[i]));}void retreat(unsigned i)noexcept{step(i,-stored(r.n[i]));}
 static I andWord(I a,unsigned mask)noexcept{return dsp_lab::sign_extend(std::uint64_t(a)&(0xff000000ffffffULL|(std::uint64_t(mask)<<24)),56);}
 void absorb(canonical_program_lifecycle::Result result,unsigned entry)noexcept {using S=canonical_program_lifecycle::Status;if(result)return;issue={result.status==S::missingWord?Status::missingWord:result.status==S::capacity?Status::capacity:result.status==S::invalidAddress?Status::invalidAddress:result.status==S::unsupportedAddressing?Status::unsupportedAddressing:result.status==S::unsupportedCall||result.status==S::missingStack?Status::unsupportedCall:Status::invalidInput,entry};}
 void remaining(unsigned entry)noexcept {const auto result=canonical_remaining_controls::process(entry,r,this->original,this->writes);using S=canonical_clock::Status;if(result!=S::applied)issue={result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:result==S::invalidAddress?Status::invalidAddress:result==S::unsupportedCall||result==S::missingStack?Status::unsupportedCall:Status::invalidInput,entry};}
 void helper32(unsigned entry)noexcept {const auto result=canonical_ordinary32_controls::process(entry,r,this->original,this->writes);using S=canonical_clock::Status;if(result!=S::applied)issue={result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:result==S::invalidAddress?Status::invalidAddress:result==S::unsupportedCall||result==S::missingStack?Status::unsupportedCall:Status::invalidInput,entry};}
 void expRate()noexcept {helper32(0x2f1);}
 void rate(bool move)noexcept {
  if(move){advance(1);advance(4);}r.a=wrap(I(0x7f0000)*q-I(r.y0)*q);r.x1=y(at(4,-0x26));put(at(1,-0x25),r.y0);
  if(bits(r.x1)&0x20000u){r.y0=wave_cache::transfer(r.a);expRate();if(!good())return;this->leftA(1);retreat(4);put(at(1,-0x27),wave_cache::transfer(r.a));retreat(1);return;}
  r.y0=wave_cache::transfer(r.a);r.x0=0x780000;r.a=wrap(2*I(r.y0)*r.x0);r.x0=0x80000;r.a=wrap(r.a+I(r.x0)*q);retreat(4);r.y0=wave_cache::transfer(r.a);expRate();if(!good())return;this->leftA(4);r.b=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.a=wrap(r.a+r.b);put(0x481aa,r.y0);put(at(1,-0x27),wave_cache::transfer(r.a));retreat(1);
 }
 void flag(unsigned bit,bool move=true)noexcept {const bool enabled=r.a!=0;if(move){advance(1);advance(4);}if(bit==18){r.x0=1;put(at(1,-0x24),r.x0);}r.y0=y(at(4,-0x26));r.y0=stored(bits(r.y0)&~(1u<<bit));if(enabled)r.y0=stored(bits(r.y0)|(1u<<bit));sy(at(4,-0x26),r.y0);r.y0=get(at(1,-0x25));rate(false);}
 void phase()noexcept {
  r.b=r.a;r.x0=0x10000;const bool large=r.a>=I(r.x0)*q;advance(4);if(large)r.b=wrap(r.b-I(r.x0)*q);else{r.b=I(y(at(4,-0x25)))*q;if(r.b<0)r.b=wrap(-r.b);const bool gt=r.b>r.a,lt=r.b<r.a;r.b=r.a;if(gt)r.a=0;if(lt)r.a=I(r.x0)*q;r.b=dsp_lab::runtime::detail::floorShiftI64<1>(r.b);}this->leftB(1);advance(1);sy(at(4,-0x25),high(r.b));flag(16,false);
 }
 void sharedBasis(unsigned lane)noexcept {r.r[0]=at(1,lane?-0x1a:-0x22);r.r[5]=at(4,lane?-0x1a:-0x22);r.n[0]=0;r.n[1]=lane?8:0;r.n[4]=r.n[1];r.y1=0x3c0000;Base::call(0x4f5be);}
 void clearPhysical()noexcept {r.x1=0;r.r[0]=0x50;r.n[0]=0x32;r.n[2]=r.n[0];r.b=I(stored(r.r[1]))*q;r.x0=get(0x49236);const unsigned count=bits(r.x0);if(count>55){issue={Status::invalidInput,0x4f6d6};return;}for(unsigned row=0;row<count&&good();++row){r.x0=get(at(0,0x2c));if(r.b==I(r.x0)*q)put(r.r[2],r.x1);advance(0);advance(2);}}
 void wave()noexcept {
  r.a=I(r.y0)*q;r.x0=0x60000;const bool builtin=r.a<I(r.x0)*q;r.x0=0x40000;if(builtin){r.b=wrap(I(0x46992)*q+256*I(r.y0));r.r[2]=bits(wave_cache::transfer(r.b));advance(1);advance(4);r.x0=y(r.r[2]);put(at(1,-0x26),r.x0);return;}
  advance(1);advance(4);r.a=wrap(r.a-I(r.x0)*q);r.x0=0x400000;const bool outside=r.a>I(r.x0)*q;r.x0=-65536;if(outside)return;r.b=I(y(at(4,-0x26)))*q;r.y0=wave_cache::transfer(r.a);r.b=andWord(r.b,bits(r.x0));r.b=wrap(r.b+256*I(r.y0));r.x0=0x4f579;sy(at(4,-0x26),wave_cache::transfer(r.b));put(at(1,-0x26),r.x0);
 }
 void lfo(unsigned entry)noexcept {
  const unsigned lane=entry>=0x4f766?1:0;const unsigned kind=entry==0x4f731||entry==0x4f766?0:entry==0x4f735||entry==0x4f76a?1:entry==0x4f741||entry==0x4f776?2:entry==0x4f744||entry==0x4f779?3:entry==0x4f748||entry==0x4f77e?4:entry==0x4f759||entry==0x4f790?5:6;
  if(kind==1){r.b=0;r.r[5]=lane?0x60:0x5d;r.n[5]=0x32;r.a=I(get(0x49236))*q;const unsigned count=bits(high(r.a));if(count>55){issue={Status::invalidInput,entry};return;}for(unsigned row=0;row<count&&good();++row){sy(r.r[5],wave_cache::transfer(r.b));advance(5);}}
  if(kind==4){r.x0=y(at(4,lane?-0x1e:-0x26));if(bits(r.x0)&0x20000u){r.r[2]=lane?0x5f:0x5c;if(!r.a)clearPhysical();}}
  if(!good())return;r.n[1]=r.n[4]=lane?8:0;
  switch(kind){case 0:rate(true);break;case 1:wave();break;case 2:advance(4);this->remap1BD();sy(at(4,-0x27),wave_cache::transfer(r.a));put(0x481aa,stored(r.r[4]));break;case 3:phase();if(!lane&&good())sharedBasis(0);break;case 4:flag(17);if(!lane&&good())sharedBasis(0);break;case 5:flag(18);break;case 6:r.x0=0x2aaaaa;r.a=wrap(2*I(r.y0)*r.x0);advance(4);sy(at(4,-0x23),wave_cache::transfer(r.a));break;}
 }
 void keyScan()noexcept {helper32(0x4ff9f);}
 void keyFollow()noexcept {this->bipolar1B5();put(at(1,-9),wave_cache::transfer(r.a));r.a=wrap(I(get(at(1,-9)))*q+I(y(at(4,-9)))*q);r.x0=y(at(4,-9));put(at(1,-8),wave_cache::transfer(r.a));r.y0=get(at(1,0x17));r.a=I(r.y0)*q;put(at(1,0x17),r.y0);r.r[5]=0x45c94;keyScan();if(!good())return;sy(at(4,0x14),r.x1);r.y0=y(at(4,0x17));r.a=I(r.y0)*q;sy(at(4,0x17),r.y0);r.r[5]=0x45c92;keyScan();if(!good())return;sy(at(4,0x15),r.x1);}
 bool call(unsigned entry)noexcept {
  if(!good())return false;switch(entry){
  case 0x535a3:absorb(canonical_sustain_control::process(entry,r,this->original,this->writes),entry);break;case 0x53697:remaining(entry);break;
  case 0x519b0:return true;case 0x519b4:absorb(canonical_ordinary_controls::process(0x519b5,r,this->original,this->writes),entry);break;
  case 0x4f731:case 0x4f735:case 0x4f748:case 0x4f759:case 0x4f741:case 0x4f75d:case 0x4f744:case 0x4f766:case 0x4f76a:case 0x4f77e:case 0x4f790:case 0x4f776:case 0x4f795:case 0x4f779:lfo(entry);break;
  case 0x4fc3d:case 0x4fc40:this->remap1BD();r.y0=wave_cache::transfer(r.a);r.a=wrap(0x46a91*q+32*I(r.y0));if(!this->interpolate())break;if(entry==0x4fc3d)put(at(1,-6),wave_cache::transfer(r.a));else sy(at(4,-6),wave_cache::transfer(r.a));break;
  case 0x4fc65:case 0x4fc56:this->remap1BD();this->bipolar1B5();put(at(1,entry==0x4fc65?7:2),wave_cache::transfer(r.a));break;
  case 0x4fc91:case 0x4ff05:case 0x4ff08:case 0x4ff15:case 0x504fd:this->curve(0x1c2);if(entry==0x4ff08)sy(at(4,0x1a),wave_cache::transfer(r.a));else put(at(1,entry==0x4fc91?0xb:entry==0x4ff05?0x1a:entry==0x4ff15?0x1d:0x2d),wave_cache::transfer(r.a));break;
  case 0x50291:r.a=wrap(0x46c98*q+16*I(r.y0));if(this->interpolate())put(at(1,0x23),wave_cache::transfer(r.a));break;
  case 0x504b3:sy(at(4,0x28),wave_cache::transfer(r.a));absorb(canonical_effect_controls::process(0x504b8,r,this->original,this->writes),entry);break;
  case 0x4fbd1:keyFollow();break;
  default:return Base::call(entry);}
  return good();
 }
};
// Actual raw64..95 full-State adapters. Sustain64, mono94 and their scans are
// composed from their existing owners. LFO rate/table and keyfollow leaves use
// investigator099's qualified2F1/4FF9F; shared basis is investigator098's actual
// 4F5BE. R1/R4 offsets left by lane1 wave/keyfollow/contour edits are returned
// literally, not normalized to guessed part contexts. No successful missing
// callback, waveform, phase/history, table, stack or event-time state exists.
// Calls is copyable/value-owned and commits with registers/journal on success.
// Fixed caller-owned storage; no allocation. The caller supplies actual State,
// ordinary scaling/convergent rounding, backing RAM and live timing/flags.
template<class Read,class Writes,class Calls>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,Calls& calls)noexcept {
 if(!supports(entry))return {Status::unsupportedEntry,entry};for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return {Status::invalidInput,entry};if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput,entry};auto next=registers;auto pending=writes;auto actual=calls;Machine<Read,Writes,Calls> machine{read,pending,next,actual};machine.call(entry);const auto result=machine.result();if(!result)return result;registers=next;writes=pending;calls=actual;return result;
}
template<class Read,class Writes=Journal>Result process(unsigned entry,Registers& r,const Read& read,Writes& writes)noexcept {Reject calls;return canonical_controllers64::process(entry,r,read,writes,calls);}
namespace adapter {struct Bank {template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes)const noexcept{return supports(entry)&&bool(canonical_controllers64::process(entry,r,read,writes));}};}
using ReceiverCalls=adapter::Bank;
}

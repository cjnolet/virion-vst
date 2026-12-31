#pragma once
#include "ti2_canonical_activation.hpp"
#include "ti2_canonical_budget_primitives.hpp"
#include "ti2_canonical_bus.hpp"
#include "ti2_shared_noise_owner.hpp"

namespace virion::ti2::canonical_voice_initialization {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;using ReturnStack=canonical_registers::ReturnStack;using LoopAddress=std::optional<unsigned>;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedEntry,unsupportedCall,missingContext};
struct Result {Status status=Status::applied;unsigned endpoint=0;explicit operator bool()const noexcept{return status==Status::applied;}};
struct Reject {template<class Read,class Writes>Status operator()(unsigned,Registers&,const Read&,Writes&)const noexcept{return Status::unsupportedCall;}};
template<class Read,class Writes,class Calls>class Machine:public canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::low;using Base::q;
 Calls& calls;Result issue{};ReturnStack actualStack{};bool stackKnown=false;LoopAddress actualLoopAddress;
 Machine(const Read& read,Writes& writes,Registers& registers,Calls& calls):Base{read,writes,registers},calls(calls){}
 // Context is authenticated at the public entry; each actual software JSR
 // contributes its recovered return PC.  Tail jumps contribute no SSH word.
 void setContext(const ReturnStack* stack,LoopAddress la)noexcept {if((stack&&!stack->valid())||(la&&*la>0xffffffu)){issue={Status::invalidInput,0};return;}if(stack){actualStack=*stack;stackKnown=true;}actualLoopAddress=la;}
 template<class Function>bool within(unsigned returned,Function&& function)noexcept {
  if(!good())return false;if(!stackKnown)return function();if(actualStack.size==63){issue={Status::invalidInput,returned};return false;}
  for(unsigned i=actualStack.size;i>0;--i)actualStack.top[i]=actualStack.top[i-1];actualStack.top[0]=returned;++actualStack.size;const bool accepted=function();--actualStack.size;for(unsigned i=0;i<actualStack.size;++i)actualStack.top[i]=actualStack.top[i+1];return accepted;
 }
 Result result()const noexcept {using S=linked_shrink::Status;const auto s=this->status;if(s==S::applied)return issue;return {s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::capacity?Status::capacity:Status::invalidInput};}
 bool good()const noexcept{return bool(result());}
 static Word high(I value)noexcept{return stored(unsigned(std::uint64_t(value)>>24));}
 void leftA(unsigned n)noexcept{r.a=wrap(I(std::uint64_t(r.a)<<(n&63u)));}
 void leftB(unsigned n)noexcept{r.b=wrap(I(std::uint64_t(r.b)<<(n&63u)));}
 void macImmediate(Word value,unsigned n)noexcept{r.a=wrap(r.a+2*I(value)*(I(1)<<(23-n)));}
 auto reader()noexcept{return [&](Space area,unsigned address)->std::optional<Word>{if(!good())return {};const auto key=canonical_bus::key(area,address);if(!key){this->status=linked_shrink::Status::invalidAddress;return {};}auto value=this->writes.latest(*key);if(!value)value=this->original(area,address);if(!value||!wave_cache::word(*value)){this->status=linked_shrink::Status::missingWord;return {};}return value;};}
 void loadY3()noexcept{r.y1=get(3);r.y0=y(3);}
 bool external(unsigned entry)noexcept {if(!good())return false;const auto read=reader();Status returned;
  if constexpr(std::is_invocable_v<Calls&,unsigned,Registers&,const decltype(read)&,Writes&,const ReturnStack*,LoopAddress>){if(!stackKnown||!actualLoopAddress){issue={Status::missingContext,entry};return false;}returned=calls(entry,r,read,this->writes,&actualStack,actualLoopAddress);}
  else if constexpr(std::is_invocable_v<Calls&,unsigned,Registers&,const decltype(read)&,Writes&,const ReturnStack*>){if(!stackKnown){issue={Status::missingContext,entry};return false;}returned=calls(entry,r,read,this->writes,&actualStack);}
  else returned=calls(entry,r,read,this->writes);
  if(returned!=Status::applied)issue={returned,entry};return good();}

 bool literalRts(unsigned entry)noexcept {const auto opcode=get(entry);if(!good())return false;return bits(opcode)==0xc?true:external(entry);}
 bool interpolate()noexcept {
  if(!good())return false;const auto status=canonical_budget::process(canonical_budget::Entry::interpolate1A8,r,this->original,this->writes);using S=canonical_budget::Status;
  if(status!=S::applied)issue={status==S::missingWord?Status::missingWord:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::capacity?Status::capacity:Status::invalidInput,0x1a8};return good();
 }
 void remap1BD()noexcept{r.x0=0x7e0000;const bool nonnegative=r.a>=I(r.x0)*q;r.a=wrap(r.a-I(r.x0)*q);if(nonnegative)leftA(1);r.a=wrap(r.a+I(r.x0)*q);}
 void bipolar1B5()noexcept{r.x0=0x400000;r.a=wrap(r.a-I(r.x0)*q);leftA(1);}
 void velocity1B9()noexcept{r.y0=wave_cache::transfer(r.a);macImmediate(r.y0,7);macImmediate(r.y0,14);}
 void curve(unsigned entry)noexcept {
  if(entry==0x233||entry==0x238)velocity1B9();else remap1BD();
  r.y0=wave_cache::transfer(r.a);r.a=I(entry==0x1cc?0x48481:entry==0x1c2?0x4847d:0x46d05)*q;macImmediate(r.y0,entry==0x1cc?21:entry==0x1c2?20:18);if(!interpolate())return;
  if(entry==0x238){r.b=I(wave_cache::transfer(r.a))*q;r.a=I(r.y0)*q;r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);r.b=dsp_lab::runtime::detail::floorShiftI64<1>(r.b);r.a=wrap(r.a+r.b);r.b=dsp_lab::runtime::detail::floorShiftI64<1>(r.b);r.a=wrap(r.a+r.b);}
 }
 void seed922()noexcept {
  r.r[2]=0x4c000;r.m[2]=3;
  // The last two input cells are overwritten before their first read. These
  // scratch slots do not assert values for unknown canonical RAM.
  std::array<Word,4> cells{{get(0x4c000),get(0x4c001),0,0}};shared_noise::FilterSeedReturn returned;
  const auto store=[&](unsigned index,Word value)noexcept{put(0x4c000+index,value);return this->status==linked_shrink::Status::applied;};
  const auto value=shared_noise::randomizeFilterSeedWith(cells,store,&returned);if(!value){if(good())issue={Status::invalidInput,0x922};return;}
  r.a=returned.accumulator;r.b=I(returned.b)*q;r.r[2]=0x4c000+returned.next;sy(0x46ac3,high(r.a));r.m[2]=r.m[1];
 }
 void phase4FE7E()noexcept{r.a=I(get(0x4c000))*q;r.x0=get(0x4c001);r.a=wrap(r.a+I(r.x0)*q);put(0x4c000,high(r.a));sy(0x46ac3,high(r.a));}
 void oscillator4FA95()noexcept {
  r.r[5]=bits(get(at(0,0x2b)));r.a=I(get(at(1,0xf)))*q;r.x0=0;put(at(5,2),r.x0);put(at(5,3),r.x0);if(!r.a||!good())return;bipolar1B5();r.a=wrap(-r.a);r.x0=0x400000;put(at(5,0),r.x0);put(at(5,5),wave_cache::transfer(r.a));
 }
 void resetPitch4FB6C()noexcept {
  r.b=I(get(0x49238))*q;if(r.b<=0||!good())return;oscillator4FA95();r.x0=0;
  put(at(0,0x23),r.x0);put(at(0,0x18),r.x0);sy(at(0,0x18),r.x0);put(at(0,0x19),r.x0);sy(at(0,0x19),r.x0);put(at(0,0x1e),r.x0);sy(at(0,0x1e),r.x0);put(at(0,0x15),r.x0);sy(at(0,0x15),r.x0);put(at(0,0x16),r.x0);sy(at(0,0x16),r.x0);r.x0=y(at(4,0xc));sy(at(0,0x23),r.x0);r.a=I(get(at(1,0xf)))*q;r.x0=0x7fffff;if(!r.a||!good())return;put(at(0,0x1a),r.x0);bipolar1B5();sy(at(0,0x20),wave_cache::transfer(r.a));r.x0=0x400000;put(at(0,0x17),r.x0);put(at(0,0x1d),r.x0);
 }
 void velocity5047A()noexcept {
  r.r[2]=bits(y(2));r.b=I(get(at(1,0x2c)))*q;const bool positive=r.b>=0;r.a=I(0x7f0000)*q;r.x0=wave_cache::transfer(r.b);if(positive)r.a=wrap(r.a-r.b);r.a=wrap(r.a+2*I(r.y0)*r.x0);curve(0x238);put(at(2,0x23),wave_cache::transfer(r.a));r.b=I(get(0x49238))*q;loadY3();if(r.b<=0||!good())return;r.x0=y(0x17);put(at(2,0x2a),r.x0);
 }
 void filter4FE9A()noexcept {
  r.r[2]=bits(y(2));r.n[2]=0x11;
  const auto lane=[&](bool second){r.b=I(second?get(at(1,0x19)):y(at(4,0x19)))*q;const bool positive=r.b>=0;r.a=I(0x7f0000)*q;r.x0=wave_cache::transfer(r.b);r.b=I(r.y1)*q;if(positive)r.a=wrap(r.a-I(r.x0)*q);r.a=wrap(r.a+2*I(r.y0)*r.x0);if(!second)step(2,int(r.n[2]));r.x0=y(at(4,0x22));r.b=wrap(r.b-I(r.x0)*q);r.x0=get(at(1,-8));r.b=wrap(r.b+2*I(r.x0)*(I(1)<<22));r.x1=y(at(4,second?0x14:0x15));r.x0=wave_cache::transfer(r.b);r.b=wrap(2*I(r.x1)*r.x0);leftB(1);if(second)r.x0=0;put(r.r[2],wave_cache::transfer(r.a));step(2,1);put(r.r[2],wave_cache::transfer(r.b));step(2,1);};
  lane(false);lane(true);r.b=I(get(0x49238))*q;if(r.b<=0||!good())return;for(unsigned i=0;i<10&&good();++i){put(r.r[2],r.x0);step(2,1);}
 }
 void clear50363()noexcept{r.r[2]=bits(y(2));r.n[2]=0x21;r.b=I(get(0x49238))*q;r.x0=0;if(r.b<=0||!good())return;step(2,int(r.n[2]));put(r.r[2],r.x0);step(2,1);put(r.r[2],r.x0);step(2,1);}
 void envelope(unsigned entry)noexcept {
  r.r[2]=at(0,stored(r.n[0]));r.b=I(get(0x49238))*q;if(entry==0x4f3cf)r.x0=0x1000;if(r.b<0||!good())return;r.a=0;step(2,1);const int offset=entry==0x4f3cf?-0x40:entry==0x4f3dc?-0x3a:entry==0x4f3e8?-0x34:-0x2e;r.r[5]=at(1,offset);put(r.r[2],stored(r.r[5]));sy(r.r[2],wave_cache::transfer(r.a));step(2,-1);if(r.b<=0||!good())return;put(r.r[2],entry==0x4f3cf?r.x0:wave_cache::transfer(r.a));
 }
 void matrixC79()noexcept {
  r.a=I(get(at(1,0xb2)))*q;if(!r.a||!good())return;constexpr std::array<unsigned,6> fields{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}},continuations{{0x51b11,0x51b23,0x51b35,0x51b63,0x51b75,0x51b87}};
  for(unsigned i=0;i<6&&good();++i){r.r[2]=bits(get(at(1,int(fields[i]))));r.a=I(stored(r.r[2]))*q;r.r[5]=continuations[i];if(r.a&&!within(std::array<unsigned,6>{{0xc83,0xc89,0xc8f,0xc95,0xc9b,0xca1}}[i],[&](){return call(r.r[2]);}))return;}
  r.a=I(y(at(4,0xb2)))*q;r.r[2]=bits(y(2));if(!r.a||!good())return;for(unsigned i=0;i<7&&good();++i){r.x0=y(7+i);put(at(2,int(0x2b+i)),r.x0);}
 }
 bool call(unsigned entry)noexcept {
  if(!good())return false;switch(entry){
   case 0x101:return true;case 0x1a8:return interpolate();case 0x1b4:remap1BD();bipolar1B5();break;case 0x1b5:bipolar1B5();break;case 0x1b9:velocity1B9();break;case 0x1bd:remap1BD();break;case 0x1c2:case 0x1cc:case 0x233:case 0x238:curve(entry);break;
   case 0x922:seed922();break;case 0x4fe89:r.r[5]=bits(y(2));seed922();put(at(5,0xe),high(r.a));break;case 0x4fe7e:phase4FE7E();break;case 0x4fb8c:phase4FE7E();r.x0=y(0x46ac3);put(at(0,0x1a),r.x0);phase4FE7E();r.x0=y(0x46ac3);sy(at(0,0x20),r.x0);break;
   case 0x4fa95:oscillator4FA95();break;case 0x4fb6c:resetPitch4FB6C();break;case 0x5047a:velocity5047A();break;case 0x4fe9a:filter4FE9A();break;case 0x50363:clear50363();break;case 0x4f3cf:case 0x4f3dc:case 0x4f3e8:case 0x4f3f4:envelope(entry);break;case 0xc79:matrixC79();break;
   case 0x53104:case 0x50c42:case 0x50b3c:return literalRts(entry);
   default:return external(entry);
  }return good();
 }
};
// Native original entry bodies. Unsupported nested source/model callbacks are
// explicit; caller register, journal and dependency state commit together.
template<class Read,class Calls,class Writes=Journal>Result process(unsigned entry,Registers& registers,const Read& read,Writes& writes,Calls& calls,const ReturnStack* stack=nullptr,LoopAddress la=std::nullopt)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return {Status::invalidInput};
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=registers;auto pending=writes;auto actual=calls;Machine<Read,Writes,Calls> machine{read,pending,returned,actual};machine.setContext(stack,la);machine.call(entry);const auto result=machine.result();if(!result)return result;registers=returned;writes=pending;calls=actual;return result;
}
} // namespace virion::ti2::canonical_voice_initialization

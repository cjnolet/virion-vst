#pragma once
#include "ti2_canonical_key_reset.hpp"
#include "ti2_canonical_allocation.hpp"
#include "ti2_canonical_cb4.hpp"
namespace virion::ti2::canonical_program_lifecycle {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using Journal=program_context::Journal;
enum class Entry:unsigned {stop541FE=0x541fe,publish5423A=0x5423a,mode54270=0x54270,clone5427A=0x5427a,globals542AA=0x542aa,link542FF=0x542ff,cache5432C=0x5432c,stopAll543B2=0x543b2,panic53629=0x53629,single561EC=0x561ec,stop535F1=0x535f1,physical535F5=0x535f5,gate535C2=0x535c2,reset50C85=0x50c85,reset50BA0=0x50ba0,reset50EF5=0x50ef5,reset505D0=0x505d0,reset509A6=0x509a6,reset5076D=0x5076d};
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,invalidChain,unsupportedCall,missingStack};
struct Result {Status status=Status::applied;unsigned missingEntry=0;explicit operator bool()const noexcept{return status==Status::applied;}};
using ReturnStack=canonical_registers::ReturnStack;
struct RejectCalls{template<class Read,class Writes>bool operator()(unsigned,Registers&,const Read&,Writes&)const noexcept{return false;}};
namespace detail {
inline Status convert(canonical_release::Status status)noexcept{
 switch(status){case canonical_release::Status::applied:return Status::applied;case canonical_release::Status::missingWord:return Status::missingWord;case canonical_release::Status::invalidAddress:return Status::invalidAddress;case canonical_release::Status::unsupportedAddressing:return Status::unsupportedAddressing;case canonical_release::Status::capacity:return Status::capacity;case canonical_release::Status::invalidChain:return Status::invalidChain;default:return Status::invalidInput;}
}
template<class Read,class Writes,class Calls>struct Visit:canonical_key_reset::detail::Visit<Read,Writes>{
 using Base=canonical_key_reset::detail::Visit<Read,Writes>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::put;using Base::get;using Base::at;using Base::give;using Base::take;using Base::bits;using Base::word;using Base::transfer;using Base::context;const Calls& calls;const ReturnStack* stack=nullptr;bool missingStack=false,listStop=false;unsigned missingEntry=0;
 std::optional<unsigned> actualLoopAddress;
 Visit(const Read& read,Writes& output,Registers& registers,const Calls& actualCalls,const ReturnStack* actualStack,std::optional<unsigned> loopAddress=std::nullopt)noexcept:Base{read,output,registers},calls(actualCalls),stack(actualStack),actualLoopAddress(loopAddress){}
 bool external(unsigned entry)noexcept{if(status!=canonical_release::Status::applied)return false;if(!calls(entry,r,original,writes)){missingEntry=entry;return false;}return true;}
 bool allocate()noexcept{
  const auto result=canonical_allocation::process(canonical_allocation::Entry::linked53B71,r,original,writes);
  switch(result){case linked_shrink::Status::applied:return true;case linked_shrink::Status::missingWord:status=canonical_release::Status::missingWord;break;case linked_shrink::Status::capacity:status=canonical_release::Status::capacity;break;case linked_shrink::Status::invalidAddress:status=canonical_release::Status::invalidAddress;break;case linked_shrink::Status::unsupportedAddressing:status=canonical_release::Status::unsupportedAddressing;break;default:status=canonical_release::Status::invalidInput;break;}return false;
 }
 bool reset(unsigned entry)noexcept{
  r.x0=entry==0x505d0?-0x800000:0;
  const auto sx=[&](int offset){put(at(1,offset),r.x0);};const auto sy=[&](int offset){Base::store(Space::y,at(4,offset),r.x0);};
  switch(entry){
  case 0x50c85:sx(0x58);break;
  case 0x50ba0:sx(0x4a);sx(0x4f);sy(0x4f);sx(0x50);sy(0x50);break;
  case 0x50ef5:sy(0x64);Base::store(Space::y,at(4,0x6f),word(r.r[1]));sx(0x6c);sx(0x6d);sx(0x6e);sx(0x6f);sy(0x7f);Base::store(Space::y,at(4,0x8a),word(r.r[1]));sx(0x87);sx(0x88);sx(0x89);sx(0x8a);sx(0x8f);sy(0x8f);break;
  case 0x505d0:sy(0x2e);sy(0x2f);sy(0x30);sy(0x31);break;
  case 0x509a6:for(int offset:{0x39,0x3a,0x3b,0x3c,0x3f,0x40,0x41,0x42}){sx(offset);sy(offset);}break;
  case 0x5076d:sx(0x35);sy(0x35);sx(0x36);sy(0x36);break;
  default:missingEntry=entry;return false;
  }return status==canonical_release::Status::applied;
 }
 bool partStop(bool resetHeads)noexcept{
  if(resetHeads&&(!Base::heads()||!Base::clear()))return false;r.r[0]=0x50;r.n[0]=0x32;r.x0=-0x10000;r.a=I(word(r.r[1]))*q;r.x1=x(0x49236);if(status!=canonical_release::Status::applied)return false;if(r.x1<1||r.x1>55){status=canonical_release::Status::invalidInput;return false;}const unsigned count=unsigned(r.x1);
  for(unsigned i=0;i<count&&status==canonical_release::Status::applied;++i){r.x1=x(at(0,0x2c));if(r.a==I(r.x1)*q){r.b=I(get(Space::y,at(0,0x2c)))*q;if(r.b!=0x50000*q){if(r.b>I(r.x0)*q)r.b=I(r.x0)*q;Base::store(Space::y,at(0,0x2c),transfer(r.b));}}Base::step(0,int(r.n[0]));}return status==canonical_release::Status::applied;
 }
 bool partGate()noexcept{
  put(3,r.y1);Base::store(Space::y,3,r.y0);r.r[0]=0x50;r.n[0]=0x32;r.b=I(x(0x49236))*q;r.a=0;r.x0=word(r.r[1]);r.x1=0x50000;if(status!=canonical_release::Status::applied)return false;if(r.b<q||r.b>55*q){status=canonical_release::Status::invalidInput;return false;}const unsigned count=unsigned(transfer(r.b));
  for(unsigned i=0;i<count&&status==canonical_release::Status::applied;++i){r.b=I(x(at(0,0x2c)))*q;if(r.b==I(r.x0)*q){r.b=I(get(Space::y,at(0,0x2c)))*q;if(r.b==I(r.x1)*q)r.b-=I(r.x1)*q;if(r.b>0)r.a=I(r.x0)*q;}Base::step(0,int(r.n[0]));}
  if(!r.a){r.a=I(x(at(1,0x117)))*q;r.x0=-0x10000;if(r.a<=0){put(at(1,0x117),r.x0);if(!partStop(true))return false;}}
  r.y1=x(3);r.y0=get(Space::y,3);return status==canonical_release::Status::applied;
 }
 bool cb4()noexcept{
  const auto actual=[&](unsigned entry,Registers& state,const auto& read,auto& journal){return calls(entry,state,read,journal);};
  const auto result=canonical_cb4::process(r,original,writes,actual);if(result==canonical_cb4::Status::applied)return true;if(result==canonical_cb4::Status::unsupportedCall){missingEntry=0xcb4;return false;}status=result==canonical_cb4::Status::missingWord?canonical_release::Status::missingWord:result==canonical_cb4::Status::capacity?canonical_release::Status::capacity:result==canonical_cb4::Status::unsupportedAddressing?canonical_release::Status::unsupportedAddressing:canonical_release::Status::invalidInput;return false;
 }
 bool flush()noexcept{
  // 52044 has serialized the outer SSH words and emptied SP. The subsequent
  // JSR51AA9 contributes only561F5; REP serialization leaves LA unchanged.
  ReturnStack flushEntry;flushEntry.size=1;flushEntry.top[0]=0x561f5;
  const auto actual=[&](unsigned entry,Registers& state,const auto& read,auto& journal,const ReturnStack* reached=nullptr){
   const auto receiver=[&](unsigned target,Registers& current,const auto& input,auto& pending,const ReturnStack* receiverStack){return canonical_registers::callReceiver(calls,target,current,input,pending,receiverStack,0x51ac8);};
   if(entry==0xcb4)return canonical_cb4::process(state,read,journal,receiver,reached)==canonical_cb4::Status::applied;
   return canonical_registers::callReceiver(calls,entry,state,read,journal,reached,0x51ac8);
  };
  const auto result=canonical_note_flush_state::process(r,original,writes,actual,&flushEntry,actualLoopAddress);if(result==canonical_note_flush_state::Status::applied)return true;if(result==canonical_note_flush_state::Status::unsupportedCall){missingEntry=0xcb4;return false;}status=result==canonical_note_flush_state::Status::missingWord?canonical_release::Status::missingWord:result==canonical_note_flush_state::Status::capacity?canonical_release::Status::capacity:result==canonical_note_flush_state::Status::unsupportedAddressing?canonical_release::Status::unsupportedAddressing:canonical_release::Status::invalidInput;return false;
 }
 bool single(bool fromPublish)noexcept{
  if(!stack){missingStack=true;return false;}const unsigned extra=(fromPublish?1u:0u)+(listStop?1u:0u),depth=stack->size+extra;if(depth>63){status=canonical_release::Status::invalidInput;return false;}
  r.x0=x(0x54132);put(0x561eb,r.x0);if(!Base::part(canonical_part_context::Entry::part257))return false;
  r.r[5]=0x52034;r.r[2]=0x561f3;r.x0=Word(depth);put(0x52032,Word(depth));if(fromPublish)give(5,0x54255);if(listStop)give(5,0x543cd);for(unsigned i=0;i<stack->size&&status==canonical_release::Status::applied;++i)give(5,word(stack->top[i]));put(0x52033,word(r.r[5]));if(!flush())return false;
  r.r[5]=bits(x(0x52033));r.r[2]=0x561f7;r.x0=x(0x52032);Base::step(5,-1);if(r.x0<0||r.x0>63){status=canonical_release::Status::invalidInput;return false;}for(unsigned i=0;i<unsigned(r.x0)&&status==canonical_release::Status::applied;++i){(void)x(r.r[5]);Base::step(5,-1);}
  r.x0=x(0x561eb);put(0x54132,r.x0);r.a=I(x(at(1,0x95)))*q;r.b=I(get(Space::y,at(4,0x99)))*q;if(r.a&&r.b&&!partStop(true))return false;r.a=I(get(Space::y,at(4,0x118)))*q;r.x0=0x50000;if(r.a==I(r.x0)*q&&!partGate())return false;
  r.r[6]=0x1f4e;r.y0=0xe2;if(!allocate())return false;r.r[4]=bits(get(Space::y,0));r.r[2]=bits(r.y1);Base::store(Space::y,0x34,r.y1);r.r[0]=bits(get(Space::y,at(4,0x9e)));for(unsigned i=0;i<bits(r.y0)&&status==canonical_release::Status::applied;++i){r.x0=take(0);give(2,r.x0);}
  r.y0=0x2d2;if(!allocate())return false;r.a=I(r.y1)*q;r.b=I(x(0))*q;r.a+=0x40*q;r.b-=0x40*q;r.r[2]=bits(r.y1);r.r[0]=bits(transfer(r.b));for(unsigned i=0;i<bits(r.y0)&&status==canonical_release::Status::applied;++i){r.x0=take(0);give(2,r.x0);}r.r[1]=bits(transfer(r.a));if(!Base::part(canonical_part_context::Entry::part1D6))return false;put(0,word(r.r[1]));Base::store(Space::y,0,word(r.r[4]));put(0x1f76,word(r.r[1]));r.y1=get(Space::y,0x34);put(at(1,0x9d),r.y1);Base::store(Space::y,at(4,0x9e),r.y1);
  r.a=I(x(0x1f3a))*q-0x100000*q+0x48469*q;r.r[2]=bits(transfer(r.a));r.x0=x(0x54132);put(at(1,0x126),r.x0);r.x0=x(r.r[2]);put(r.r[2],word(r.r[1]));r.a=I(get(Space::y,0x48468))*q;r.x1=word(r.r[1]);if(r.a==I(r.x0)*q)r.a=I(r.x1)*q;Base::store(Space::y,0x48468,transfer(r.a));r.a=I(x(0x4994e))*q;if(r.a==I(r.x0)*q)r.a=I(r.x1)*q;put(0x4994e,transfer(r.a));r.x0=0;put(at(1,0x118),0);if(!Base::heads())return false;
  for(unsigned entry:{0x50c85u,0x50ba0u,0x50ef5u,0x505d0u,0x509a6u,0x5076du})if(!reset(entry))return false;return status==canonical_release::Status::applied;
 }
 bool mode()noexcept{r.a=I(x(at(1,3)))*q;r.x0=0x50000;r.x1=0x40000;if(r.a<I(r.x0)*q)return status==canonical_release::Status::applied;const bool same=r.a==I(r.x0)*q;if(same)r.a=I(r.x1)*q;r.x1=0x10000;if(!same)r.a=I(r.x1)*q;put(at(1,3),transfer(r.a));return status==canonical_release::Status::applied;}
 bool cache()noexcept{
  r.a=0;r.r[1]=0x1f38;for(unsigned i=0;i<63&&status==canonical_release::Status::applied;++i)give(1,0);r.y0=0x3f;r.r[6]=0x1f4e;if(!allocate())return false;r.b=I(x(0x54132))*q;r.x0=0x1f38;if(!r.b)r.b=I(r.x0)*q;put(0x54132,r.y1);put(0x54133,r.y1);r.r[1]=bits(transfer(r.b));return status==canonical_release::Status::applied;
 }
 bool clone()noexcept{
  if(!context(canonical_program_context::Entry::load5430B)||!context(canonical_program_context::Entry::save54342)||!cache())return false;
  constexpr std::array<unsigned,14> source{{2,0x21,0x1d,0x1f,0xa,0x23,0x24,0x26,0x28,0x28,0x2b,0x2e,0x31,0x34}},target{{0x1f3a,0x1f59,0x1f55,0x1f57,0x1f42,0x1f5b,0x1f5c,0x1f5e,0x1f60,0x1f61,0x1f63,0x1f66,0x1f69,0x1f6c}};
  for(unsigned i=0;i<source.size()&&status==canonical_release::Status::applied;++i){if(i!=9)r.x0=x(at(1,int(source[i])));put(target[i],r.x0);}return status==canonical_release::Status::applied;
 }
 bool globals()noexcept{r.y0=x(0x1f5e);r.r[6]=0x1f4e;if(!allocate())return false;r.a=I(r.y1)*q;r.x0=x(0x1f5c);r.a-=I(r.x0)*q;put(0x1f5d,r.y1);put(0x1f5f,transfer(r.a));return status==canonical_release::Status::applied;}
 bool link()noexcept{r.y1=x(0x54132);r.a=I(x(0x54131))*q;put(0x54131,r.y1);put(0x1f39,transfer(r.a));r.r[2]=bits(transfer(r.a));if(r.a)put(at(2,0),r.y1);return status==canonical_release::Status::applied;}
 bool publish()noexcept{
  r.x0=0x80000;put(0x1f3b,r.x0);put(0x550a3,r.x0);r.b=I(x(0x5412f))*q+q;put(0x5412f,transfer(r.b));r.y1=x(0x546a5);put(0x1f50,r.y1);put(0x1f51,r.y1);r.a=I(x(0x1f5d))*q;if(!r.a&&!globals())return false;r.a=I(x(0x1f3a))*q;if(r.a>=0x100000*q&&!single(true))return false;return link()&&context(canonical_program_context::Entry::save54342);
 }
 bool stop()noexcept{return mode()&&clone()&&publish();}
 bool stopAll()noexcept{
  put(0x54137,word(r.r[1]));r.x0=x(0x54131);put(0x54138,r.x0);
  for(unsigned visits=0;visits<1024&&status==canonical_release::Status::applied;++visits){r.a=I(x(0x54138))*q;r.r[1]=bits(transfer(r.a));if(!r.a)return status==canonical_release::Status::applied;if(!context(canonical_program_context::Entry::select113))return false;r.x0=x(at(1,1));put(0x54138,r.x0);r.a=I(x(at(1,3)))*q;r.x0=0x60000;if(r.a>=I(r.x0)*q)continue;r.x0=0;put(at(1,0x11),0);r.a=I(x(at(1,3)))*q;r.x0=0x40000;if(r.a<=I(r.x0)*q)continue;listStop=true;const bool done=stop();listStop=false;if(!done)return false;}
  if(status==canonical_release::Status::applied)status=canonical_release::Status::invalidChain;return false;
 }
 bool panic()noexcept{r.b=I(get(Space::y,0x481a6))*q;if(status!=canonical_release::Status::applied)return false;if(r.b){r.b=I(0x5362b)*q;return true;}return Base::all()&&Base::clear()&&stopAll();}
 bool run(Entry entry)noexcept{
  switch(entry){case Entry::single561EC:return single(false);case Entry::stop535F1:return partStop(true);case Entry::physical535F5:return partStop(false);case Entry::gate535C2:return partGate();case Entry::reset50C85:case Entry::reset50BA0:case Entry::reset50EF5:case Entry::reset505D0:case Entry::reset509A6:case Entry::reset5076D:return reset(unsigned(entry));case Entry::stop541FE:return stop();case Entry::publish5423A:return publish();case Entry::mode54270:return mode();case Entry::clone5427A:return clone();case Entry::globals542AA:return globals();case Entry::link542FF:return link();case Entry::cache5432C:return cache();case Entry::stopAll543B2:return stopAll();case Entry::panic53629:return panic();}status=canonical_release::Status::invalidInput;return false;
 }
};
}
template<class Read,class Writes=Journal,class Calls=RejectCalls>Result process(Entry entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualStack=nullptr,std::optional<unsigned> actualLoopAddress=std::nullopt)noexcept{
 if((actualStack&&!actualStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return {Status::invalidInput,0};auto next=registers;auto pending=writes;detail::Visit<Read,Writes,Calls> visit{read,pending,next,calls,actualStack,actualLoopAddress};if(!visit.valid()||!visit.run(entry))return {visit.missingStack?Status::missingStack:visit.missingEntry?Status::unsupportedCall:detail::convert(visit.status),visit.missingEntry};registers=next;writes=pending;return {};
}
}

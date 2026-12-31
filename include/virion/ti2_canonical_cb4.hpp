#pragma once
#include "ti2_canonical_note_flush_state.hpp"
#include <type_traits>
namespace virion::ti2::canonical_cb4 {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;using Journal=program_context::Journal;using Status=canonical_note_flush_state::Status;using RejectCalls=canonical_note_flush_state::RejectCalls;
namespace detail {
template<class Read,class Writes,class Calls>struct Visit:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::get;using Base::put;using Base::store;using Base::at;using Base::step;using Base::give;using Base::bits;using Base::word;using Base::transfer;using Base::part;const Calls& calls;bool unsupported=false;unsigned depth=0;ReturnStack currentStack{};bool knownStack=false;
 Visit(const Read& read,Writes& output,Registers& registers,const Calls& actualCalls,const ReturnStack* actualEntryStack)noexcept:Base{read,output,registers},calls(actualCalls),knownStack(actualEntryStack!=nullptr){if(actualEntryStack)currentStack=*actualEntryStack;}
 static I shift(I value,unsigned n)noexcept{return dsp_lab::sign_extend((std::uint64_t(value)<<n)&0xffffffffffffffULL,56);}
 bool dispatch(unsigned entry)noexcept{if(status!=canonical_release::Status::applied)return false;if(entry==0x1f5)return route();if(entry==0x51b11||entry==0x51b23||entry==0x51b35||entry==0x51b47||entry==0x51b55||entry==0x51b63||entry==0x51b75||entry==0x51b87)return cached(entry);if(entry==0x101||entry==0x519b0||entry==0x519b1)return true;if(entry==0x519b2){put(r.r[2],transfer(r.a));return status==canonical_release::Status::applied;}if(!external(entry)){unsupported=true;return false;}return true;}
 bool external(unsigned entry)noexcept{
  if constexpr(std::is_invocable_r_v<bool,const Calls&,unsigned,Registers&,const Read&,Writes&,const ReturnStack*>)return calls(entry,r,original,writes,knownStack?&currentStack:nullptr);
  else return calls(entry,r,original,writes);
 }
 bool framed(unsigned entry,unsigned returnPC)noexcept{
  if(!knownStack)return call(entry);
  if(currentStack.size==63){status=canonical_release::Status::invalidInput;return false;}
  for(unsigned i=currentStack.size;i>0;--i)currentStack.top[i]=currentStack.top[i-1];currentStack.top[0]=returnPC;++currentStack.size;
  const bool done=call(entry);--currentStack.size;for(unsigned i=0;i<currentStack.size;++i)currentStack.top[i]=currentStack.top[i+1];return done;
 }
 bool call(unsigned entry)noexcept{if(depth>=64){status=canonical_release::Status::invalidChain;return false;}++depth;const bool result=dispatch(entry);--depth;return result;}
 static I wrap(I value)noexcept{return dsp_lab::sign_extend(std::uint64_t(value)&0xffffffffffffffULL,56);}
 bool advance(unsigned index,Word displacement)noexcept{
  if(status!=canonical_release::Status::applied)return false;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],displacement,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!next){status=canonical_release::Status::unsupportedAddressing;return false;}r.r[index]=*next;return true;
 }
 bool route()noexcept{
  r.r[4]=bits(get(Space::y,4));r.r[1]=bits(x(4));r.r[0]=r.r[1];r.a=I(x(0x55fe4))*q+0x201*q;put(0x55fe4,transfer(r.a));if(!advance(1,word(r.n[1]))||!part(canonical_part_context::Entry::part1D6))return false;r.n[0]=bits(get(Space::y,at(4,0xc1)));r.x0=x(at(1,0xc1));r.x1=x(0xb4f);r.y0=get(Space::y,5);if(!advance(0,word(r.n[0])))return false;r.a=I(x(at(0,0xd6)))*q;r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(x(at(0,0xd7))),56);r.a=shift(r.a,3);r.a=wrap(r.a-2*I(r.x1)*r.x0);r.a=wrap(r.a+2*I(r.y0)*r.x0);r.r[2]=bits(x(at(0,0xd5)));r.b=dsp_lab::runtime::detail::floorShiftI64<3>(r.a);if(r.b<0)r.a=0;put(at(0,0xd6),transfer(r.b));put(at(0,0xd7),word(unsigned(std::uint64_t(r.b)&0xffffffu)));r.r[0]=bits(x(r.r[2]));step(2,-1);r.y0=transfer(r.a);r.a=I(r.y0)*q;r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));return call(r.r[0]);
 }
 bool cached(unsigned entry)noexcept{
  unsigned field=0,first=0,count=3;
  switch(entry){case 0x51b11:field=0xb3;first=0;break;case 0x51b23:field=0xb5;first=3;break;case 0x51b35:field=0xb7;first=6;break;case 0x51b47:field=0xb9;first=9;count=1;break;case 0x51b55:field=0xba;first=10;count=1;break;case 0x51b63:field=0xbb;first=11;break;case 0x51b75:field=0xbd;first=14;break;case 0x51b87:field=0xbf;first=17;break;default:unsupported=true;return false;}
  r.x0=get(Space::y,at(4,int(field)));put(0xb4f,r.x0);r.y0=get(Space::y,5);store(Space::y,at(4,int(field)),r.y0);for(unsigned i=0;i<count&&status==canonical_release::Status::applied;++i){r.n[1]=first+i;if(!framed(0x1f5,entry+9+2*i))return false;}r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));r.a=I(get(Space::y,0xb4f))*q;return status==canonical_release::Status::applied;
 }
 bool run(unsigned entry)noexcept{if(entry!=0xcb4)return call(entry);return front();}
 bool front()noexcept{
  r.a=0;r.r[0]=0x481ab;for(unsigned i=0;i<20&&status==canonical_release::Status::applied;++i)give(0,0);r.a=I(r.y0)*q;r.x0=0x7e0000;put(4,word(r.r[1]));r.a-=I(r.x0)*q;if(r.a>=0)r.a=shift(r.a,1);store(Space::y,4,word(r.r[4]));r.a+=I(r.x0)*q;put(5,r.y0);store(Space::y,5,transfer(r.a));r.a=I(word(r.r[2]))*q;store(Space::y,0xb4f,word(r.r[2]));
  constexpr std::array<unsigned,6> fields{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf}},targets{{0x51b11,0x51b23,0x51b35,0x51b63,0x51b75,0x51b87}};
  for(unsigned i=0;i<fields.size()&&status==canonical_release::Status::applied;++i){r.x0=x(at(1,int(fields[i])));if(r.a==I(r.x0)*q&&!framed(targets[i],0xcc7+5*i))return false;}
  r.n[1]=3;bool found=false;
  for(unsigned i=0;i<20&&status==canonical_release::Status::applied;++i){r.x0=x(at(1,0xd5));if(r.a==I(r.x0)*q){found=true;break;}step(1,int(r.n[1]));}
  if(!found){r.r[2]=bits(get(Space::y,0xb4f));r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));r.r[0]=bits(x(r.r[2]));step(2,-1);r.y0=x(5);r.a=I(r.y0)*q;r.b=0;return call(r.r[0]);}
  if(!part(canonical_part_context::Entry::part1D6))return false;r.r[2]=bits(x(at(1,0xd5)));r.a=I(x(at(1,0xd6)))*q;r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(x(at(1,0xd7))),56);r.y1=get(Space::y,at(4,0xd5));r.y0=get(Space::y,5);r.a-=I(r.y1)*0x200000;r.a+=I(r.y0)*0x200000;
  r.a=I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({r.a,0})[0])*q;store(Space::y,at(4,0xd5),r.y0);put(at(1,0xd6),transfer(r.a));put(at(1,0xd7),word(unsigned(std::uint64_t(r.a)&0xffffffu)));r.a=shift(r.a,3);if(r.a<0)r.a=0;r.r[0]=bits(x(r.r[2]));step(2,-1);r.y0=transfer(r.a);r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));return call(r.r[0]);
 }
};
}
// Calls must execute actual cached-source continuations and final descriptor
// callbacks on this full register state; absent work rejects atomically.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualEntryStack=nullptr)noexcept{
 if(actualEntryStack&&!actualEntryStack->valid())return Status::invalidInput;auto next=registers;auto pending=writes;detail::Visit<Read,Writes,Calls> visit{read,pending,next,calls,actualEntryStack};if(!visit.valid()||!visit.run(entry))return visit.unsupported?Status::unsupportedCall:canonical_note_flush_state::detail::convert(visit.status);registers=next;writes=pending;return Status::applied;
}
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(Registers& registers,const Read& read,Writes& writes,const Calls& calls={},const ReturnStack* actualEntryStack=nullptr)noexcept{return canonical_cb4::process(0xcb4,registers,read,writes,calls,actualEntryStack);}
}

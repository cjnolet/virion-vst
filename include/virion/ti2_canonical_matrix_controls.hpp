#pragma once
#include "ti2_canonical_cb4.hpp"
#include "ti2_canonical_clock.hpp"
#include "ti2_canonical_ordinary_controls.hpp"
#include "ti2_matrix_word_source.hpp"
namespace virion::ti2::canonical_matrix_controls {
using Word=canonical_cb4::Word;using I=canonical_cb4::I;using Space=canonical_cb4::Space;using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;using LoopAddress=std::optional<unsigned>;using Status=canonical_cb4::Status;using Journal=canonical_cb4::Journal;using RejectCalls=canonical_cb4::RejectCalls;
inline constexpr std::array<unsigned,6> sourceEntries{{0x51b99,0x51b9e,0x51ba3,0x51ba8,0x51bad,0x51bb2}};
inline constexpr std::array<unsigned,6> sourceOffsets{{0,2,4,8,10,12}};
inline constexpr std::array<unsigned,6> cacheEntries{{0x51b11,0x51b23,0x51b35,0x51b63,0x51b75,0x51b87}};
inline constexpr std::array<unsigned,21> proceduralEntries{{0x51e0a,0x51e0d,0x51e10,0x51e13,0x51e16,0x51e19,0x51e1c,0x51e1f,0x51e27,0x51e2f,0x51e3b,0x51e45,0x51e4d,0x51e54,0x51e5b,0x51e62,0x51e66,0x51e6a,0x51e80,0x51e96,0x51ead}};
inline constexpr bool supports(unsigned entry)noexcept{
 for(unsigned candidate:sourceEntries)if(candidate==entry)return true;
 for(const auto&route:matrix_words::depthReceivers)if(route.callback==entry||entry==0x51cb9+5*route.route)return true;
 for(unsigned candidate:proceduralEntries)if(candidate==entry)return true;
 return entry==0x51bb7||entry==0x51bd9||entry==0x51c88||entry==0x51d2a||entry==0x51add||entry==0xc79||entry==0xc7d||entry==0x1e7||entry==0x1e9||entry==0x51dc0;
}
namespace detail{
template<class Read,class Writes,class Calls>struct Machine;
template<class Read,class Writes,class Calls>struct Services{
 const Calls&user;Machine<Read,Writes,Calls>*owner=nullptr;
 bool operator()(unsigned,Registers&,const Read&,Writes&,const ReturnStack*)const noexcept;
};
template<class Read,class Writes,class Calls>struct Machine:canonical_cb4::detail::Visit<Read,Writes,Services<Read,Writes,Calls>>{
 using Service=Services<Read,Writes,Calls>;using Base=canonical_cb4::detail::Visit<Read,Writes,Service>;
 using Base::r;using Base::q;using Base::status;using Base::original;using Base::writes;using Base::x;using Base::get;using Base::put;using Base::store;using Base::at;using Base::step;using Base::give;using Base::bits;using Base::word;using Base::transfer;using Base::part;using Base::wrap;using Base::shift;
 LoopAddress actualLoopAddress;
 Machine(const Read&read,Writes&writes,Registers&r,const Service&calls,const ReturnStack*stack,LoopAddress loopAddress):Base{read,writes,r,calls,stack},actualLoopAddress(loopAddress){}
 bool good()const noexcept{return status==canonical_release::Status::applied&&!this->unsupported;}
 static Word low(I a)noexcept{return word(unsigned(std::uint64_t(a)&0xffffffu));}
 static I masked(I a,unsigned mask)noexcept{return canonical_ordinary_controls::detail::Visit<Read,Writes>::andWord(a,mask);}
 static I half(I a)noexcept{return dsp_lab::runtime::detail::floorShiftI64<1>(a);}
 bool clock(unsigned entry)noexcept{if(!good())return false;canonical_clock::detail::IO<Read,Writes>io{original,writes};const bool okay=canonical_clock::detail::execute(entry,r,io,canonical_clock::RejectCalls{});using S=canonical_clock::Status;if(!okay||io.status!=S::applied){status=io.status==S::missingWord?canonical_release::Status::missingWord:io.status==S::capacity?canonical_release::Status::capacity:io.status==S::invalidAddress?canonical_release::Status::invalidAddress:canonical_release::Status::invalidInput;return false;}return good();}
 Word instruction(unsigned address)noexcept{if(address<0x20000||address>0xbffff){status=canonical_release::Status::invalidAddress;return 0;}return x(address);} // Actual shared external X/P mapping.
 bool retire()noexcept{
  r.r[5]=0x49951;r.n[5]=7;r.b=0;r.x0=word(r.r[1]);r.x1=word(r.r[2]);for(unsigned row=0;row<16&&good();++row){r.a=I(get(Space::y,at(5,2)))*q;if(r.a==I(r.x0)*q){r.a=I(get(Space::y,at(5,3)))*q;if(r.a==I(r.x1)*q){for(unsigned i=0;i<7&&good();++i){store(Space::y,r.r[5],transfer(r.b));step(5,1);}step(5,-int(r.n[5]));}}step(5,int(r.n[5]));}return good();
 }
 bool chooseSource()noexcept{
  r.a=wrap(I(0x481eb)*q+256*I(r.y0));r.x0=0x48212;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.r[2]=bits(transfer(r.a));r.r[2]=bits(get(Space::y,r.r[2]));put(4,word(r.r[1]));store(Space::y,4,word(r.r[4]));step(1,int(word(r.n[1])));step(2,1);r.y0=0;r.r[0]=bits(x(r.r[2]));r.a=0;store(Space::y,5,r.y0);put(at(1,0xb3),word(r.r[2]));put(at(1,0xb4),transfer(r.a));r.b=I(instruction(r.r[0]))*q;if(r.b==I(0x208400)*q){put(at(1,0xb3),transfer(r.a));put(at(1,0xb4),word(r.r[0]));}r.r[1]=bits(x(4));return good();
 }
 bool dynamicSources(bool conditional)noexcept{
  if(conditional){r.a=I(x(at(1,0xb2)))*q;if(!r.a)return good();}
  constexpr std::array<unsigned,6> fields{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
  constexpr std::array<unsigned,6> returns{{0xc83,0xc89,0xc8f,0xc95,0xc9b,0xca1}};
  for(unsigned i=0;i<6&&good();++i){r.r[2]=bits(x(at(1,int(fields[i]))));r.a=I(word(r.r[2]))*q;r.r[5]=cacheEntries[i];if(r.a&&!Base::framed(r.r[2],returns[i]))return false;}
  r.a=I(get(Space::y,at(4,0xb2)))*q;r.r[2]=bits(get(Space::y,2));if(!r.a)return good();for(unsigned i=0;i<7&&good();++i){r.x0=get(Space::y,7+i);put(at(2,int(0x2b+i)),r.x0);}return good();
 }
 bool sourceSummary()noexcept{
  r.x0=0;put(0x481a9,r.x0);put(0x481aa,r.x0);if(!Base::framed(0xc7d,0x51bdf))return false;r.x0=x(0x481a9);put(at(1,0xb2),r.x0);r.x0=x(0x481aa);store(Space::y,at(4,0xb2),r.x0);return good();
 }
 bool publishSource(bool mark)noexcept{
  if(mark)put(0x481a9,word(r.r[5]));r.a=0;r.r[0]=0x481ab;for(unsigned i=0;i<20&&good();++i)give(0,0);r.a=I(r.y0)*q;put(5,r.y0);r.a=masked(r.a,0xfffe00);put(4,word(r.r[1]));store(Space::y,4,word(r.r[4]));store(Space::y,5,transfer(r.a));return good()&&Base::call(r.r[5]);
 }
 bool procedural(unsigned entry)noexcept{
  if(instruction(entry)!=0x208400){this->unsupported=true;return false;}
  if(entry>=0x51e0a&&entry<=0x51e1c){const unsigned index=(entry-0x51e0a)/3;r.y0=get(Space::y,7+index);return publishSource(true);}
  switch(entry){
  case 0x51e1f:case 0x51e27:r.r[0]=bits(x(2));r.y0=get(entry==0x51e1f?Space::x:Space::y,at(0,0x2f));break;
  case 0x51e2f:r.r[0]=bits(x(2));r.x0=0x3c0000;r.a=wrap(I(x(at(0,0x2e)))*q-I(r.x0)*q);r.a=shift(r.a,1);r.y0=transfer(r.a);break;
  case 0x51e3b:r.r[0]=bits(get(Space::y,2));r.a=half(I(x(at(0,0xe)))*q);r.y0=transfer(r.a);break;
  case 0x51e45:r.a=I(get(Space::y,at(4,0x9a)))*q;r.x0=0x400000;r.a=wrap(r.a-I(r.x0)*q);r.y0=transfer(r.a);break;
  case 0x51e4d:case 0x51e54:case 0x51e5b:r.a=I(get(Space::y,0xb+(entry==0x51e4d?0:entry==0x51e54?1:2)))*q;r.x0=0x400000;r.a=wrap(r.a+I(r.x0)*q);r.y0=transfer(r.a);break;
  case 0x51e62:r.y0=0x147ae;break;case 0x51e66:r.y0=0xccccd;break;
  case 0x51e6a:case 0x51e80:case 0x51e96:case 0x51ead:{r.r[0]=bits(x(2));r.a=I(x(at(0,0x2e)))*q;if(entry!=0x51e6a){r.x0=entry==0x51e80?0x50000:entry==0x51e96?-0x50000:0x90000;r.a=wrap(r.a+I(r.x0)*q);}r.x0=0xf0000;r.a=masked(r.a,bits(r.x0));r.x0=0x48490;r.a=dsp_lab::runtime::detail::floorShiftI64<16>(r.a);r.a=wrap(r.a+I(r.x0)*q);r.r[0]=bits(transfer(r.a));if(entry==0x51e6a||entry==0x51e80)r.a=dsp_lab::runtime::detail::floorShiftI64<7>(I(x(r.r[0]))*q);else{r.x0=0x600000;r.y0=x(r.r[0]);r.a=dsp_lab::runtime::detail::floorShiftI64<4>(wrap(2*I(r.y0)*r.x0));}r.y0=transfer(r.a);break;}
  default:this->unsupported=true;return false;
  }return good()&&publishSource(true);
 }
 bool depth(unsigned route,unsigned cache)noexcept{
  r.a=I(x(0x481ab+route))*q;put(0x481ab+route,word(r.r[0]));r.x0=get(Space::y,at(4,int(cache)));r.n[1]=route;return depthCommon();
 }
 bool depthCommon()noexcept{
  put(0xb50,r.x0);if(r.a)return good();r.a=wrap(I(x(0x55fe4))*q+I(0x201)*q);put(0x55fe4,transfer(r.a));put(4,word(r.r[1]));store(Space::y,4,word(r.r[4]));r.r[0]=r.r[1];step(1,int(word(r.n[1])));if(!part(canonical_part_context::Entry::part1D6))return false;r.n[0]=bits(get(Space::y,at(4,0xc1)));r.a=I(r.y0)*q;if(!clock(0x1b4))return false;r.y0=transfer(r.a);r.x1=x(0xb50);r.x0=x(at(1,0xc1));step(0,int(word(r.n[0])));r.a=I(x(at(0,0xd6)))*q;r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(x(at(0,0xd7))),56);r.a=shift(r.a,3);r.a=wrap(r.a-2*I(r.x1)*r.x0);r.a=wrap(r.a+2*I(r.x1)*r.y0);put(at(1,0xc1),r.y0);r.r[2]=bits(x(at(0,0xd5)));r.b=I(word(r.r[2]))*q;if(!r.b)return good();r.b=dsp_lab::runtime::detail::floorShiftI64<3>(r.a);if(r.b<0)r.a=0;put(at(0,0xd6),transfer(r.b));put(at(0,0xd7),low(r.b));r.r[0]=bits(x(r.r[2]));step(2,-1);r.y0=transfer(r.a);r.a=I(r.y0)*q;r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));return good()&&Base::call(r.r[0]);
 }
 bool targetCommon()noexcept{
  put(0xb4f,r.x0);store(Space::y,5,r.y0);put(4,word(r.r[1]));store(Space::y,4,word(r.r[4]));r.r[0]=r.r[1];r.r[5]=r.r[4];step(1,int(word(r.n[1])));if(!part(canonical_part_context::Entry::part1D6))return false;r.n[0]=bits(get(Space::y,at(4,0xc1)));r.n[5]=r.n[0];store(Space::y,0xb50,word(r.r[1]));step(0,int(word(r.n[0])));step(5,int(word(r.n[5])));r.r[2]=bits(x(at(0,0xd5)));r.a=I(word(r.r[2]))*q;
  if(r.a){r.a=wrap(I(get(Space::y,at(5,0xd6)))*q-q);r.x0=0;store(Space::y,at(5,0xd6),transfer(r.a));if(r.a<=0){for(int field:{0xd5,0xd6,0xd7})put(at(0,field),r.x0);store(Space::y,at(5,0xd6),r.x0);r.y0=get(Space::y,at(5,0xd5));step(2,-1);give(2,r.y0);}else{r.a=I(x(at(0,0xd6)))*q;r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xffffffff000000ULL)|bits(x(at(0,0xd7))),56);r.x0=x(at(1,0xc1));r.x1=x(0xb4f);r.a=shift(r.a,3);r.a=wrap(r.a-2*I(r.x1)*r.x0);r.b=dsp_lab::runtime::detail::floorShiftI64<3>(r.a);if(r.b<0)r.a=0;put(at(0,0xd6),transfer(r.b));put(at(0,0xd7),low(r.b));r.y0=transfer(r.a);}r.r[0]=bits(x(r.r[2]));step(2,-1);r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));if(!Base::framed(0x51add,0x51d5c))return false;r.a=I(r.y0)*q;if(!Base::framed(r.r[0],0x51d5e))return false;}
  r.y0=get(Space::y,5);r.a=wrap(I(0x48213)*q+256*I(r.y0));r.x0=0x48292;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.r[2]=bits(transfer(r.a));r.r[2]=bits(get(Space::y,r.r[2]));r.y0=x(r.r[2]);step(2,1);store(Space::y,0xb4f,r.y0);r.r[0]=bits(x(4));r.r[5]=bits(get(Space::y,4));r.n[0]=3;r.n[5]=r.n[0];r.r[1]=bits(get(Space::y,0xb50));if(!part(canonical_part_context::Entry::part1D6))return false;r.b=0;r.y1=word(r.n[0]);r.x0=word(r.r[2]);bool found=false;
  for(unsigned row=0;row<20&&good();++row){r.a=I(x(at(0,0xd5)))*q;if(r.a==I(r.x0)*q){found=true;break;}step(0,int(r.n[0]));step(5,int(r.n[5]));r.b=wrap(r.b+I(r.y1)*q);}
  if(!found){r.r[0]=bits(x(4));r.r[5]=bits(get(Space::y,4));r.b=0;bool empty=false;for(unsigned row=0;row<20&&good();++row){r.a=I(x(at(0,0xd5)))*q;if(!r.a){empty=true;break;}step(0,int(r.n[0]));step(5,int(r.n[5]));r.b=wrap(r.b+I(r.y1)*q);}if(!empty){if(good())status=canonical_release::Status::invalidChain;return false;}r.y0=get(Space::y,0xb4f);r.a=wrap(I(r.y0)*0x200000);store(Space::y,at(5,0xd5),r.y0);put(at(0,0xd6),transfer(r.a));put(at(0,0xd7),low(r.a));}
  store(Space::y,at(4,0xc1),transfer(r.b));put(at(0,0xd5),word(r.r[2]));r.a=wrap(I(get(Space::y,at(5,0xd6)))*q+q);store(Space::y,at(5,0xd6),transfer(r.a));r.a=I(x(at(0,0xd6)))*q;r.x0=x(at(1,0xc1));r.x1=x(0xb4f);r.a=shift(r.a,3);r.a=wrap(r.a+2*I(r.x1)*r.x0);r.b=dsp_lab::runtime::detail::floorShiftI64<3>(r.a);r.b=I(dsp_lab::runtime::roundShiftEvenClampI64x2<24,32>({r.b,0})[0])*q;if(r.b<0)r.a=0;put(at(0,0xd6),transfer(r.b));r.r[0]=bits(x(r.r[2]));step(2,-1);r.y0=transfer(r.a);r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));if(!Base::framed(0x51add,0x51dba))return false;r.a=I(r.y0)*q;if(!Base::framed(r.r[0],0x51dbc))return false;r.r[1]=bits(x(4));r.r[4]=bits(get(Space::y,4));return good()&&sourceSummary();
 }
 bool run(unsigned entry)noexcept{
  if(!good())return false;
  for(unsigned i=0;i<sourceEntries.size();++i)if(entry==sourceEntries[i]){r.n[1]=sourceOffsets[i];return Base::framed(0x51bb7,entry+3)&&Base::framed(cacheEntries[i],entry+4)&&sourceSummary();}
  for(const auto&route:matrix_words::depthReceivers){if(entry==route.callback)return depth(route.route,route.cache);if(entry==0x51cb9+5*route.route){r.x0=get(Space::y,at(4,int(route.cache)));r.n[1]=route.route;return targetCommon();}}
  for(unsigned candidate:proceduralEntries)if(candidate==entry)return procedural(entry);
  switch(entry){case 0x51bb7:return chooseSource();case 0x51bd9:return sourceSummary();case 0x51c88:return depthCommon();case 0x51d2a:return targetCommon();case 0x51add:return retire();case 0xc79:return dynamicSources(true);case 0xc7d:return dynamicSources(false);case 0x1e7:return publishSource(true);case 0x1e9:return publishSource(false);case 0x51dc0:return true;default:this->unsupported=true;return false;}
 }
};
template<class Read,class Writes,class Calls>bool Services<Read,Writes,Calls>::operator()(unsigned entry,Registers&r,const Read&read,Writes&writes,const ReturnStack*stack)const noexcept{
 if(supports(entry))return owner && &r==&owner->r && &writes==&owner->writes && owner->run(entry);
 return canonical_registers::callReceiver(user,entry,r,read,writes,stack,owner?owner->actualLoopAddress:std::nullopt);
}
}
// Actual matrix source/target/depth receivers, procedural source bodies and
// C79/C7D/1E7/1E9 helpers. All callback dispatch stays on full canonical State,
// actual current RAM and the pending journal. Internal matrix work shares one
// transaction; cached/route work and authentic JSR frames use maintained CB4.
// Calls must execute concrete non-matrix endpoints. Optional stack is actual
// top-first SSH at THIS entry. Optional LA remains the actual incoming loop
// address; completed internal loops restore it before callbacks. No projected receiver, guessed source/frame,
// successful missing callback, allocation or firmware execution is substituted.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers&registers,const Read&read,Writes&writes,const Calls&calls={},const ReturnStack*actualEntryStack=nullptr,LoopAddress actualLoopAddress=std::nullopt)noexcept{
 if(!supports(entry))return Status::unsupportedCall;if((actualEntryStack&&!actualEntryStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return Status::invalidInput;auto next=registers;auto pending=writes;detail::Services<Read,Writes,Calls>services{calls,nullptr};detail::Machine<Read,Writes,Calls>machine{read,pending,next,services,actualEntryStack,actualLoopAddress};services.owner=&machine;if(!machine.valid()||!machine.run(entry))return machine.unsupported?Status::unsupportedCall:canonical_note_flush_state::detail::convert(machine.status);registers=next;writes=pending;return Status::applied;
}
namespace adapter{struct Bank{template<class Read,class Writes>bool operator()(unsigned entry,Registers&r,const Read&read,Writes&writes,const ReturnStack*stack=nullptr,LoopAddress loopAddress=std::nullopt)const noexcept{return supports(entry)&&canonical_matrix_controls::process(entry,r,read,writes,RejectCalls{},stack,loopAddress)==Status::applied;}};}
using ReceiverCalls=adapter::Bank;
}

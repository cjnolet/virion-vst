#pragma once
#include "ti2_canonical_control_receivers.hpp"
#include <dsp_lab/runtime_addressing.hpp>
namespace virion::ti2::canonical_control {
// Actual entry registers. Unknown optional values remain unknown. The current
// canonical part/physical projections require the declared ordinary linear
// M0/M1/M4/M5 control profile; another address policy is not inferred.
struct CallbackRegisters {
 unsigned r1=0,r4=0;
 std::optional<Word> r3{},r6{},m0{},m1{},m4{},m5{},m6{};
};
} // namespace virion::ti2::canonical_control
namespace virion::ti2::canonical_control_registers {
using Word=canonical_control::Word;using Space=canonical_control::Space;
using Registers=canonical_control::CallbackRegisters;
inline bool linear(const std::optional<Word>& value)noexcept {
 return value&&part_control::word(*value)&&((std::uint32_t(*value)&0xffffu)==0xffffu);
}
inline bool valid(const Registers& registers)noexcept {
 if(registers.r1>0xbffff||registers.r4!=registers.r1+(registers.r1>=0x4000?0x169u:0u)||
    !linear(registers.m0)||!linear(registers.m1)||!linear(registers.m4)||!linear(registers.m5))return false;
 for(const auto* value:{&registers.r3,&registers.r6,&registers.m6})if(*value&&!part_control::word(**value))return false;
 return true;
}
template<class Read> bool returnedParts(unsigned ordinal,const Read& read,Registers& registers)noexcept {
 unsigned both=0,onlyY=0;
 switch(ordinal){
 case 55:case 56:case 57:case 58:both=6;break;
 case 337:case 338:case 339:case 340:both=12;break;
 case 342:case 343:case 344:case 345:both=18;break;
 case 80:case 147:both=8;break;
 case 136:case 149:both=16;break;
 case 83:case 84:onlyY=8;break;
 case 138:onlyY=16;break;
 case 258:case 260:case 262:case 263:both=0x1b;break;
 case 261:both=0xa2;break;
 case 279:case 280:case 328:{const auto saved=read(Space::y,0x34);if(!saved)return false;registers.r1=std::uint32_t(*saved)&0xffffffu;return true;}
 case 277:case 281:case 293:case 298:case 300:case 313:case 318:case 320:{
  const auto raw=read(Space::x,registers.r1+0x126);if(!raw)return false;
  const unsigned descriptor=std::uint32_t(*raw)&0xffffffu;
  if(descriptor&&descriptor!=0x1f38){const auto loaded=read(Space::x,0x54133);if(!loaded)return false;
   registers.r1=descriptor==(std::uint32_t(*loaded)&0xffffffu)?0x1f38:descriptor;
  }else registers.r1=descriptor;
  return true;
 }
 default:break;
 }
 const auto x=dsp_lab::runtime::advanceDsp56300Address24(registers.r1,Word(both),std::uint32_t(*registers.m1)&0xffffffu,dsp_lab::runtime::AddressDirection::add);
 const auto y=dsp_lab::runtime::advanceDsp56300Address24(registers.r4,Word(both+onlyY),std::uint32_t(*registers.m4)&0xffffffu,dsp_lab::runtime::AddressDirection::add);
 if(!x||!y)return false;registers.r1=*x;registers.r4=*y;
 return true;
}
// Resolve actual depth-tail dispatch before its journal changes the feedback
// marks. CB4 restores the entry part after notifications; a depth handler then
// tail-jumps to its actual selected destination. A null destination returns
// from its shifted row, while the no-op descriptor returns after the restore.
template<class Read>bool resolve(unsigned ordinal,const Read& read,Registers& registers,std::optional<unsigned>& terminal)noexcept {
 std::array<bool,20> visited{};
 for(unsigned count=0;count<=20;++count){
  const auto* depth=matrix_words::depthReceiver(0x47b52+2*ordinal);
  if(!depth){terminal=ordinal;return true;}
  const auto mark=read(Space::x,0x481ab+depth->route);if(!mark)return false;
  if(*mark||visited[depth->route]){terminal.reset();return true;}
  visited[depth->route]=true;
  const auto offset=read(Space::y,registers.r4+0xc1+depth->route);
  if(!offset||*offset<0||*offset>57||*offset%3)return false;
  const auto descriptor=read(Space::x,registers.r1+0xd5+unsigned(*offset));if(!descriptor)return false;
  if(!*descriptor){registers.r1+=depth->route;registers.r4=registers.r1+(registers.r1>=0x4000?0x169u:0u);terminal.reset();return true;}
  if(*descriptor==0x481c0){terminal.reset();return true;}
  const auto next=ti2_control_receivers::Metadata::ordinal(std::uint32_t(*descriptor));if(!next)return false;ordinal=*next;
 }return false;
}
} // namespace virion::ti2::canonical_control_registers
namespace virion::ti2::canonical_control {
template<class Read,class Journal>
bool Receiver::receive(const ti2_control_receivers::ReceiverWord& incoming,CallbackRegisters& registers,unsigned expanded,const Read& original,Journal& output)const noexcept {
 if(!identity(incoming)||!supports(incoming.ordinal))return false;
 return receiveDescriptor(incoming.binding.descriptor,incoming.rawWord,registers,expanded,original,output);
}
template<class Read,class Journal>
bool Receiver::receiveDescriptor(unsigned descriptor,Word raw,CallbackRegisters& registers,unsigned expanded,const Read& original,Journal& output)const noexcept {
 namespace cr=canonical_control_registers;
 if(!cr::valid(registers))return false;
 const auto ordinal=ti2_control_receivers::Metadata::ordinal(descriptor);
 if(ordinal){const auto binding=metadata_.binding(*ordinal);if(!binding||!identity({*ordinal,*binding,raw})||!supports(*ordinal))return false;}
 else if(!performanceBinding(descriptor)||!pc::word(raw)||(descriptor==0x47b4e&&raw<0))return false;
 auto pending=output;auto next=registers;
 const auto finish=[&](const mw::Publication& projected,unsigned part,unsigned expandedAddress,const auto& read,auto& writes){
  std::optional<unsigned> terminal;
  if(ordinal&&!cr::resolve(*ordinal,read,next,terminal))return false;
  if(!dispatchPublication(projected,part,expandedAddress,read,writes))return false;
  const auto current=[&](Space space,unsigned at){return readWord(read,writes,space,at);};
  return !terminal||cr::returnedParts(*terminal,current,next);
 };
 if(!receiveWorkingWith(descriptor,raw,registers.r1,expanded,original,pending,finish))return false;
 output=pending;registers=next;return true;
}
} // namespace virion::ti2::canonical_control

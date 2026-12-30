#pragma once
#include "ti2_tape_delay_memory.hpp"
#include "ti2_gain_buffer.hpp"
namespace virion::ti2::delay_buffer {
namespace t=tape_delay;
using Word=t::Word;
struct Geometry {unsigned frames=0;Word shiftY21=0,prefix=0;};
struct Result {unsigned continuation=0,recordEnd=0;};
// P5C1D3's actual compiled record, including activity-before-target loads and
// the second pointer-cell load after activity publication. All backing and
// transaction publication belong to the caller. No ring image is substituted.
template<class Read,class StoreX,class StoreY>
bool read(unsigned record,Geometry g,t::Memory memory,const Read& at,const StoreX& store,const StoreY& storeY,Result& result) noexcept {
 if(record>0xfffffau||g.frames<2||g.frames>128||(g.frames&1u)||!t::word(g.shiftY21)||!t::word(g.prefix))return false;
 const auto pointerCell=at(record),targetCell=at(record+1),initialDelay=at(record+2),activity=at(0x1f48);
 if(!pointerCell||!targetCell||!initialDelay||!activity)return false;
 const auto branchPointer=at(gain_buffer::address(*pointerCell));if(!branchPointer)return false;
 const auto nextActivity=std::max(*activity,t::transfer(t::floor(t::I(*initialDelay)*t::unit,7)+t::I(0x89d)*t::unit));
 if(!store(0x1f48,nextActivity))return false;
 if(!*branchPointer){
  const auto target=at(gain_buffer::address(*targetCell));if(!target||!store(record+2,*target))return false;
  const auto destination=at(record+3),continuation=at(record+5);if(!destination||!continuation)return false;
  result={gain_buffer::address(*continuation),record+6};
  unsigned output=gain_buffer::offset(gain_buffer::address(*destination),g.prefix);
  for(unsigned i=0;i<g.frames;++i){if(!store(output,0))return false;output=gain_buffer::offset(output,1);}return true;
 }
 const auto previous=at(record+2),target=at(gain_buffer::address(*targetCell));
 if(!previous||!target)return false;
 const auto identity=at(gain_buffer::address(*pointerCell));if(!identity||!store(record+2,*target))return false;
 const auto destination=at(record+3);if(!destination)return false;
 const auto old=*previous?*previous:*target;
 if(old!=*target){
  const auto coefficient=t::transfer(t::floor(t::shift(t::I(0x400000)*t::unit,1),unsigned(g.shiftY21)&63u));
  if(!store(0xe,coefficient))return false;
 }
 t::Allocation allocation;allocation.identity=gain_buffer::address(*identity);
 for(unsigned i=0;i<8;++i){const auto v=at(gain_buffer::offset(allocation.identity,i));if(!v)return false;allocation.descriptor[i]=*v;}
 const auto previousOutput=at(record+4);if(!previousOutput)return false;
 t::MemoryVisit visit;if(!visit.restore(allocation,true)||!visit.begin(memory,at))return false;
 t::Reader history{*previous,*previousOutput};Word ignoredActivity=nextActivity;
 std::array<Word,128> output{};t::ReadEffects effects;
 const auto publish=[&](unsigned i,Word sample){return store(gain_buffer::offset(gain_buffer::address(*destination),t::I(g.prefix)+i),sample);};
 const auto events=[&](t::ReadEvent event,Word value){if(event!=t::ReadEvent::outputHistory)return true;if(!store(record+4,value))return false;const auto continuation=at(record+5);if(!continuation)return false;result={gain_buffer::address(*continuation),record+6};return true;};
 if(!visit.readTo(history,*target,ignoredActivity,output,at,g.frames,g.shiftY21,publish,&effects,events))return false;
 if(effects.retuned&&(!storeY(0x34,effects.y34)||!storeY(0x35,effects.y35)))return false;
 return true;
}
// P5C273's nearest reader is a distinct original node: it rounds the delay
// coordinate and does not update its retained delay word on a nonnull visit.
template<class Read,class StoreX>
bool nearest(unsigned record,Geometry g,t::Memory memory,const Read& at,const StoreX& store,Result& result)noexcept {
 if(record>0xfffffbu||g.frames<2||g.frames>128||(g.frames&1u)||!t::word(g.prefix))return false;
 const auto targetCell=at(record),pointerCell=at(record+1),activity=at(0x1f48);if(!targetCell||!pointerCell||!activity)return false;
 const auto initialTarget=at(gain_buffer::address(*targetCell));if(!initialTarget)return false;
 const auto branchPointer=at(gain_buffer::address(*pointerCell));if(!branchPointer)return false;
 if(!store(0x1f48,std::max(*activity,t::transfer(t::floor(t::I(*initialTarget)*t::unit,7)+t::I(0x89d)*t::unit))))return false;
 if(!*branchPointer){const auto target=at(gain_buffer::address(*targetCell));if(!target||!store(record+2,*target))return false;const auto destination=at(record+3),continuation=at(record+4);if(!destination||!continuation)return false;result={gain_buffer::address(*continuation),record+5};for(unsigned i=0;i<g.frames;++i)if(!store(gain_buffer::offset(gain_buffer::address(*destination),t::I(g.prefix)+i),0))return false;return true;}
 const auto identity=at(gain_buffer::address(*pointerCell)),target=at(gain_buffer::address(*targetCell));if(!identity||!target)return false;
 t::Allocation allocation;allocation.identity=gain_buffer::address(*identity);for(unsigned i=0;i<8;++i){const auto w=at(gain_buffer::offset(allocation.identity,i));if(!w)return false;allocation.descriptor[i]=*w;}t::MemoryVisit visit;if(!visit.restore(allocation,true)||!visit.begin(memory,at))return false;
 Word delay=*target;unsigned bank=0;if(delay>=0x3f8000&&allocation.descriptor[4]){bank=4;delay-=0x3f0000;}
 const auto phase=std::max(t::I(0),t::I(allocation.descriptor[bank+3])*t::unit-2*t::I(delay)*65536);unsigned cursor=gain_buffer::address(allocation.descriptor[bank]);const auto modulus=unsigned(allocation.descriptor[bank+1]);const auto destination=at(record+3),continuation=at(record+4);if(!destination||!continuation||!t::MemoryVisit::advance(cursor,t::rounded(phase),modulus))return false;result={gain_buffer::address(*continuation),record+5};
 std::array<Word,2> pending{};for(unsigned i=0;i<2;++i){const auto w=visit.at(cursor,at);if(!w||!t::MemoryVisit::advance(cursor,1,modulus))return false;pending[i]=*w;}
 for(unsigned i=0;i<g.frames;++i){if(!store(gain_buffer::offset(gain_buffer::address(*destination),t::I(g.prefix)+i),pending[i%2]))return false;if(i+2<g.frames){const auto w=visit.at(cursor,at);if(!w||!t::MemoryVisit::advance(cursor,1,modulus))return false;pending[i%2]=*w;}}
 return true;
}
} // namespace virion::ti2::delay_buffer

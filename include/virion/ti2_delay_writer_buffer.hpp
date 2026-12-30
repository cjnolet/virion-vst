#pragma once
#include "ti2_delay_buffer.hpp"
namespace virion::ti2::delay_buffer {
// P5C30D. The continuation is fetched before either descriptor or
// input samples, and remains latched even when later ring stores overlap it.
template<class Read,class Store>
bool write(unsigned record,Geometry g,t::Memory memory,const Read& at,const Store& store,Result& result) noexcept {
 if(record>0xfffffdu||g.frames<2||g.frames>128||(g.frames&1u)||!t::word(g.prefix))return false;
 const auto pointerCell=at(record),source=at(record+1),continuation=at(record+2);
 if(!pointerCell||!source||!continuation)return false;
 const auto identity=at(gain_buffer::address(*pointerCell));if(!identity)return false;
 result={gain_buffer::address(*continuation),record+3};if(!*identity)return true;
 t::Allocation allocation;allocation.identity=gain_buffer::address(*identity);
 for(unsigned i=0;i<8;++i){const auto value=at(gain_buffer::offset(allocation.identity,i));if(!value)return false;allocation.descriptor[i]=*value;}
 t::MemoryVisit visit;if(!visit.restore(allocation)||!visit.begin(memory,at))return false;
 const auto input=[&](unsigned i){return visit.at(gain_buffer::offset(gain_buffer::address(*source),t::I(g.prefix)+i),at);};
 if(!visit.writeFrom(input,at,g.frames))return false;
 for(std::size_t i=0;i<visit.writes().size();++i){const auto* entry=visit.writes().at(i);if(!store(entry->address,entry->value))return false;}return true;
}
} // namespace virion::ti2::delay_buffer

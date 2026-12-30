#include "virion/ti2_physical_note_control.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace c=virion::ti2::physical_note_control;namespace cm=virion::ti2::canonical_memory;
int main(){
 constexpr unsigned part=0xc40;auto memory=std::make_unique<cm::Owner>();const cm::Seed seeds[]{{cm::Area::x,0x49236,1},{cm::Area::x,0x7c,part},{cm::Area::y,0x7c,0},{cm::Area::x,part+0x117,0}};
 assert(memory->prepare(seeds,std::size(seeds))==cm::Status::applied);const auto read=[&](c::Space space,unsigned at){return memory->read(space,at);};auto writes=std::make_unique<c::Journal>();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<1024;++i){writes->clear();assert(c::process(c::Operation::scanHold,{part,part,0x3c0000,0x640000},read,*writes)==c::Status::applied);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);assert(memory->publish(*writes)==cm::Status::applied);
 assert(memory->read(cm::Area::x,part+0x117)==-0x10000&&memory->read(cm::Area::y,0x7c)==-0x10000);assert(memory->read(cm::Area::x,part+0x11b)==part+0x11c&&memory->read(cm::Area::x,part+0x97)==part+0xa1);assert(memory->read(cm::Area::x,3)==0x3c0000&&memory->read(cm::Area::y,3)==0x640000);
 writes->clear();assert(writes->stage(0x1e00,77));assert(c::process(c::Operation::modeOff,{part,part},[](c::Space,unsigned)->std::optional<c::Word>{return {};},*writes)==c::Status::missingWord&&writes->size()==1&&writes->latest(0x1e00)==77);
 writes->clear();for(unsigned i=0;i<c::Journal::capacity();++i)assert(writes->stage(0x1e00,c::Word(i)));assert(c::process(c::Operation::modeOn,{part,part},read,*writes)==c::Status::capacity&&writes->size()==c::Journal::capacity());
 std::cout<<"PASS physical control staging, original key/hold cleanup, missing-memory/capacity rollback and zero allocations\n";
}

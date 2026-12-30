#include "virion/ti2_program_context.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace c=virion::ti2::program_context;namespace m=virion::ti2::canonical_memory;
int main(){
 auto memory=std::make_unique<m::Owner>();const m::Seed seeds[]{{m::Area::x,0x54132,0x72000},{m::Area::x,0x54133,0x71000},{m::Area::x,0x54136,99},{m::Area::x,0xc40+0x126,0x71000},{m::Area::x,0x1f3a,0x100000},{m::Area::x,0x1f5f,0x85},{m::Area::x,0x71027,0x123}};
 assert(memory->prepare(seeds,std::size(seeds))==m::Status::applied);
 auto journal=std::make_unique<c::Journal>();const auto read=[&](c::Space s,unsigned at){return memory->read(s,at);};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 c::Selection selected;assert(c::select24C(0xc40,read,*journal,selected)==c::Status::applied&&selected.r1==0x1f38&&selected.rawDescriptor==0x71000&&selected.selectedDescriptor==0x71000);
 assert(journal->latest(0x54136)==0x100000);unsigned offset=99;assert(c::offset124(0x1f38,read,*journal,offset)==c::Status::applied&&offset==0);
 assert(memory->read(m::Area::x,0x54132)==0x72000);assert(memory->publish(*journal)==m::Status::applied);journal->clear();
 assert(journal->stage(0x54133,0x72000));assert(c::select113(0x72000,read,*journal,selected)==c::Status::applied&&selected.r1==0x1f38);
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 const auto oldSize=journal->size();selected={123,456,{789}};
 assert(c::select24C(0xc40,[](c::Space,unsigned)->std::optional<c::Word>{return {};},*journal,selected)==c::Status::missingWord&&journal->size()==oldSize&&selected.r1==123);
 offset=77;assert(c::offset124(0x1f38,[](c::Space,unsigned)->std::optional<c::Word>{return {};},*journal,offset)==c::Status::missingWord&&offset==77);
 journal->clear();for(unsigned i=0;i<c::Journal::capacity();++i)assert(journal->stage(0x73000,c::Word(i)));
 assert(c::select113(0x71000,read,*journal,selected)==c::Status::capacity&&journal->size()==c::Journal::capacity()&&selected.r1==123);
 assert(c::select113(0xc0000,read,*journal,selected)==c::Status::invalidAddress);
 std::cout<<"PASS canonical program selectors, staged reads, null/loaded/detached identities, rollback, zero allocations\n";
}

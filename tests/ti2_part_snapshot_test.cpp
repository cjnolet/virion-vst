#include "virion/ti2_part_snapshot.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace s=virion::ti2::part_snapshot;namespace cm=virion::ti2::canonical_memory;
int main(){
 auto memory=std::make_unique<cm::Owner>();assert(memory->prepare(nullptr,0)==cm::Status::applied);
 const auto set=[&](s::Space area,unsigned at,s::Word value){assert(memory->write(area==s::Space::x?cm::Area::x:cm::Area::y,at,value)==cm::Status::applied);};
 const unsigned part=0x60040,partY=part+0x169,descriptor=0x64000;
 for(unsigned i=0;i<0x2d2;++i)set(s::Space::x,part-0x40+i,s::Word(i));
 for(unsigned i=0;i<0xe2;++i)set(s::Space::x,0x62000+i,s::Word(i));
 for(auto row:std::array<std::array<unsigned,2>,12>{{{{descriptor+0x3e,part}},{{0x54132,descriptor}},{{0x1f3a,0x100000}},{{0x1f4e,0}},{{0x48469,part}},{{0x4994e,part}},{{0x53b03,0x53983}},{{0x53b04,0x53985}},{{0x53b06,0x10000}},{{0x53983,0x70000}},{{0x53984,0x10000}},{{part+0x95,0}}}})set(s::Space::x,row[0],s::Word(row[1]));
 set(s::Space::y,0,partY);set(s::Space::y,partY+0x9e,0x62000);set(s::Space::y,partY+0x99,0);set(s::Space::y,partY+0x118,0);set(s::Space::y,0x48468,part);
 for(unsigned row=0;row<16;++row){set(s::Space::x,0x49951+7*row,0);set(s::Space::x,0x49953+7*row,part);}
 const auto read=[&](s::Space area,unsigned at){return memory->read(area,at);};const auto writable=[&](unsigned key){return memory->writableKey(key);};
 auto journal=std::make_unique<s::Journal>();virion::ti2::canonical_control::Receiver receiver;s::Context context;context.callback.m0=-1;context.callback.m1=-1;context.callback.m4=-1;context.callback.m5=-1;context.count=2;context.returnPCs[0]=0x54255;context.returnPCs[1]=0x1ef2;context.y1=0x71000;context.y0=0x2e;unsigned returned=999;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<128;++i){journal->clear();assert(s::process(descriptor,context,receiver,read,writable,*journal,returned)==s::Status::applied);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 assert(returned==0x70126&&journal->latest(0x48469)==s::Word(returned)&&journal->latest(returned+0x9d)==0x70002&&journal->latest(0x52034)==0x54255&&journal->latest(0x52035)==0x1ef2);
 assert(memory->read(s::Space::x,0x48469)==part); // only explicit publication mutates the bank
 journal->clear();assert(journal->stage(0x1234,77));returned=999;
 auto unknownContext=context;unknownContext.callback.m4.reset();
 assert(s::process(descriptor,unknownContext,receiver,read,writable,*journal,returned)==s::Status::invalidInput&&returned==999&&journal->size()==1);
 auto malformedContext=context;malformedContext.callback.m5=0x1000000;
 assert(s::process(descriptor,malformedContext,receiver,read,writable,*journal,returned)==s::Status::invalidInput&&returned==999&&journal->size()==1);
 const auto absent=[](s::Space,unsigned)->std::optional<s::Word>{return {};};assert(s::process(descriptor,context,receiver,absent,writable,*journal,returned)==s::Status::missingWord&&returned==999&&journal->size()==1);
 set(s::Space::x,0x49951,1);set(s::Space::x,0x49954,0x47b52);set(s::Space::x,0x49956,0);
 assert(s::process(descriptor,context,receiver,read,writable,*journal,returned)==s::Status::receiver&&journal->size()==1&&journal->latest(0x1234)==77&&returned==999);
 set(s::Space::x,0x49951,0);assert(s::process(descriptor,context,receiver,read,[](unsigned){return false;},*journal,returned)==s::Status::allocation&&journal->size()==1&&returned==999);
 journal->clear();for(unsigned i=0;i<s::Journal::capacity();++i)assert(journal->stage(0x1234,s::Word(i)));
 assert(s::process(descriptor,context,receiver,read,writable,*journal,returned)==s::Status::capacity&&journal->size()==s::Journal::capacity()&&returned==999);
 context.count=16;assert(s::process(descriptor,context,receiver,read,writable,*journal,returned)==s::Status::invalidInput);
 std::cout<<"PASS concrete snapshot staging, prior bank ownership, missing/receiver/allocation/capacity rollback and zero processing allocations\n";
}

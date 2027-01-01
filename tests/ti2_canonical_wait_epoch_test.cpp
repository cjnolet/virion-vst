#include "virion/ti2_canonical_wait_epoch.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace s=virion::ti2::canonical_wait_epoch;
int main(){
 std::map<unsigned,int> memory{{0x55251,0x1800},{0x55252,0},{0x55247,0x4a000},{0x55249,0},{0x5524a,0},{0xffffb3,0}};unsigned missing=0xffffffff,portReads=0;
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};if(at==0xffffb3)++portReads;const auto i=memory.find(*key);return i==memory.end()?std::nullopt:std::optional<int>{i->second};};
 auto writes=std::make_unique<virion::ti2::program_context::Journal>();s::Cursor cursor,output;cursor.registers.m.fill(0xffffff);cursor.registers.r[7]=0x4a800;
 const auto commit=[&](){for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);memory[e.address]=e.value;}writes->clear();cursor=output;};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto status=s::step(cursor,read,*writes,output);allocation_probe::trackAllocations=false;
 assert(status&&!allocation_probe::allocations&&output.phase==s::Phase::budget55259);commit();
 assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::pollBegin5200A);commit();
 assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::pollRising5200E&&portReads==1);commit();
 assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::pollRising5200E&&portReads==2);commit();
 output.phase=s::Phase::advance55254;missing=0xffffb3;assert(!s::step(cursor,read,*writes,output)&&output.phase==s::Phase::advance55254&&!writes->size());missing=0xffffffff;
 memory[0xffffb3]=0x2000;assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::afterPoll5525F&&portReads==3);commit();
 cursor.registers.r[7]=0x4bff0;assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::budget55259&&output.registers.a==s::I(0x4bff0)*0x1000000&&output.registers.x0==0x4bfe0);commit();
 memory[0x55249]=0x400000;assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::retire55253);commit();
 assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::advance55254);commit();
 memory[0x55247]=0x4b800;assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::complete53840&&writes->latest(0x55247)==0x4a000&&writes->latest(0x55249)==0);commit();
 assert(!s::step(cursor,read,*writes,output));
 cursor.phase=s::Phase::pollBegin5200A;assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::pollFalling5200C);commit();
 assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::pollFalling5200C);commit();memory[0xffffb3]=0;
 assert(s::step(cursor,read,*writes,output)&&output.phase==s::Phase::pollRising5200E);
 std::cout<<"PASS native wait epoch actual low/high edge states without clock/event advancement, output/budget/retire/wrapped reader composition and missing-I/O rollback\n";
}

#include "virion/ti2_canonical_program_builder.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace s=virion::ti2::canonical_program_builder;
int main(){
 std::vector<int>x(0xc0000),y(0x20000);unsigned missing=0xffffffff;
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(at>=x.size()||virion::ti2::wave_cache::key(area,at)==missing)return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 const auto writable=[](unsigned at){return at<0xc0000;};
 virion::ti2::resource_completion::State manager;manager.configured=true;manager.heap={x.data()+0x90000,0x90000,0x20000};manager.free.base=0x53983;manager.free.end=0x53985;manager.free.limit=0x53b03;manager.free.total=0x10000;manager.free.entries[0]={0x90000,0x10000};
 auto initialization=std::make_unique<virion::ti2::wave_cache::Writes>();assert(virion::ti2::canonical_resources::stageManager(manager,*initialization));for(unsigned i=0;i<initialization->size();++i){const auto e=*initialization->at(i);x[e.address]=e.value;}
 x[0x550a3]=1;x[0x550a6]=0;x[0x550a4]=0x550e4;x[0x55247]=0x4a000;
 s::Cursor input;input.registers.m.fill(0xffffff);input.registers.r[7]=0x4a800;
 auto scratch=std::make_unique<s::Scratch>();auto output=std::make_unique<s::Output>();s::Programs programs;virion::ti2::source_bindings::Resources sources;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto status=s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output);allocation_probe::trackAllocations=false;
 assert(status&&!allocation_probe::allocations&&output->cursor.phase==s::Phase::select550E4&&!output->graph);
 const auto commit=[&](){for(unsigned i=0;i<output->plan.writes.size();++i){const auto e=*output->plan.writes.at(i);(e.address&0x1000000?y:x)[e.address&0xffffff]=e.value;}manager=output->plan.manager;};
 const auto sentinel=output->cursor.phase;missing=0x53b03;assert(!s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output)&&output->cursor.phase==sentinel);missing=0xffffffff;
 x[0x550a4]=0x12345;status=s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output);assert(status.status==s::Status::unsupportedPhase&&status.entry==0x12345&&output->cursor.phase==sentinel);x[0x550a4]=0x550e4;
 input=output->cursor;commit();x[0x54131]=0;x[0x550a7]=1;x[0x550a8]=123;
 assert(s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output)&&output->cursor.phase==s::Phase::release55222&&output->plan.writes.latest(0x550a3)==0&&output->plan.writes.latest(0x550a6)==123);input=output->cursor;commit();
 assert(s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output)&&output->cursor.phase==s::Phase::done&&!output->commands.size()&&!output->plan.manager.dma.token());
 input.phase=s::Phase::constructControl;const auto finished=output->cursor.phase;status=s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output);assert(status.status==s::Status::graphUnavailable&&status.entry==0x5513d&&output->cursor.phase==finished);
 input.phase=s::Phase::load55103;x[0x550a5]=0x1f38;
 assert(s::step(input,manager,sources,nullptr,programs,read,writable,writable,*scratch,*output)&&output->cursor.phase==s::Phase::censusControl&&output->plan.writes.latest(0x550a4)==0x5510d);
 std::cout<<"PASS native staged builder budget/selection/context/rearm/idle-release composition, absent graph/unknown phase/late-word rollback, real boundaries and zero allocations\n";
}

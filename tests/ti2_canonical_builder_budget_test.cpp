#include "virion/ti2_canonical_builder_budget.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace p=virion::ti2::canonical_builder_budget;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory{{0x550a3,1},{0x550a6,65},{0x550a8,123},{0x550a4,0x550e4},{0x5524a,0},{0x55247,0x4a000},{0x55249,0},{0x55250,0},{0x5524f,0},{0x53b06,0x4000}};
 unsigned missing=0xffffffffu;const auto read=[&](p::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::wave_cache::key(area,at);if(key==missing)return {};const auto i=memory.find(key);return i==memory.end()?std::optional<int>{}:i->second;};
 p::Registers input;input.m.fill(0xffffff);input.r[7]=0x4a800;auto r=input;auto writes=std::make_unique<virion::ti2::program_context::Journal>();p::Frontier frontier;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto status=p::process(p::Entry::begin550AA,r,read,*writes,frontier);allocation_probe::trackAllocations=false;
 assert(status==p::Status::applied&&!allocation_probe::allocations&&frontier.returned&&frontier.nextEntry==0x101&&writes->latest(0x550a3)==-0x10000&&writes->latest(0x550a6)==123&&r.a==p::I(1)*0x1000000&&r.b==p::I(1)*0x1000000);
 writes->clear();r=input;frontier={0x12345,false};missing=0x550a8;assert(p::process(p::Entry::begin550AA,r,read,*writes,frontier)==p::Status::missingWord&&same(r,input)&&!writes->size()&&frontier.nextEntry==0x12345&&!frontier.returned);missing=0xffffffffu;
 memory[0x550a3]=-1;assert(p::process(p::Entry::begin550AA,r,read,*writes,frontier)==p::Status::applied&&frontier.returned&&writes->latest(0x550a6)==1&&!writes->latest(0x550a3));
 writes->clear();r=input;memory[0x550a3]=1;memory[0x550a6]=63;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;status=p::process(p::Entry::begin550AA,r,read,*writes,frontier);allocation_probe::trackAllocations=false;
 assert(status==p::Status::applied&&!allocation_probe::allocations&&!frontier.returned&&frontier.nextEntry==0x550e4&&r.r[0]==0x550e4&&writes->latest(0x550a6)==0&&writes->latest(0x55249)==0);
 writes->clear();r=input;memory[0x53b06]=0x3fff;assert(p::process(p::Entry::resume550C0,r,read,*writes,frontier)==p::Status::applied&&frontier.returned&&frontier.nextEntry==0x101);
 writes->clear();r=input;memory[0x53b06]=0x4000;missing=0x550a4;frontier={0x12345,false};assert(p::process(p::Entry::resume550C0,r,read,*writes,frontier)==p::Status::missingWord&&same(r,input)&&!writes->size()&&frontier.nextEntry==0x12345&&!frontier.returned);missing=0xffffffffu;
 memory[0x55250]=1;missing=0x53b06;assert(p::process(p::Entry::resume550C0,r,read,*writes,frontier)==p::Status::applied&&frontier.returned);missing=0xffffffffu;
 writes->clear();r=input;memory[0x55250]=0;memory[0x55249]=0x400001;assert(p::process(p::Entry::resume550C0,r,read,*writes,frontier)==p::Status::applied&&frontier.returned);
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> tiny;r=input;memory[0x550a6]=65;assert(p::process(p::Entry::begin550AA,r,read,tiny,frontier)==p::Status::capacity&&same(r,input)&&!tiny.size());
 std::cout<<"PASS native builder countdown/budget/busy/free thresholds, literal phase boundary, no callback execution, zero allocations and late/capacity/frontier rollback\n";
}

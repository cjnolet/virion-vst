#include "virion/ti2_canonical_program_cleanup.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace p=virion::ti2::canonical_program_cleanup;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::vector<int>x(0xc0000),y(0x20000);std::optional<int> control=-1;unsigned missing=0xffffffffu;
 const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(virion::ti2::wave_cache::key(area,at)==missing)return {};if(area==p::Space::x&&at==0xffffe0)return control;if(at>=x.size())return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
 p::Registers input;input.m.fill(0xffffff);input.r[1]=0x70000;auto r=input;auto writes=std::make_unique<p::Journal>();
 for(unsigned row=0;row<16;++row)for(unsigned field=0;field<7;++field)x[0x49951+7*row+field]=field==2?(row%2?0x70000:0x71000):123;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto result=p::process(0x51acd,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes->size()==56&&writes->latest(0x49951+7+2)==0&&!writes->latest(0x49951+2)&&r.r[5]==0x49951+16*7&&r.n[5]==2&&r.b==0);
 writes->clear();r=input;missing=0x49951+15*7+2;assert(p::process(0x51acd,r,read,*writes).status==p::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffffu;
 x[0x5c69c]=1;x[0x5c69a]=x[0x54132]=0x70000;r=input;assert(p::process(0x5c85e,r,read,*writes)&&writes->latest(0x5c69c)==0&&writes->latest(0xffffe0)==0x7fffff);
 writes->clear();r=input;control.reset();assert(p::process(0x5c85e,r,read,*writes).status==p::Status::missingWord&&same(r,input)&&!writes->size());x[0x5c69c]=0;assert(p::process(0x5c85e,r,read,*writes));
 x[0x53b03]=0x53983;x[0x53b04]=0x53985;x[0x53b05]=0x53b03;x[0x53b06]=0x10000;x[0x53983]=0x90000;x[0x53984]=0x10000;y[0x4d]=-1234;
 x[0x7001b]=0x74000;x[0x74000]=0x74040;x[0x74040]=0;r=input;writes->clear();assert(p::process(0x548be,r,read,*writes)&&writes->latest(0x7001b)==0&&writes->latest(0x74000)==-1234&&writes->latest(0x53b06)==0x10006);
 x[0x1f62]=0x73000;x[0x73000]=0x74000;r=input;writes->clear();assert(p::process(0x55add,r,read,*writes)&&writes->latest(0x1f62)==0&&writes->latest(0x73000)==0&&writes->latest(0x53b06)==0x10012);
 x[0x1f62]=0;x[0x7001b]=0;x[0x54133]=0x70000;x[0x5412f]=5;x[0x54130]=3;x[0x1f3b]=0x20000;y[0x16]=1;x[0x1f38]=0x74000;x[0x1f39]=0x75000;x[0x54131]=0x74000;
 r=input;writes->clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;result=p::process(0x542b8,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes->latest(0x5412f)==4&&writes->latest(0x54130)==2&&writes->latest(0x74001)==0x75000&&writes->latest(0x75000)==0x74000&&writes->latest(0x54133)==0);
 r=input;writes->clear();assert(writes->stage(7,9));missing=0x1f4e;assert(p::process(0x542b8,r,read,*writes).status==p::Status::missingWord&&same(r,input)&&writes->size()==1&&writes->latest(7)==9);missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,2> tiny;r=input;assert(p::process(0x542b8,r,read,tiny).status==p::Status::capacity&&same(r,input)&&!tiny.size());
 writes->clear();r=input;assert(p::process(0xdead,r,read,*writes).status==p::Status::unsupportedEntry&&same(r,input)&&!writes->size());r.m[7]=0x1000000;assert(p::process(0x54bfc,r,read,*writes).status==p::Status::invalidInput&&!writes->size());
 std::cout<<"PASS native program cleanup matrix rows, small record release, actual DMA-control command, counter/unlink/empty-chain composition, atomic late/capacity/input rejection and zero allocations\n";
}

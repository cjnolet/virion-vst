#include "virion/ti2_canonical_output_frame.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace s=virion::ti2::canonical_output_frame;
static bool same(const s::Registers&a,const s::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::vector<int>x(0xc0000),y(0x20000);unsigned missing=0xffffffff;
 const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(at>=x.size()||virion::ti2::wave_cache::key(area,at)==missing)return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 x[0x55251]=0x1800;x[0x55252]=1;y[0x1800]=0x55435;y[0x1803]=1;x[0x1801]=0x2000;y[0x16]=1;
 s::Registers input;input.m.fill(0xffffff);auto r=input;auto writes=std::make_unique<virion::ti2::program_context::Journal>();s::Statistics statistics;
 for(unsigned i=0;i<80;++i)y[0x2000+i]=0x100000;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto result=s::process(r,read,*writes,statistics);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&statistics.active==1&&statistics.doubled==1&&!statistics.limited&&writes->latest(0x1002000)==0x200000&&writes->latest(0x100203f)==0x200000);
 writes->clear();r=input;for(unsigned i=0;i<80;++i)y[0x2000+i]=0x300000;
 assert(s::process(r,read,*writes,statistics)&&statistics.limited==1&&!statistics.doubled&&writes->latest(0x1002000)==0x5c0000);
 writes->clear();r=input;for(unsigned i=0;i<80;++i)y[0x2000+i]=-0x800000;
 assert(s::process(r,read,*writes,statistics)&&statistics.limited==1&&r.b==-s::I(0x800000)*0x1000000);
 writes->clear();r=input;statistics={7,8,9};missing=0x1002040;assert(!s::process(r,read,*writes,statistics)&&same(r,input)&&!writes->size()&&statistics.active==7&&statistics.limited==8&&statistics.doubled==9);missing=0xffffffff;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,2> tiny;assert(!s::process(r,read,tiny,statistics)&&same(r,input)&&!tiny.size()&&statistics.active==7);
 y[0x1800]=0x12345;const auto unknown=s::process(r,read,*writes,statistics);assert(unknown.status==s::Status::unsupportedCall&&same(r,input)&&!writes->size());
 y[0x1803]=0;assert(s::process(r,read,*writes,statistics)&&statistics.active==0&&!writes->size());
 std::cout<<"PASS native output epoch exact double/nonlinear law, real descriptor admission, inactive rows, late/capacity rollback and allocation-free processing\n";
}
